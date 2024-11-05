#include "QueryManager.h"

#include <string>
#include <unordered_map>
#include <queue>
#include <future>


QueryResult::Ptr QueryManager::execute(Query::Ptr&& query) {
    auto type = query->getQueryType();
    if (type == QueryType::READ) {
        return executeRead(std::move(query));
    } else if (type == QueryType::WRITE) {
        return executeWrite(std::move(query));
    } else if (type == QueryType::LOAD) {
        return executeLoad(std::move(query));
    } else if (type == QueryType::QUIT) {
        return executeQuit(std::move(query));
    } else {
        return std::make_unique<NullQueryResult>();
    }
}