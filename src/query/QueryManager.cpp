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
         backQueryID - frontQueryID + 1 > maxConcurrentQuery) {
    processResult(&resultQueue.front());
    resultQueue.pop();
    frontQueryID++;
  }
  ++backQueryID;
  resultQueue.push(std::async(std::launch::async, [query = std::move(query)]() {
    return query->execute();
  }));
  readOnTable[tableName] = backQueryID;
}

void QueryManager::executeWrite(Query::Ptr &&query) {
  auto tableName = query->getTargetTable();
  auto frontQueryID = backQueryID + 1 - resultQueue.size();
  auto latestLoad = writeToTable[tableName];
  auto latestRead = readOnTable[tableName];
  auto latestToProcess = std::max(latestLoad, latestRead);
  while (frontQueryID <= latestToProcess ||
         backQueryID - frontQueryID + 1 > maxConcurrentQuery) {
    processResult(&resultQueue.front());
    resultQueue.pop();
    frontQueryID++;
  }
  ++backQueryID;
  resultQueue.push(std::async(std::launch::async, [query = std::move(query)]() {
    return query->execute();
  }));
  writeToTable[tableName] = backQueryID;
}

void QueryManager::executeLoad(Query::Ptr &&query) {
  auto tableName = query->getTargetTable();
  auto frontQueryID = backQueryID + 1 - resultQueue.size();
  while (backQueryID - frontQueryID + 1 > maxConcurrentQuery) {
    processResult(&resultQueue.front());
    resultQueue.pop();
    frontQueryID++;
  }
  ++backQueryID;
  resultQueue.push(std::async(std::launch::async, [query = std::move(query)]() {
    return query->execute();
  }));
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