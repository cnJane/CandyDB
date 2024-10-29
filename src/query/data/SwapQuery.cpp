#include "SwapQuery.h"
#include "../../db/Database.h"
#include "../../db/Table.h"
#include <iostream>

constexpr const char *SwapQuery::qname;

QueryResult::Ptr SwapQuery::execute() {
    using namespace std;
    if (this->operands.size() != 2)
        return make_unique<ErrorMsgResult>(qname, this->targetTable.c_str(),
                                        "Invalid number of operands (? operands)."_f %
                                            operands.size());
    Database &db = Database::getInstance();
    try {
        Table &table = db[this->targetTable];
        this->field1 = table.getFieldIndex(this->operands[0]);
        this->field2 = table.getFieldIndex(this->operands[1]);
        auto result = initCondition(table);
        if (result.second) {
            int count = 0;
            for (auto it = table.begin(); it != table.end(); ++it) {
                if (this->evalCondition(*it)) {
                    std::swap((*it)[this->field1], (*it)[this->field2]);
                    count++;
                }
            }
            cout << "Affected " << count << " rows." << endl;
        }
        return std::make_unique<SuccessMsgResult>(qname, targetTable);
    } catch (const TableNameNotFound &e) {
        return make_unique<ErrorMsgResult>(qname, this->targetTable,
                                        "No such table."s);
    } catch (const IllFormedQueryCondition &e) {
        return make_unique<ErrorMsgResult>(qname, this->targetTable, e.what());
    } catch (const invalid_argument &e) {
        // Cannot convert operand to string
        return make_unique<ErrorMsgResult>(qname, this->targetTable,
                                        "Unknown error '?'"_f % e.what());
    } catch (const exception &e) {
        return make_unique<ErrorMsgResult>(qname, this->targetTable,
                                        "Unkonwn error '?'."_f % e.what());
    }
}
std::string SwapQuery::toString() {
  return "QUERY = SWAP \"" + this->targetTable + "\"";
}