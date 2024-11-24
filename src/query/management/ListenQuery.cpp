#include "ListenQuery.h"

#include <memory>
#include <string>

#include "../../db/Database.h"

std::string ListenQuery::toString() { return "QUERY = Quit"; }

QueryResult::Ptr ListenQuery::execute() {
  std::string file_name;
  if (const size_t pos = file_to_listen.find_last_of('/');
      pos != std::string::npos) {
    file_name = file_to_listen.substr(pos + 1);
  } else {
    file_name = file_to_listen;
  }
  if (success)
    return std::make_unique<SuccessMsgResult>(std::string(msg) + file_name);

  return std::make_unique<ErrorMsgResult>(qname, "Failed to listen to file");
}