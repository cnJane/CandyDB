#include "SumQuery.h"

#include <algorithm>
#include <future>
#include "../../db/Database.h"
#include "../QueryResult.h"

constexpr const char *SumQuery::qname;

std::string SumQuery::toString() {
  return "QUERY = SUM " + this->targetTable + "\"";
}

QueryResult::Ptr execute() {
    
}