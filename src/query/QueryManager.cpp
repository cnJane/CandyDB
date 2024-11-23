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
#include "management/CopyTableQuery.h"
#include "../db/Database.h"


// auto detect if threadLimit is 0
// inline ThreadPool::ThreadPool(size_t threadLimit) : stop(false) {
//   if (threadLimit == 0) {
//     threadLimit = std::thread::hardware_concurrency();
//   } 
//   for (size_t i = 0; i < threadLimit; ++i) {
//       threads.emplace_back([this](std::stop_token stop_token) {
//           work(stop_token);
//       });
//   } 
// }
std::unique_ptr<ThreadPool> ThreadPool::instance = nullptr;

void ThreadPool::init(size_t threadLimit) {
  if (threadLimit == 0) {
    threadLimit = std::thread::hardware_concurrency();
  }
  auto& instance = getInstance();
  for (size_t i = 0; i < threadLimit; ++i) {
    instance.threads.emplace_back([&instance](std::stop_token stop_token) {
        instance.work(stop_token);
    });
  }
  
}

ThreadPool& ThreadPool::getInstance() {
  if (instance == nullptr) {
    instance = std::make_unique<ThreadPool>();
  }
  return *instance;
}

void ThreadPool::work(std::stop_token stop_token) {
  while (!stop_token.stop_requested()) {
    std::function<void()> task;
    {
      std::unique_lock<std::mutex> lock(queue_mutex);
      condition.wait(lock, [this] { 
        return stop || !subtasks.empty() || !tasks.empty(); 
      });
      if (stop && subtasks.empty() && tasks.empty())
          return;
      if (!subtasks.empty()) {
        task = std::move(subtasks.front());
        subtasks.pop();
      } else {
        task = std::move(tasks.front());
        tasks.pop();
      }
    }
    task();
  }
}

// add new work item to the pool
template<class F, class... Args>
auto ThreadPool::enqueue(F&& f, Args&&... args) -> std::future<decltype(f(args...))> {
  using return_type = decltype(f(args...));

  auto task = std::make_shared<std::packaged_task<return_type ()>>(
    [args = std::make_tuple(std::forward<Args>(args)...), f = std::move(f)]() {
      return std::apply(f, args);
    }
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

template<class F, class... Args>
auto ThreadPool::enqueue_subtask(F&& f, Args&&... args) -> std::future<decltype(f(args...))> {
  using return_type = decltype(f(args...));

  auto task = std::make_shared<std::packaged_task<return_type ()>>(
    [args = std::make_tuple(std::forward<Args>(args)...), f = std::move(f)]() {
      return std::apply(f, args);
    }
  );

  {
    std::lock_guard<std::mutex> lock(queue_mutex);
    if (stop) {
      throw std::runtime_error("ThreadPool stopped");
    }
    subtasks.emplace([task]() { 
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
  auto& threadPool = ThreadPool::getInstance();
  auto tableName = query->getTargetTable();
  std::lock_guard<std::mutex> lock(table_write[tableName]);
  resultQueue.push(threadPool.enqueue([query = std::move(query)] {
    auto& db = Database::getInstance();
    auto& table = db[query->getTargetTable()];
    table.lock_read();
    auto res = query->execute();
    table.unlock_read();
    return res;
  }));
}

void QueryManager::executeWrite(Query::Ptr &&query) {
  auto tableName = query->getTargetTable();
  auto& mtx = table_write[tableName];
  auto& threadPool = ThreadPool::getInstance();
  mtx.lock();
  // DANGEROUS! the mutex is locked and unlocked in different threads!
  resultQueue.push(threadPool.enqueue([query = std::move(query), &mtx] {
    auto& db = Database::getInstance();
    auto& table = db[query->getTargetTable()];
    table.lock_write(); // wait for read to finish
    auto res = query->execute();
    mtx.unlock();
    table.unlock_write(); // no actual use
    return res;
  }));
}


void QueryManager::executeLoad(Query::Ptr &&query) {
  auto tableName = query->getTargetTable();
  auto& mtx = table_write[tableName];
  auto& threadPool = ThreadPool::getInstance();
  mtx.lock();
  // DANGEROUS! the mutex is locked and unlocked in different threads!
  resultQueue.push(threadPool.enqueue([query = std::move(query), &mtx] {
    auto res = query->execute();
    mtx.unlock();
    return res;
  }));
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

void QueryManager::executeReadWrite(Query::Ptr &&query) {
  auto copyQuery = dynamic_cast<CopyTableQuery *>(query.get());
  if (copyQuery) {
    auto& threadPool = ThreadPool::getInstance();
    auto newTableName = copyQuery->getFileName();
    auto &mtx = table_write[newTableName];
    mtx.lock();
    resultQueue.push(threadPool.enqueue([query = std::move(query), &mtx] {
      auto& db = Database::getInstance();
      auto& table = db[query->getTargetTable()];
      table.lock_read();
      auto res = query->execute();
      table.unlock_read();
      mtx.unlock();
      return res;
    }));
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

void QueryManager::execute(const std::string &queryStr) {
  if (resultQueue.size() > result_size_limit) {
    processResult(&resultQueue.front());
    resultQueue.pop();
  }
  Query::Ptr query = parser->parseQuery(queryStr);
  auto type = query->getQueryType();
  if (type == QueryType::READ) {
    executeRead(std::move(query));
  } else if (type == QueryType::WRITE) {
    executeWrite(std::move(query));
  } else if (type == QueryType::LOAD) {
    executeLoad(std::move(query));
  } else if (type == QueryType::COPYTBL) {
    executeReadWrite(std::move(query));
  } else if (type == QueryType::LISTEN) {
    executeListen(std::move(query));
  } else if (type == QueryType::QUIT) {
    executeQuit(std::move(query));
  }
//   auto result = query->execute();
//   std::cout << ++counter << "\n";
//   if (result->success()) {
//     if (result->display()) {
//       std::cout << *result;
//     } else {
// #ifndef NDEBUG
//       std::cout.flush();
//       std::cerr << *result;
// #endif
//     }
//   } else {
//     std::cout.flush();
//     std::cerr << "QUERY FAILED:\n\t" << *result;
//   }
}