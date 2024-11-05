#include "QueryManager.h"

#include <string>
#include <unordered_map>
#include <queue>
#include <future>
#include <iostream>
void QueryManager::processResult(std::future<QueryResult::Ptr>& future) {
  auto result = future.get();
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

void QueryManager::executeRead(Query::Ptr&& query) {

}

void QueryManager::execute(Query::Ptr&& query) {
  auto type = query->getQueryType();
  if (type == QueryType::READ) {
    executeRead(std::move(query));
  } else if (type == QueryType::WRITE) {
    executeWrite(std::move(query));
  } else if (type == QueryType::LOAD) {
    executeLoad(std::move(query));
  } else if (type == QueryType::QUIT) {
    executeQuit(std::move(query));
  }
}