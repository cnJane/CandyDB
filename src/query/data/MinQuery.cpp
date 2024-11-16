#include "MinQuery.h"

#include <algorithm>
#include <future>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "../../db/Database.h"
#include "../QueryResult.h"

constexpr const char *MinQuery::qname;

QueryResult::Ptr MinQuery::execute() {
  using std::literals::string_literals::operator""s;
  Database &db = Database::getInstance();
  try {
    auto &table = db[this->targetTable];
    // single thread ver
    // will be modified later
    /*
    auto result = initCondition(table);
    string resultStr = "ANSWER = ";
    if (result.second) {
      auto numFields = this->operands.size();
      vector<Table::ValueType> minVals(numFields,
    std::numeric_limits<Table::ValueType>::max()); vector<Table::FieldIndex>
    queryIndex(numFields); for (size_t i = 0; i < numFields; i++) {
        queryIndex[i] = table.getFieldIndex(this->operands[i]);
      }
      for (const auto& row : table) {
        if (this->evalCondition(row)) {
          for (size_t i = 0; i < numFields; i++) {
            minVals[i] = std::min(minVals[i], row[queryIndex[i]]);
          }
        }
      }
      cout << resultStr << endl;
      */
    // task-based multi-thread version
    auto result = initCondition(table);
    if (result.second) {
      auto numFields = this->operands.size();
      std::vector<std::future<std::vector<Table::ValueType>>> futures;
      // will be replaced with parsedArgs.threads later. auto detect now
      auto numThreads = std::thread::hardware_concurrency();
      auto chunkSize = static_cast<unsigned int>(table.size()) / numThreads;
      std::vector<Table::FieldIndex> queryIndex(numFields);
      for (size_t i = 0; i < numFields; i++) {
        queryIndex[i] = table.getFieldIndex(this->operands[i]);
      }
      for (unsigned int i = 0; i < numThreads; i++) {
        futures.push_back(
            std::async(std::launch::async, [&queryIndex, &table, i, numFields,
                                            numThreads, chunkSize, this] {
              std::vector<Table::ValueType> minVals(
                  numFields, std::numeric_limits<Table::ValueType>::max());
              auto begin = table.begin() + static_cast<int>(i * chunkSize);
              auto end = (i == numThreads - 1)
                             ? table.end()
                             : begin + static_cast<int>(chunkSize);
              for (auto it = begin; it != end; it++) {
                const auto &row = *it;
                if (this->evalCondition(row)) {
                  for (size_t j = 0; j < numFields; j++) {
                    minVals[j] = std::min(minVals[j], row[queryIndex[j]]);
                  }
                }
              }
              return minVals;
            }));
      }
      std::vector<Table::ValueType> minVals(
          numFields, std::numeric_limits<Table::ValueType>::max());
      for (auto &f : futures) {
        auto minValsPartial = f.get();
        for (size_t i = 0; i < numFields; i++) {
          minVals[i] = std::min(minVals[i], minValsPartial[i]);
        }
      }
      if (minVals[0] == std::numeric_limits<Table::ValueType>::max()) {
        return std::make_unique<NullQueryResult>();
      }
      return std::make_unique<SuccessMsgResult>(minVals);
    }
    return std::make_unique<SuccessMsgResult>(std::vector<Table::ValueType>());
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

std::string MinQuery::toString() {
  return "QUERY = MIN " + this->targetTable + "\"";
}