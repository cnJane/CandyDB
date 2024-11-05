#ifndef PROJECT_QUERYMANAGER_H
#define PROJECT_QUERYMANAGER_H

#include <string>
#include <unordered_map>
#include <queue>
#include <future>
#include "Query.h"

class QueryManager {
    std::unordered_map<std::string, std::queue<std::future<QueryResult::Ptr>>> loadToTable;
    std::unordered_map<std::string, std::queue<std::future<QueryResult::Ptr>>> readOnTable;
    int maxConcurrentQuery, numHardwareThreads;
    QueryResult::Ptr executeRead(Query::Ptr&& query);
    QueryResult::Ptr executeWrite(Query::Ptr&& query);
    QueryResult::Ptr executeLoad(Query::Ptr&& query);
    QueryResult::Ptr executeQuit(Query::Ptr&& query);

public:
    QueryManager(int maxConcurrentQuery, int numHardwareThreads)
        : maxConcurrentQuery(maxConcurrentQuery), numHardwareThreads(numHardwareThreads) {}

    QueryResult::Ptr execute(Query::Ptr&& query);
};

#endif //PROJECT_QUERYMANAGER_H
