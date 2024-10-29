//
// Created by Jinlock on 24-10-29
//

#include "SubQuery.h"
#include "../../db/Database.h"
#include "../../db/Table.h"
#include <iostream>

constexpr const char *SubQuery::qname;

QueryResult::Ptr SubQuery::execute() {
    using namespace std;
    if (this->operands.empty()) {
        return make_unique<ErrorMsgResult>(qname, this->targetTable.c_str(),
                                           "No operand (? operands)."_f %
                                           operands.size());
    } else if (this->operands.size()) {
        return make_unique<ErrorMsgResult>(qname, this->targetTable.c_str(),
                                           "Invalid number of operands (? operands)."_f %
                                           operands.size());
    }
    Database &db = Database::getInstance();
    try {
        auto &table = db[this->targetTable];
        for (const auto &operand : this->operands) {
            if (operand == "KEY") {
                return make_unique<ErrorMsgResult>(qname, this->targetTable.c_str(),
                                                "Cannot subtract KEY.");
            } else {
                this->fieldId.emplace_back(table.getFieldIndex(operand));
            }
        }
        int count = 0;
        auto result = initCondition(table);
        if (result.second) {
            auto dest = this->fieldId.back();
            for (auto it = table.begin(); it != table.end(); ++it) {
                if (this->evalCondition(*it)) {
                    auto itId = this->fieldId.begin();
                    auto temp = (*it)[*itId];
                    for (++itId; itId != this->fieldId.end() - 1; ++itId) {
                        temp -= (*it)[*itId];
                    }
                    (*it)[dest] = temp;
                    count++;
                }
            }
        }
        cout << "Affected " << count << " rows." << endl;
        return make_unique<SuccessMsgResult>(qname);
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

std::string SubQuery::toString() {
    return "QUERY = SUB" + this->targetTable + "\"";
}
