#include "SwapQuery.h"

#include <string>
#include <thread>
#include <vector>

#include "../../db/Database.h"
#include "../../db/Table.h"

constexpr const char *SwapQuery::qname;

QueryResult::Ptr SwapQuery::execute() {
  using std::literals::string_literals::operator""s;
  if (this->operands.size() != 2)
    return std::make_unique<ErrorMsgResult>(
        qname, this->targetTable.c_str(),
        "Invalid number of operands (? operands)."_f % operands.size());
  Database &db = Database::getInstance();
  try {
    Table &table = db[this->targetTable];
    this->field1 = table.getFieldIndex(this->operands[0]);
    this->field2 = table.getFieldIndex(this->operands[1]);
    auto result = initCondition(table);
    int count = 0;
    if (result.second) {
      unsigned int threadNum = std::thread::hardware_concurrency();
      if (threadNum > static_cast<unsigned int>(table.size()))
        threadNum = static_cast<unsigned int>(table.size());
      auto threadSize = table.size() / threadNum;
      threadSize += (table.size() % threadNum != 0);

      std::vector<std::thread> threads;
      std::vector<int> counts;
      counts.reserve(static_cast<unsigned long>(threadNum));

      for (unsigned int i = 0; i < threadNum; i++) {
        Table::Iterator it_begin =
            table.begin() +
            (static_cast<int>(threadSize) * static_cast<int>(i));
        Table::Iterator it_end;
        if ((it_begin + static_cast<int>(threadSize)) > table.end()) {
          it_end = table.end();
        } else {
          it_end = it_begin + static_cast<int>(threadSize);
        }
        counts.emplace_back(0);
        threads.emplace_back(&SwapQuery::execute_thread, this, it_begin, it_end,
                             std::ref(counts[i]));
      }

      for (unsigned int i = 0; i < threadNum; ++i) {
        threads[i].join();
        count += counts[i];
      }
    }
    return std::make_unique<RecordCountResult>(count);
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

void SwapQuery::execute_thread(Table::Iterator begin, Table::Iterator end,
                               int &count) {
  for (auto &it = begin; it != end; ++it) {
    if (this->evalCondition(*it)) {
      std::swap((*it)[this->field1], (*it)[this->field2]);
      count++;
    }
  }
}

std::string SwapQuery::toString() {
  return "QUERY = SWAP \"" + this->targetTable + "\"";
}