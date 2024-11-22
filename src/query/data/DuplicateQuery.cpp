#include "DuplicateQuery.h"

#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../../db/Database.h"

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
      std::vector<bool> duplicate_flags(table.size(), false);

      std::vector<std::future<void>> futures;
      auto thread_num = std::thread::hardware_concurrency();
      auto chunk_size = static_cast<unsigned int>(table.size()) / thread_num;

      for (unsigned int i = 0; i < thread_num; i++) {
        auto begin = table.begin() + static_cast<int>(i * chunk_size);
        auto end = (i == thread_num - 1) ? table.end()
                                         : begin + static_cast<int>(chunk_size);
        auto offset = static_cast<size_t>(begin - table.begin());
        futures.push_back(std::async(std::launch::async, [offset, begin, end,
                                                          &table,
                                                          &duplicate_flags,
                                                          this] {
          for (auto it = begin; it != end; it++) {
            if (this->evalConditionNoDeleteCheck(*it) &&
                (table[it->key() + "_copy"] == nullptr ||
                 table.isDeleted(it->key() + "_copy"))) { // avoid overwriting
              duplicate_flags[offset + static_cast<size_t>(it - begin)] = true;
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

      counter = table.DuplicateRows(duplicate_flags);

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

std::string DuplicateQuery::toString() {
  return "QUERY = DUPLICATE " + this->targetTable + "\"";
}
