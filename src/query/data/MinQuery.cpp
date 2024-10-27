#include "MinQuery.h"

#include <algorithm>
#include <iostream>
#include "../../db/Database.h"
#include "../QueryResult.h"

constexpr const char *MinQuery::qname;

QueryResult::Ptr MinQuery::execute() {
  std::cerr << "MinQuery is executed" << std::endl;
  using namespace std;
  Database &db = Database::getInstance();
  try {
      auto &table = db[this->targetTable];
      // single thread ver
      // will be modified later
      auto result = initCondition(table);
      string resultStr = "ANSWER = ";
      if (result.second) {
        auto numFields = this->operands.size();
        vector<Table::ValueType> minVals(numFields, std::numeric_limits<Table::ValueType>::max());
        vector<Table::FieldIndex> queryIndex(numFields);
        for (const auto& row : table) {
          if (this->evalCondition(row)) {
            for (size_t i = 0; i < numFields; i++) {
              minVals[i] = std::min(minVals[i], row[queryIndex[i]]);
            }
          }
        }
        // result string: ( minVal1, minVal2, ... )
        resultStr += ("( ");
        for (size_t i = 0; i < numFields; i++) {
          resultStr += std::to_string(minVals[i]);
          resultStr += " ";
        }
        resultStr += ")";
      }
      cout << resultStr << endl;
      return make_unique<SuccessMsgResult>(qname, resultStr);
  } catch (const TableNameNotFound &e) {
    return make_unique<ErrorMsgResult>(qname, this->targetTable,
                                       "No such table."s);
  } catch (const IllFormedQueryCondition &e) {
    return make_unique<ErrorMsgResult>(qname, this->targetTable, e.what());
  } catch (const invalid_argument &e) {
    // Cannot convert operand to string
    return make_unique<ErrorMsgResult>(qname, this->targetTable,
                                       "Unknown error '?'"_f % e.what());
  } catch (const exception &e) {
    return make_unique<ErrorMsgResult>(qname, this->targetTable,
                                       "Unkonwn error '?'."_f % e.what());
  }
}


std::string MinQuery::toString() {
    return "QUERY = MIN " + this->targetTable + "\"";
}