#include "SumQuery.h"

#include "../../db/Database.h"
#include "../QueryResult.h"
#include <algorithm>
#include <future>

constexpr const char *SumQuery::qname;

std::string SumQuery::toString() {
  return "QUERY = SUM " + this->targetTable + "\"";
}

QueryResult::Ptr SumQuery::execute() {
  using namespace std;
  Database &db = Database::getInstance();
  try {
    auto &table = db[this->targetTable];
    // task-based multi-thread version
    auto result = initCondition(table);
    string resultStr = "ANSWER = ";
    if (result.second) {
      auto numFields = this->operands.size();
      vector<future<vector<Table::ValueType>>> futures;
      // will be replaced with parsedArgs.threads later. auto detect now
      auto numThreads = thread::hardware_concurrency();
      auto chunkSize = static_cast<unsigned int>(table.size()) / numThreads;
      vector<Table::FieldIndex> queryIndex(numFields);
      for (size_t i = 0; i < numFields; i++) {
        queryIndex[i] = table.getFieldIndex(this->operands[i]);
      }
      for (unsigned int i = 0; i < numThreads; i++) {
        futures.push_back(
            std::async(std::launch::async, [&queryIndex, &table, i, numFields,
                                            numThreads, chunkSize, this] {
              vector<Table::ValueType> sumVals(numFields, 0);
              auto begin = table.begin() + static_cast<int>(i * chunkSize);
              auto end = (i == numThreads - 1)
                             ? table.end()
                             : begin + static_cast<int>(chunkSize);
              for (auto it = begin; it != end; it++) {
                const auto &row = *it;
                if (this->evalCondition(row)) {
                  for (size_t j = 0; j < numFields; j++) {
                    sumVals[j] += row[queryIndex[j]];
                  }
                }
              }
              return sumVals;
            }));
      }
      vector<Table::ValueType> sumVals(numFields, 0);
      for (auto &f : futures) {
        auto maxValsPartial = f.get();
        for (size_t i = 0; i < numFields; i++) {
          sumVals[i] += maxValsPartial[i];
        }
      }
      resultStr += ("( ");
      for (size_t i = 0; i < numFields; i++) {
        resultStr += std::to_string(sumVals[i]);
        resultStr += " ";
      }
      resultStr += ")";
    }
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