#include "QueryManager.h"

#include <algorithm>
#include <fstream>
#include <future>
#include <iostream>
#include <queue>
#include <string>
#include <unordered_map>
#include <utility>

#include "management/ListenQuery.h"


// auto detect if threadLimit is 0
inline ThreadPool::ThreadPool(size_t threadLimit) : stop(false) {
  if (threadLimit == 0) {
    threadLimit = std::thread::hardware_concurrency();
  } 
  for (size_t i = 0; i < threadLimit; ++i) {
      threads.emplace_back([this](std::stop_token stop_token) {
          work(stop_token);
      });
  } 
}

void ThreadPool::work(std::stop_token stop_token) {
  while (!stop_token.stop_requested()) {
    std::function<void()> task;
    {
      std::unique_lock<std::mutex> lock(queue_mutex);
      condition.wait(lock, [this] { 
        return stop || !tasks.empty(); 
      });
      if (stop && tasks.empty())
          return;
      task = std::move(tasks.front());
      tasks.pop();
    }
    task();
  }
}

// add new work item to the pool
template<class F, class... Args>
auto ThreadPool::enqueue(F&& f, Args&&... args) -> std::future<decltype(f(args...))> {
  using return_type = decltype(f(args...));

  auto task = std::make_shared<std::packaged_task<return_type ()>>(
      std::bind(std::forward<F>(f), std::forward<Args>(args)...)
  );

  {
    std::lock_guard<std::mutex> lock(queue_mutex);
    if (stop) {
      throw std::runtime_error("ThreadPool stopped");
    }
    tasks.emplace([task]() { 
      (*task)(); 
    });
  }

  condition.notify_one();
  return task->get_future();
}

// the destructor joins all threads
inline ThreadPool::~ThreadPool() {
  {
    std::unique_lock<std::mutex> lock(queue_mutex);
    stop = true;
  }
  condition.notify_all();
  threads.clear(); // nice feature of jthread
}


void QueryManager::processResult(std::future<QueryResult::Ptr> *future) {
  auto result = future->get();
  std::cout << ++counter << "\n";
  if (result->success()) {
    if (result->display()) {
      std::cout << *result;
    } else {
#ifndef NDEBUG
      std::cout.flush();
      std::cerr << *result;
#endif
    }
  } else {
    std::cout.flush();
    std::cerr << "QUERY FAILED:\n\t" << *result;
  }
}

void QueryManager::executeRead(Query::Ptr &&query) {
  auto tableName = query->getTargetTable();
  auto frontQueryID = backQueryID + 1 - resultQueue.size();
  auto latestLoad = writeToTable[tableName];
  while (frontQueryID <= latestLoad ||
         backQueryID - frontQueryID + 1 > numThreads) {
    processResult(&resultQueue.front());
    resultQueue.pop();
    frontQueryID++;
  }
  ++backQueryID;
  resultQueue.push(
      std::async([query = std::move(query)]() { return query->execute(); }));
  readOnTable[tableName] = backQueryID;
}

void QueryManager::executeWrite(Query::Ptr &&query) {
  auto tableName = query->getTargetTable();
  auto frontQueryID = backQueryID + 1 - resultQueue.size();
  auto latestLoad = writeToTable[tableName];
  auto latestRead = readOnTable[tableName];
  auto latestToProcess = std::max(latestLoad, latestRead);
  while (frontQueryID <= latestToProcess ||
         backQueryID - frontQueryID + 1 > numThreads) {
    processResult(&resultQueue.front());
    resultQueue.pop();
    frontQueryID++;
  }
  ++backQueryID;
  resultQueue.push(
      std::async([query = std::move(query)]() { return query->execute(); }));
  writeToTable[tableName] = backQueryID;
}

void QueryManager::executeLoad(Query::Ptr &&query) {
  auto tableName = query->getTargetTable();
  auto frontQueryID = backQueryID + 1 - resultQueue.size();
  while (backQueryID - frontQueryID + 1 > numThreads) {
    processResult(&resultQueue.front());
    resultQueue.pop();
    frontQueryID++;
  }
  ++backQueryID;
  resultQueue.push(
      std::async([query = std::move(query)]() { return query->execute(); }));
  writeToTable[tableName] = backQueryID;
}

void QueryManager::executeListen(Query::Ptr &&query) {
  auto listenQuery = dynamic_cast<ListenQuery *>(query.get());
  if (listenQuery) {
    auto fileToListen = listenQuery->get_file_to_listen();
    std::ifstream new_fin;
    new_fin.open(fileToListen);
    if (!new_fin.is_open()) {
      listenQuery->fail();
      std::cerr << "Error: could not open " << fileToListen << std::endl;
    } else {
      in->rdbuf(new_fin.rdbuf());
    }
    query->execute();
  } else {
    std::cerr << "Invalid query type for executeListen\n";
  }
}

void QueryManager::executeQuit(Query::Ptr &&query) {
  while (!resultQueue.empty()) {
    processResult(&resultQueue.front());
    resultQueue.pop();
  }
  std::cout.flush();
  std::cerr.flush();
  query->execute();
}

void QueryManager::execute(Query::Ptr &&query) {
  auto result = query->execute();
  std::cout << ++counter << "\n";
  if (result->success()) {
    if (result->display()) {
      std::cout << *result;
    } else {
#ifndef NDEBUG
      std::cout.flush();
      std::cerr << *result;
#endif
    }
  } else {
    std::cout.flush();
    std::cerr << "QUERY FAILED:\n\t" << *result;
  }
  return;
  // 
  auto type = query->getQueryType();
  if (type == QueryType::READ) {
    executeRead(std::move(query));
  } else if (type == QueryType::WRITE) {
    executeWrite(std::move(query));
  } else if (type == QueryType::LOAD) {
    executeLoad(std::move(query));
  } else if (type == QueryType::LISTEN) {
    executeListen(std::move(query));
  } else if (type == QueryType::QUIT) {
    executeQuit(std::move(query));
  }
}