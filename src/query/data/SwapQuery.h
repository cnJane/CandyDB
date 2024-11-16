#ifndef SWAP_QUERY_H
#define SWAP_QUERY_H

#include <string>

#include "../Query.h"

class SwapQuery : public ComplexQuery {
  static constexpr const char *qname = "SWAP";

  Table::FieldIndex field1 = Table::FieldIndex();
  Table::FieldIndex field2 = Table::FieldIndex();

public:
  using ComplexQuery::ComplexQuery;

  QueryResult::Ptr execute() override;

  void execute_thread(Table::Iterator begin, Table::Iterator end, int &count);

  std::string toString() override;

  QueryType getQueryType() const override { return QueryType::WRITE; }
};

#endif // SWAP_QUERY_H
