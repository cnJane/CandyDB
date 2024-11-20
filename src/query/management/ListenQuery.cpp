#include "ListenQuery.h"

#include <memory>
#include <string>

#include "../../db/Database.h"

std::string ListenQuery::toString() { return "QUERY = Quit"; }

QueryResult::Ptr ListenQuery::execute() {
  return std::make_unique<SuccessMsgResult>(qname);
}