#include "CountQuery.h"

#include <iostream>
#include <memory>
#include <string>

#include "../../db/Database.h"
#include "../QueryManager.h"

QueryResult::Ptr CountQuery::execute() {
  using std::literals::string_literals::operator""s;
  if (this->operands.size() != 0)
    return std::make_unique<ErrorMsgResult>(
        qname, this->targetTable.c_str(),
        "Invalid number of operands (? operands)."_f % operands.size());
  Database &db = Database::getInstance();
  try {
    int counter = 0;
    auto &table = db[this->targetTable];
    // auto& threadPool = ThreadPool::getInstance();
    auto result = initCondition(table);
    auto current_end = table.end();
    if (result.second) {
      for (auto it = table.begin(); it != current_end; ++it) {
        if (this->evalCondition(*it)) {
          // Count
          counter++;
        }
      }
    }
    return std::make_unique<SuccessMsgResult>(counter);
  } catch (const TableNameNotFound &e) {
    return std::make_unique<ErrorMsgResult>(qname, this->targetTable,
                                            "No such table."s);
  } catch (const IllFormedQueryCondition &e) {
    return std::make_unique<ErrorMsgResult>(qname, this->targetTable, e.what());
  } catch (const std::invalid_argument &e) {
    // Cannot convert operand to string
    return std::make_unique<ErrorMsgResult>(qname, this->targetTable,
                                            "Unknown error '?'"_f % e.what());
  } catch (const std::exception &e) {
    return std::make_unique<ErrorMsgResult>(qname, this->targetTable,
                                            "Unkonwn error '?'."_f % e.what());
  }
}

std::string CountQuery::toString() {
  return "QUERY = COUNT " + this->targetTable + "\"";
}