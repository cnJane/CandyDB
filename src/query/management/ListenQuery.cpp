#include "ListenQuery.h"

#include <memory>
#include <string>
#include <iostream>

std::string ListenQuery::toString() { return "QUERY = Quit"; }

QueryResult::Ptr ListenQuery::execute(Table &table) {
  throw std::logic_error("This function should not be called");
}

QueryResult::Ptr ListenQuery::execute_noarg() {
  if (success){
    std::string result = "ANSWER = ( listening from ? )"_f % file_to_listen;
    return std::make_unique<SuccessMsgResult>(result);
  }

  return std::make_unique<ErrorMsgResult>(qname, "Failed to listen to file");
}