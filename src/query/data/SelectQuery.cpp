//
// Created by jiayin on 18-10-25.
//
#include <map>
#include <future>
#include "SelectQuery.h"

#include "../../db/Database.h"

constexpr const char *SelectQuery::qname;

QueryResult::Ptr SelectQuery::execute() {
  using namespace std;
  if (this->operands.size() < 1) // There must have KEY
    return make_unique<ErrorMsgResult>(
        qname, this->targetTable.c_str(),
        "Invalid number of operands (? operands)."_f % operands.size());
  Database &db = Database::getInstance();
  try {
    std::vector<std::string> output;
    auto &table = db[this->targetTable];
    auto initResult = initCondition(table);
    if (initResult.second){
        auto numFields = this->operands.size();

        std::vector<std::future<std::vector<std::pair<Table::KeyType,std::vector<Table::ValueType>>>>> futures;
        // will be replaced with parsedArgs.threads later. auto detect now
        auto numThreads = thread::hardware_concurrency();
        auto chunkSize = static_cast<unsigned int>(table.size()) / numThreads;

        vector<Table::FieldIndex> queryIndex(numFields - 1);
        std::map<Table::KeyType, std::vector<Table::ValueType>> result;
        for (size_t i = 0; i < numFields - 1;
             i++){ 
            // Key must be included, but no need to be in index
            queryIndex[i] = table.getFieldIndex(this->operands[i + 1]);
        }

        for (unsigned int i = 0; i < numThreads; i++) {
          futures.push_back(std::async(std::launch::async, [&queryIndex, &table, i, numFields, numThreads, chunkSize, this] {
            std::vector<std::pair<Table::KeyType,std::vector<Table::ValueType>>> selectedRows; // May have problem about int
            auto begin = table.begin() + static_cast<int>(i * chunkSize);
            auto end = (i == numThreads - 1) ? table.end() : begin + static_cast<int>(chunkSize);
            for (auto it = begin; it != end; it++) {
              if (this->evalCondition(*it)) {
                std::vector<Table::ValueType> selectedFields;
                for (size_t j = 0; j < numFields - 1; j++) {
                  selectedFields.push_back((*it)[queryIndex[j]]);
                }
                selectedRows.push_back({it->key(),selectedFields});
              }
            }
            return selectedRows;
          }));
        }

        for (auto& f : futures) {
          std::vector<std::pair<Table::KeyType,std::vector<Table::ValueType>>> selectedRowsPartial = f.get();
          for (size_t i = 0; i < selectedRowsPartial.size(); i++) {
            result[selectedRowsPartial[i].first] = std::move(selectedRowsPartial[i].second);
          }
        }
        
        // for (auto it = table.begin(); it != table.end(); ++it) {
        //     if (this->evalCondition(*it)) {
        //         std::vector<Table::ValueType> selectedFields;
        //         for (size_t i = 0; i < numFields - 1; i++) {
        //             selectedFields.push_back((*it)[queryIndex[i]]);
        //         }
        //         result[it->key()] = std::move(selectedFields);
        //     }
        // }

        if (!result.empty()) {
            for (const auto &entry : result) {
                std::string line = "( " + entry.first + " ";
                for (const auto &value : entry.second) {
                    line += std::to_string(value) + " ";
                }
                line += ")";
                output.push_back(line);
            }
        }
    }
    return std::make_unique<SelectResult>(std::move(output));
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

std::string SelectQuery::toString() {
  return "QUERY = SELECT " + this->targetTable + "\"";
}
