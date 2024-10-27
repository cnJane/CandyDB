#include "MinQuery.h"

#include <algorithm>
#include "../../db/Database.h"
#include "../QueryResult.h"

QueryResult::Ptr MinQuery::execute() {

}


std::string MinQuery::toString() {
    return "QUERY = MIN " + this->targetTable + "\"";
}