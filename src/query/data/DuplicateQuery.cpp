#include "DuplicateQuery.h"

#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../../db/Database.h"
#include "../QueryManager.h"

QueryResult::Ptr DuplicateQuery::execute() {
  using std::literals::string_literals::operator""s;
  if (this->operands.size() != 0)
    return std::make_unique<ErrorMsgResult>(
        qname, this->targetTable.c_str(),
        "Invalid number of operands (? operands)."_f % operands.size());
  Database &db = Database::getInstance();
  try {
    Table::SizeType counter = 0;
    auto &table = db[this->targetTable];
    auto result = initCondition(table);
    auto &threadPool = ThreadPool::getInstance();
    if (result.second) {
#ifdef SINGLE_THREAD
#ifdef SHOW_TIME
      auto start = std::chrono::high_resolution_clock::now();
#endif
      std::vector<long> duplicate_indices;
      for (auto it = table.begin(); it != table.end(); ++it) {
        if (this->evalCondition(*it)) {
          // Duplicate
          auto key = it->key() + "_copy";
          if (table[key] == nullptr) { // avoid overwriting
            duplicate_indices.emplace_back(it - table.begin());
            counter++;
          }
        }
      }

#ifdef SHOW_TIME
      auto search_end = std::chrono::high_resolution_clock::now();
#endif

      for (long &duplicate_index : duplicate_indices) {
        table.DuplicateRow(static_cast<size_t>(duplicate_index));
      }

#ifdef SHOW_TIME
      auto end = std::chrono::high_resolution_clock::now();
      auto search_duration =
          std::chrono::duration_cast<std::chrono::microseconds>(search_end -
                                                                start);
      auto duration =
          std::chrono::duration_cast<std::chrono::microseconds>(end - start);
      std::cout << "Search: " << search_duration.count() << "us" << std::endl;
      std::cout << "Total: " << duration.count() << "us" << std::endl;
#endif
#else
#ifdef SHOW_TIME
      auto start = std::chrono::high_resolution_clock::now();
#endif
      std::vector<
          std::future<std::pair<std::vector<size_t>, std::vector<size_t>>>>
          futures;
      auto thread_num = SUBTASK_LIMIT;
      auto chunk_size = static_cast<unsigned int>(table.size()) / thread_num;
      auto task = [&table, this, thread_num, chunk_size](size_t i) {
        auto begin = table.begin() + static_cast<int>(i * chunk_size);
        auto end = (i == thread_num - 1) ? table.end()
                                         : begin + static_cast<int>(chunk_size);
        std::vector<size_t> deleted_indices;
        std::vector<size_t> insert_indices;
        for (auto it = begin; it != end; ++it) {
          if (this->evalCondition(*it) &&
              table[it->key() + "_copy"] == nullptr) { // avoid overwriting
            if (table.CheckDuplicateTargetExistence(it)) {
              deleted_indices.emplace_back(
                  static_cast<size_t>(it - table.begin()));
            } else {
              insert_indices.emplace_back(
                  static_cast<size_t>(it - table.begin()));
            }
          }
        }
        return std::make_pair(std::move(deleted_indices),
                              std::move(insert_indices));
      };

      for (unsigned int i = 0; i < thread_num - 1; i++) {
        futures.push_back(threadPool.enqueue_subtask([&task, i] { return task(i); }));
      }
      auto [deleted_indices, insert_indices] = task(thread_num - 1);
      for (auto &f : futures) {
        auto sub_indices = f.get();
        deleted_indices.insert(deleted_indices.end(), sub_indices.first.begin(),
                               sub_indices.first.end());
        insert_indices.insert(insert_indices.end(), sub_indices.second.begin(),
                              sub_indices.second.end());
      }
      auto deleted_counter = deleted_indices.size();
      auto insert_counter = insert_indices.size();
      counter = deleted_counter + insert_counter;
      // std::vector<size_t> indices = std::move(deleted_indices);
      // indices.insert(indices.end(), insert_indices.begin(),
      //                insert_indices.end());

#ifdef SHOW_TIME
      auto search_end = std::chrono::high_resolution_clock::now();
#endif
      auto original_size = table.size();
      table.ReserveData(insert_counter);
      std::vector<std::future<void>> copy_futures;
      auto copy_chunk_size = counter / thread_num;
      for (unsigned int i = 0; i < thread_num; i++) {
        copy_futures.push_back(threadPool.enqueue_subtask(
            [&table, &insert_indices, original_size, copy_chunk_size, i, thread_num]() {
              size_t start = i * copy_chunk_size;
              size_t end =  (i == thread_num - 1)
                                ? insert_indices.size()
                                : start + copy_chunk_size;
              for (size_t j = start; j < end; j++) {
                table.DuplicateInsert(insert_indices[j], original_size + j);
              }
            }));
      }

      for (auto src : deleted_indices) {
        table.DuplicateDeleted(src);
      }

      auto tb_begin = table.begin();

      size_t end = insert_indices.size();
      for (size_t idx = 0; idx < end; idx++) {
        table.insert_to_key_map((tb_begin + static_cast<int>(insert_indices[idx]))->key() + "_copy", idx + original_size);
      }

      // std::vector<std::future<void>> copy_futures;
      // auto copy_chunk_size = counter / thread_num;
      for (auto &f : copy_futures) {
        f.get();
      }
      
      
      // for (unsigned int i = 0; i < thread_num; i++) {
      //   auto begin = indices.begin() + static_cast<int>(i * copy_chunk_size);
      //   auto end = (i == thread_num - 1)
      //                  ? indices.end()
      //                  : begin + static_cast<int>(copy_chunk_size);
      //   auto offset = static_cast<size_t>(begin - indices.begin());
      //   copy_futures.push_back(threadPool.enqueue_subtask(
      //       [offset, begin, end, &table, deleted_counter, original_size] {
      //         for (auto it = begin; it != end; ++it) {
      //           if (static_cast<size_t>(it - begin) <
      //               deleted_counter) { // Overwrite deleted entry
      //             table.DuplicateDeleted(*it);
      //           } else {
      //             // Insert new entry
      //             table.DuplicateInsert(*it,
      //                                   original_size + offset +
      //                                       static_cast<size_t>(it - begin) -
      //                                       deleted_counter);
      //           }
      //         }
      //       }));
      // }

      // for (auto &f : copy_futures) {
      //   f.get();
      // }

#ifdef SHOW_TIME
      auto end = std::chrono::high_resolution_clock::now();
      auto search_duration =
          std::chrono::duration_cast<std::chrono::microseconds>(search_end -
                                                                start);
      auto copy_duration =
          std::chrono::duration_cast<std::chrono::microseconds>(end -
                                                                search_end);
      auto duration =
          std::chrono::duration_cast<std::chrono::microseconds>(end - start);
      std::cerr << "----- Time Report on DUPLICATE -----\n";
      std::cerr << "Search: " << search_duration.count() << "us" << std::endl;
      std::cerr << "Copy: " << copy_duration.count() << "us" << std::endl;
      std::cerr << "Total: " << duration.count() << "us" << std::endl;
#endif
#endif
    }
    return std::make_unique<RecordCountResult>(counter);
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

std::string DuplicateQuery::toString() {
  return "QUERY = DUPLICATE " + this->targetTable + "\"";
}
