#include "MaxQuery.h"

#include <algorithm>
#include <iostream>
#include <future>
#include "../../db/Database.h"
#include "../QueryResult.h"

constexpr const char *MaxQuery::qname;

std::string MaxQuery::toString() {
    return "QUERY = MAX " + this->targetTable + "\"";
}