#include "DeleteQuery.h"

#include <future>
#include <memory>
#include <ranges>
#include <string>
#include <vector>

#include "../../db/Database.h"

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
    if (result.second) {
#ifdef SINGLE_THREAD
      for (auto it = table.begin(); it != table.end();) {
        if (this->evalCondition(*it)) {
          // Delete
          it = table.DeleteRow(it);
          counter++;
        } else {
          it++;
        }
      }
#else
      std::vector<std::future<std::vector<int>>> futures;
      auto thread_num = std::thread::hardware_concurrency();
      auto chunk_size = static_cast<unsigned int>(table.size()) / thread_num;
      for (unsigned int i = 0; i < thread_num; i++) {
        auto begin = table.begin() + static_cast<int>(i * chunk_size);
        auto end = (i == thread_num - 1) ? table.end()
                                         : begin + static_cast<int>(chunk_size);
        futures.push_back(
            std::async(std::launch::async, [&table, begin, end, this] {
              std::vector<int> delete_indices;
              for (auto it = begin; it != end; it++) {
                if (this->evalCondition(*it)) {
                  delete_indices.emplace_back(it - table.begin());
                }
              }
              return delete_indices;
            }));
      }
      for (auto &f : std::ranges::reverse_view(futures)) {
        auto delete_indices = f.get();
        for (int &delete_index : std::ranges::reverse_view(delete_indices)) {
          // Delete in reverse order to avoid index invalidation
          table.DeleteRow(table.begin() + delete_index);
          counter++;
        }
      }

#endif
    }
    // std::cout << "Returning\n";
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
