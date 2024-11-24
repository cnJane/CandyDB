#include "AddQuery.h"

#include <future>
#include <memory>
#include <string>
#include <vector>

#include "../../db/Database.h"
#include "../../db/Table.h"
#include "../QueryManager.h"

QueryResult::Ptr AddQuery::execute() {
  using std::literals::string_literals::operator""s;
  if (this->operands.empty())
    return std::make_unique<ErrorMsgResult>(qname, this->targetTable.c_str(),
                                            "No operand (? operands)."_f %
                                                operands.size());
  Database &db = Database::getInstance();
  try {
    Table &table = db[this->targetTable];
    auto &threadPool = ThreadPool::getInstance();
    auto result = initCondition(table);
    int counts = 0;
    if (result.second) {
      constexpr unsigned int threadNum = SUBTASK_LIMIT;
      // if (threadNum > static_cast<unsigned int>(table.size()))
      //   threadNum = static_cast<unsigned int>(table.size());
      auto threadSize = table.size() / threadNum;
      threadSize += (table.size() % threadNum != 0);

      std::vector<std::future<int>> futures;

      auto numFields = this->operands.size();
      std::vector<Table::FieldIndex> fieldId(numFields);
      for (size_t i = 0; i < numFields; i++) {
        fieldId[i] = table.getFieldIndex(this->operands[i]);
      }
      auto task = [&table, threadSize, &fieldId, this](size_t i) {
        Table::Iterator it_begin =
            table.begin() +
            (static_cast<int>(threadSize) * static_cast<int>(i));
        Table::Iterator it_end;
        if ((it_begin + static_cast<int>(threadSize)) > table.end()) {
          it_end = table.end();
        } else {
          it_end = it_begin + static_cast<int>(threadSize);
        }
        int count = 0;
        auto dest = fieldId.back();
        for (auto &it = it_begin; it != it_end; ++it) {
          if (this->evalCondition(*it)) {
            auto itId = fieldId.begin();
            auto temp = (*it)[*itId];
            for (++itId; itId != fieldId.end() - 1; ++itId) {
              temp += (*it)[*itId];
            }
            (*it)[dest] = temp;
            count++;
          }
        }
        return count;
      };
      for (unsigned int i = 0; i < threadNum - 1; i++) {
        if (threadSize * i > table.size())
          break;
        // safe: all tasks will be completed before return
        // &task will not cause dangling reference
        futures.push_back(
            threadPool.enqueue_subtask([&task, i] { return task(i); }));
      }
      counts = task(threadNum - 1);
      for (auto &f : futures) {
        counts += f.get();
      }
    }
    return std::make_unique<RecordCountResult>(counts);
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

std::string AddQuery::toString() {
  return "QUERY = ADD" + this->targetTable + "\"";
}
