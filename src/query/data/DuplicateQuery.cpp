#include "DuplicateQuery.h"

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
      for (long &duplicate_index : duplicate_indices) {
        table.DuplicateRow(static_cast<size_t>(duplicate_index));
      }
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
