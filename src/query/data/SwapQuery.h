#ifndef SWAP_QUERY_H
#define SWAP_QUERY_H

#include "../Query.h"

class SwapQuery : public ComplexQuery {
    static constexpr const char *qname = "SWAP";

    Table::FieldIndex fieldId1 = Table::FieldIndex(),
                      fieldId2 = Table::FieldIndex();

public:
    using ComplexQuery::ComplexQuery;

    QueryResult::Ptr execute() override;

    std::string toString() override;
};

#endif // SWAP_QUERY_H
