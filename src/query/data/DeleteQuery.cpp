#include "DeleteQuery.h"

#include <chrono>
#include <future>
#include <iostream>
#include <memory>
#include <ranges>
#include <string>
#include <vector>

#include "../../db/Database.h"
#include "../QueryManager.h"

QueryResult::Ptr DeleteQuery::execute() {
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

      std::vector<bool> delete_flag;
      delete_flag.reserve(table.size());
      delete_flag.assign(table.size(), false);
      for (auto it = table.begin(); it != table.end(); it++) {
        if (this->evalCondition(*it)) {
          // Delete
          delete_flag[static_cast<size_t>(it - table.begin())] = true;
        }
      }

#ifdef SHOW_TIME
      auto search_end = std::chrono::high_resolution_clock::now();
#endif

      counter = table.DeleteRows(delete_flag);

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
      std::vector<bool> delete_flag(table.size(), false);
      std::vector<int> delete_reason(table.size(), 0);

      std::vector<std::future<void>> futures;
      auto thread_num = SUBTASK_LIMIT;
      auto chunk_size = static_cast<unsigned int>(table.size()) / thread_num;

      for (unsigned int i = 0; i < thread_num; i++) {
        auto begin = table.begin() + static_cast<int>(i * chunk_size);
        auto end = (i == thread_num - 1) ? table.end()
                                         : begin + static_cast<int>(chunk_size);
        // std::cerr << "Thread " << i << ": " << begin - table.begin() << " "
        //           << end - table.begin() << std::endl;
        auto offset = static_cast<size_t>(begin - table.begin());
        futures.push_back(threadPool.enqueue_subtask([offset, begin, end,
                                                      &delete_flag,
                                                      &delete_reason, this,
                                                      &table, chunk_size] {
          for (auto it = begin; it != end; ++it) {
            // Delete only if the entry is not already marked as deleted
            if (this->evalCondition(*it, delete_reason,
                                    offset + static_cast<size_t>(it - begin))) {
              delete_flag[offset + static_cast<size_t>(it - begin)] = true;
            }
            if (offset == static_cast<size_t>(2 * chunk_size)) {
              // print delete_flag
              for (size_t i = 0; i < delete_flag.size(); i++) {
                if (!table.isDeleted(i)) {
                  if (delete_flag[i]) {
                    std::cerr << "1";
                  } else {
                    std::cerr << "0";
                  }
                }
              }
              std::cerr << std::endl;
            }
          }
        }));
      }
      for (auto &f : futures) {
        f.get();
      }

#ifdef SHOW_TIME
      auto search_end = std::chrono::high_resolution_clock::now();
#endif

      std::cerr << "\n";

      // print delete_flag
      for (size_t i = 0; i < delete_flag.size(); i++) {
        if (!table.isDeleted(i)) {
          if (delete_flag[i]) {
            std::cerr << "1";
          } else {
            std::cerr << "0";
          }
        }
      }
      std::cerr << std::endl;

      // print delete_reason
      for (size_t i = 0; i < delete_reason.size(); i++) {
        if (!table.isDeleted(i)) {
          std::cerr << delete_reason[i];
        }
      }
      std::cerr << std::endl;

      counter = table.DeleteRows(delete_flag);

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

std::string DeleteQuery::toString() {
  return "QUERY = DELETE " + this->targetTable + "\"";
}
