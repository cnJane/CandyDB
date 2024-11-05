#include "SwapQuery.h"
#include "../../db/Database.h"
#include "../../db/Table.h"
#include <iostream>
#include <thread>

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
            const unsigned int threadNum = thread::hardware_concurrency();
            this->threadSize = table.size() / threadNum;
            this->threadSize += (table.size() % threadNum != 0);

            vector<thread> threads;
            vector<size_t> counts;
            counts.reserve(static_cast<unsigned long>(threadNum));

            this->tableIt = table.begin();
            this->tableEnd = table.end();

            for (unsigned int i = 0; i < threadNum; i++) {
                counts.emplace_back(0);
                threads.emplace_back(&SwapQuery::execute_thread, this, i, ref(counts[i]));
            }

            size_t count = 0;
            for (unsigned int i = 0; i < threadNum; ++i) {
                threads[i].join();
                count += counts[i];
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

void SwapQuery::execute_thread(unsigned int index, size_t &count) {
    Table::Iterator begin, end;
    begin = this->tableIt + (static_cast<int>(this->threadSize) * static_cast<int>(index));
    if ((begin + static_cast<int>(this->threadSize)) > this->tableEnd) {
        end = this->tableEnd;
    } else {
        end = begin + static_cast<int>(this->threadSize);
    }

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