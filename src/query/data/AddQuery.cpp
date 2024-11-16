#include "AddQuery.h"

#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "../../db/Database.h"
#include "../../db/Table.h"

constexpr const char *AddQuery::qname;

QueryResult::Ptr AddQuery::execute() {
  using std::literals::string_literals::operator""s;
  if (this->operands.empty())
    return std::make_unique<ErrorMsgResult>(qname, this->targetTable.c_str(),
                                            "No operand (? operands)."_f %
                                                operands.size());
  Database &db = Database::getInstance();
  try {
    auto &table = db[this->targetTable];
    for (const auto &operand : this->operands) {
      if (operand == "KEY") {
        return std::make_unique<ErrorMsgResult>(
            qname, this->targetTable.c_str(), "Cannot add KEY.");
      } else {
        this->fieldId.emplace_back(table.getFieldIndex(operand));
      }
    }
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
      counts.reserve(static_cast<size_t>(threadNum));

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
        threads.emplace_back(&AddQuery::execute_thread, this, it_begin, it_end,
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

void AddQuery::execute_thread(Table::Iterator begin, Table::Iterator end,
                              int &count) {
  auto dest = this->fieldId.back();
  for (auto &it = begin; it != end; ++it) {
    if (this->evalCondition(*it)) {
      auto itId = this->fieldId.begin();
      auto temp = (*it)[*itId];
      for (++itId; itId != this->fieldId.end() - 1; ++itId) {
        temp += (*it)[*itId];
      }
      (*it)[dest] = temp;
      count++;
    }
  }
}

std::string AddQuery::toString() {
  return "QUERY = ADD" + this->targetTable + "\"";
}
