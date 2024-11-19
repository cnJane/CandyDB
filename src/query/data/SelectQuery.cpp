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
    std::vector<std::pair<Table::KeyType, std::string>>* data, unsigned int numThreads) {
    // 数据量小于线程数时，直接单线程排序
    if (data->size() <= numThreads) {
        std::sort(data->begin(), data->end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        return *data;
    }

    // 划分数据块
    size_t chunkSize = data->size() / numThreads;
    std::vector<std::future<void>> futures;
    std::vector<std::vector<std::pair<Table::KeyType, std::string>>> sortedChunks(numThreads);

    // 并行对每个数据块排序
    for (unsigned int i = 0; i < numThreads; ++i) {
        futures.push_back(std::async(std::launch::async, [data, &sortedChunks, chunkSize, i, numThreads]() {
            size_t start = i * chunkSize;
            size_t end = (i == numThreads - 1) ? data->size() : start + chunkSize;

            sortedChunks[i] = std::vector<std::pair<Table::KeyType, std::string>>(data->begin() + (long) start, data->begin() + (long) end);
            std::sort(sortedChunks[i].begin(), sortedChunks[i].end(),
                      [](const auto& a, const auto& b) { return a.first < b.first; });
        }));
    }

    // 等待所有线程完成
    for (auto& f : futures) {
        f.get();
    }

    // 并行归并
    while (sortedChunks.size() > 1) {
        std::vector<std::future<std::vector<std::pair<Table::KeyType, std::string>>>> mergeFutures;
        std::vector<std::vector<std::pair<Table::KeyType, std::string>>> nextLevelChunks;

        for (size_t i = 0; i < sortedChunks.size(); i += 2) {
            if (i + 1 < sortedChunks.size()) {
                mergeFutures.push_back(std::async(std::launch::async, [&sortedChunks, i]() {
                    auto& left = sortedChunks[i];
                    auto& right = sortedChunks[i + 1];

                    std::vector<std::pair<Table::KeyType, std::string>> mergedResult;
                    auto it1 = left.begin();
                    auto it2 = right.begin();

                    // 两路归并
                    while (it1 != left.end() && it2 != right.end()) {
                        if (it1->first <= it2->first) {
                            mergedResult.push_back(std::move(*it1++));
                        } else {
                            mergedResult.push_back(std::move(*it2++));
                        }
                    }
                    mergedResult.insert(mergedResult.end(), std::make_move_iterator(it1), std::make_move_iterator(left.end()));
                    mergedResult.insert(mergedResult.end(), std::make_move_iterator(it2), std::make_move_iterator(right.end()));

                    return mergedResult;
                }));
            } else {
                // 单独的结果直接进入下一层
                nextLevelChunks.push_back(std::move(sortedChunks[i]));
            }
        }

        // 收集合并结果
        for (auto& future : mergeFutures) {
            nextLevelChunks.push_back(future.get());
        }

        sortedChunks = std::move(nextLevelChunks);
    }

    return std::move(sortedChunks.front());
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
      
      std::vector<std::vector<std::pair<Table::KeyType, std::string>>> partialResults(numThreads);
      std::vector<std::future<void>> futures;
      for (unsigned int i = 0; i < numThreads; i++) {
          futures.push_back(std::async(std::launch::async, [&queryIndex, &table, i, numFields,
                                                            numThreads, chunkSize, this, &partialResults]() {
              auto begin = table.begin() + static_cast<int>(i * chunkSize);
              auto end = (i == numThreads - 1) ? table.end() : begin + static_cast<int>(chunkSize);

              // 筛选并排序局部结果，直接写入 partialResults
              for (auto it = begin; it != end; it++) {
                  const auto& row = *it;
                  if (this->evalCondition(row)) {
                      std::string selectedFields;
                      for (size_t j = 0; j < numFields - 1; j++) {
                          selectedFields += " " + std::to_string(row[queryIndex[j]]);
                      }
                      partialResults[i].emplace_back(it->key(), std::move(selectedFields));
                  }
              }

              // 局部排序
              std::sort(partialResults[i].begin(), partialResults[i].end(),
                        [](const auto& a, const auto& b) { return a.first < b.first; });
          }));
      }

      //std::vector<std::vector<std::pair<Table::KeyType, std::string>>> partialResults;
      // std::vector<std::pair<Table::KeyType,std::vector<Table::ValueType>>> selectedRowsPartial;
      for (auto& f : futures) {
        f.get();
        //auto selectedRowsPartial = f.get();
        //partialResults.push_back(f.get());
        //result.insert(result.end(), selectedRowsPartial.begin(), selectedRowsPartial.end());
        // for (size_t i = 0; i < selectedRowsPartial.size(); i++) {
        //   result[selectedRowsPartial[i].first] = std::move(selectedRowsPartial[i].second);
        // }
      }

      std::vector<std::pair<Table::KeyType, std::string>> result;
      for (auto& partial : partialResults) {
          result.insert(result.end(), std::make_move_iterator(partial.begin()), std::make_move_iterator(partial.end()));
      }
      
      result = mergeSort(&result, numThreads);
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
