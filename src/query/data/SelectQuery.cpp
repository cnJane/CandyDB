//
// Created by jiayin on 18-10-25.
//

#include <map>
#include <future>
#include "SelectQuery.h"

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <execution>
#include <queue>

#include "../../db/Database.h"

std::vector<std::pair<Table::KeyType, std::string>> mergeSort(
    std::vector<std::vector<std::pair<Table::KeyType, std::string>>>& sortedResults, unsigned int numThreads) {
    using PairType = std::pair<Table::KeyType, std::string>;

    // 每次归并一半的序列，直到合并成一个
    while (sortedResults.size() > 1) {
        std::vector<std::future<std::vector<PairType>>> mergeFutures;
        std::vector<std::vector<PairType>> nextLevelResults;

        // 为当前层归并任务创建线程
        for (size_t i = 0; i < sortedResults.size(); i += 2) {
            if (i + 1 < sortedResults.size()) {
                mergeFutures.push_back(std::async(std::launch::async, [&sortedResults, i] {
                    std::vector<PairType> mergedResult;
                    auto& left = sortedResults[i];
                    auto& right = sortedResults[i + 1];

                    // 两路归并
                    auto it1 = left.begin();
                    auto it2 = right.begin();
                    while (it1 != left.end() && it2 != right.end()) {
                        if (it1->first <= it2->first) {
                            mergedResult.push_back(*it1++);
                        } else {
                            mergedResult.push_back(*it2++);
                        }
                    }
                    mergedResult.insert(mergedResult.end(), it1, left.end());
                    mergedResult.insert(mergedResult.end(), it2, right.end());
                    return mergedResult;
                }));
            } else {
                // 单独的结果直接进入下一层
                nextLevelResults.push_back(std::move(sortedResults[i]));
            }
        }

        // 收集归并结果
        for (auto& future : mergeFutures) {
            nextLevelResults.push_back(future.get());
        }

        // 更新当前层的结果
        sortedResults = std::move(nextLevelResults);
    }

    return sortedResults.front();
}

