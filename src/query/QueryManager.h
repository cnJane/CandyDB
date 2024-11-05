#ifndef PROJECT_QUERYMANAGER_H
#define PROJECT_QUERYMANAGER_H

#include <string>
#include <unordered_map>
#include <queue>
#include <future>
#include "Query.h"

class QueryManager {
  std::unordered_map<std::string, size_t> writeToTable; // LOAD is also write
  std::unordered_map<std::string, size_t> readOnTable;
  size_t maxConcurrentQuery, numHardwareThreads;
  size_t counter = 0;
  size_t backQueryID = 0;
  std::queue<std::future<QueryResult::Ptr>> resultQueue;
  void executeRead(Query::Ptr&& query);
  void executeWrite(Query::Ptr&& query);
  void executeLoad(Query::Ptr&& query);
  void executeQuit(Query::Ptr&& query);
  void processResult(std::future<QueryResult::Ptr>& future);

public:
  QueryManager(size_t maxConcurrentQuery, size_t numHardwareThreads)
      : maxConcurrentQuery(maxConcurrentQuery), numHardwareThreads(numHardwareThreads) {}

  void execute(Query::Ptr&& query);
};

#endif //PROJECT_QUERYMANAGER_H
