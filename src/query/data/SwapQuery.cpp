#include "SwapQuery.h"
#include "../../db/Database.h"
#include "../../db/Table.h"

constexpr const char *SwapQuery::qname;

QueryResult::Ptr SwapQuery::execute() {

}

std::string SwapQuery::toString() {
  return "QUERY = SWAP \"" + this->targetTable + "\"";
}