QueryResult::Ptr SelectQuery::execute() {
  using std::literals::string_literals::operator""s;
  if (this->operands.size() < 1){ // There must have KEY
    return std::make_unique<ErrorMsgResult>(
        qname, this->targetTable.c_str(),
        "Invalid number of operands (? operands)."_f % operands.size());
  }
  Database &db = Database::getInstance();
  try {
    std::vector<std::string> output;
    auto &table = db[this->targetTable];
    auto initResult = initCondition(table);
    if (initResult.second){
      auto numFields = this->operands.size();

      std::vector<std::future<std::vector<std::pair<Table::KeyType,std::string>>>> futures;

      // will be replaced with parsedArgs.threads later. auto detect now
      auto numThreads = std::thread::hardware_concurrency();
      //unsigned int numThreads = 1;
      auto chunkSize = static_cast<unsigned int>(table.size()) / numThreads;

      std::vector<Table::FieldIndex> queryIndex(numFields - 1);
      //std::vector<std::pair<Table::KeyType, std::string>> result;
      for (size_t i = 0; i < numFields - 1; i++){ 
        // Key must be included, but no need to be in index
        queryIndex[i] = table.getFieldIndex(this->operands[i + 1]);
      }

      for (unsigned int i = 0; i < numThreads; i++) {
        futures.push_back(std::async(std::launch::async, [&queryIndex, &table, i, numFields, 
                                                          numThreads, chunkSize, this] {
          std::vector<std::pair<Table::KeyType,std::string>> selectedRows; // May have problem about int
          auto begin = table.begin() + static_cast<int>(i * chunkSize);
          auto end = (i == numThreads - 1) ? table.end() : begin + static_cast<int>(chunkSize);

          for (auto it = begin; it != end; it++) {
            const auto &row = *it;
            if (this->evalCondition(row)) {
              std::string selectedFields = "";
              for (size_t j = 0; j < numFields - 1; j++) {
                selectedFields += " " + std::to_string(row[queryIndex[j]]);
                //selectedFields.push_back(row[queryIndex[j]]);
              }
              selectedRows.push_back({it->key(),selectedFields});
            }
          }
          std::sort(selectedRows.begin(), selectedRows.end(), 
                [](const auto &a, const auto &b){
                    return a.first <= b.first;
                });
          return selectedRows;
        }));
      }

      std::vector<std::vector<std::pair<Table::KeyType, std::string>>> partialResults;
      // std::vector<std::pair<Table::KeyType,std::vector<Table::ValueType>>> selectedRowsPartial;
      for (auto& f : futures) {
        //auto selectedRowsPartial = f.get();
        partialResults.push_back(f.get());
        //result.insert(result.end(), selectedRowsPartial.begin(), selectedRowsPartial.end());
        // for (size_t i = 0; i < selectedRowsPartial.size(); i++) {
        //   result[selectedRowsPartial[i].first] = std::move(selectedRowsPartial[i].second);
        // }
      }

      auto result = mergeSort(partialResults, numThreads);

      // std::sort(result.begin(), result.end(), 
      //           [](const auto &a, const auto &b){
      //               return a.first <= b.first;
      //           });

      if (!result.empty()) {
        for (const auto &entry : result) {
          std::string line = "( " + entry.first + entry.second + " )";
          output.push_back(line);
        }
      }
    }
    return std::make_unique<SelectResult>(std::move(output));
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

// QueryResult::Ptr SelectQuery::execute() {
//   using std::literals::string_literals::operator""s;
//   if (this->operands.size() < 1){ // There must have KEY
//     return std::make_unique<ErrorMsgResult>(
//         qname, this->targetTable.c_str(),
//         "Invalid number of operands (? operands)."_f % operands.size());
//   }
//   Database &db = Database::getInstance();
//   try {
//     std::vector<std::string> output;
//     auto &table = db[this->targetTable];
//     auto initResult = initCondition(table);
//     if (initResult.second){
//       auto numFields = this->operands.size();

//       std::vector<std::future<std::vector<std::pair<Table::KeyType,std::vector<Table::ValueType>>>>> futures;
//       // will be replaced with parsedArgs.threads later. auto detect now
//       auto numThreads = std::thread::hardware_concurrency();
//       auto chunkSize = static_cast<unsigned int>(table.size()) / numThreads;

//       std::vector<Table::FieldIndex> queryIndex(numFields - 1);
//       std::map<Table::KeyType, std::vector<Table::ValueType>> result;
//       for (size_t i = 0; i < numFields - 1; i++){ 
//         // Key must be included, but no need to be in index
//         queryIndex[i] = table.getFieldIndex(this->operands[i + 1]);
//       }

//       for (unsigned int i = 0; i < numThreads; i++) {
//         futures.push_back(std::async(std::launch::async, [&queryIndex, &table, i, numFields, numThreads, chunkSize, this] {
//           std::vector<std::pair<Table::KeyType,std::vector<Table::ValueType>>> selectedRows; // May have problem about int
//           auto begin = table.begin() + static_cast<int>(i * chunkSize);
//           auto end = (i == numThreads - 1) ? table.end() : begin + static_cast<int>(chunkSize);
//           for (auto it = begin; it != end; it++) {
//             if (this->evalCondition(*it)) {
//               std::vector<Table::ValueType> selectedFields;
//               for (size_t j = 0; j < numFields - 1; j++) {
//                 selectedFields.push_back((*it)[queryIndex[j]]);
//               }
//               selectedRows.push_back({it->key(),selectedFields});
//             }
//           }
//           return selectedRows;
//         }));
//       }
    

//       for (auto& f : futures) {
//         std::vector<std::pair<Table::KeyType,std::vector<Table::ValueType>>> selectedRowsPartial = f.get();
//         for (size_t i = 0; i < selectedRowsPartial.size(); i++) {
//           result[selectedRowsPartial[i].first] = std::move(selectedRowsPartial[i].second);
//         }
//       }

//       if (!result.empty()) {
//         for (const auto &entry : result) {
//           std::string line = "( " + entry.first + " ";
//           for (const auto &value : entry.second) {
//             line += std::to_string(value) + " ";
//           }
//           line += ")";
//           output.push_back(line);
//         }
//       }
//     }
//     return std::make_unique<SelectResult>(std::move(output));
//   } catch (const TableNameNotFound &e) {
//     return std::make_unique<ErrorMsgResult>(qname, this->targetTable,
//                                             "No such table."s);
//   } catch (const IllFormedQueryCondition &e) {
//     return std::make_unique<ErrorMsgResult>(qname, this->targetTable, e.what());
//   } catch (const std::invalid_argument &e) {
//     // Cannot convert operand to string
//     return std::make_unique<ErrorMsgResult>(qname, this->targetTable,
//                                             "Unknown error '?'"_f % e.what());
//   } catch (const std::exception &e) {
//     return std::make_unique<ErrorMsgResult>(qname, this->targetTable,
//                                             "Unkonwn error '?'."_f % e.what());
//   }
// }

std::string SelectQuery::toString() {
  return "QUERY = SELECT " + this->targetTable + "\"";
}
