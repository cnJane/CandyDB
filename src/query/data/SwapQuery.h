#ifndef SWAP_QUERY_H
#define SWAP_QUERY_H

#include "../Query.h"

class SwapQuery : public ComplexQuery {
    static constexpr const char *qname = "SWAP";

    Table::FieldIndex field1 = Table::FieldIndex();
    Table::FieldIndex field2 = Table::FieldIndex();

    Table::SizeType threadSize;
    Table::Iterator tableIt;
    Table::Iterator tableEnd;

public:
    using ComplexQuery::ComplexQuery;

    QueryResult::Ptr execute() override;

    void execute_thread(unsigned int index, size_t &count);

    std::string toString() override;
};

#endif // SWAP_QUERY_H
