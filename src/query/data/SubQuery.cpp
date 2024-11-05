#include "SubQuery.h"
#include "../../db/Database.h"
#include "../../db/Table.h"
#include <iostream>
#include <thread>

constexpr const char *SubQuery::qname;

QueryResult::Ptr SubQuery::execute() {
    using namespace std;
    if (this->operands.size() < 2) {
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
        auto result = initCondition(table);
        if (result.second) {
            unsigned int threadNum = thread::hardware_concurrency();
            if (threadNum > static_cast<unsigned int>(table.size())) threadNum = static_cast<unsigned int>(table.size());
            auto threadSize = table.size() / threadNum;
            threadSize += (table.size() % threadNum != 0);
            
            vector<thread> threads;
            vector<size_t> counts;
            counts.reserve(static_cast<unsigned long>(threadNum));

            for (unsigned int i = 0; i < threadNum; i++) {
                Table::Iterator it_begin = table.begin() + (static_cast<int>(threadSize) * static_cast<int>(i));
                Table::Iterator it_end; 
                if ((it_begin + static_cast<int>(threadSize)) > table.end()) {
                    it_end = table.end();
                } else {
                    it_end = it_begin + static_cast<int>(threadSize);
                }
                counts.emplace_back(0);
                threads.emplace_back(&SubQuery::execute_thread, this, it_begin, it_end, ref(counts[i]));
            }

            size_t count = 0;
            for (unsigned int i = 0; i < threadNum; ++i) {
                threads[i].join();
                count += counts[i];
            }
            cout << "Affected " << count << " rows." << endl;
            // int count = 0;
            // auto dest = this->fieldId.back();
            // for (auto it = table.begin(); it != table.end(); ++it) {
            //     if (this->evalCondition(*it)) {
            //         auto itId = this->fieldId.begin();
            //         auto temp = (*it)[*itId];
            //         for (++itId; itId != this->fieldId.end() - 1; ++itId) {
            //             temp -= (*it)[*itId];
            //         }
            //         (*it)[dest] = temp;
            //         count++;
            //     }
            // }
            // cout << "Affected " << count << " rows." << endl;
        }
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

void SubQuery::execute_thread(Table::Iterator begin, Table::Iterator end, size_t &count) {
    auto dest = this->fieldId.back();
    for (auto &it = begin; it != end; ++it) {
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

std::string SubQuery::toString() {
    return "QUERY = SUB" + this->targetTable + "\"";
}
