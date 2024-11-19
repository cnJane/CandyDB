#ifndef ADD_QUERY_H
#define ADD_QUERY_H

#include <string>
#include <vector>

#include "../../db/Table.h"
#include "../Query.h"

class AddQuery : public ComplexQuery {
  static constexpr const char *qname = "ADD";

  std::vector<Table::FieldIndex> fieldId;

public:
  using ComplexQuery::ComplexQuery;

  QueryResult::Ptr execute() override;

  void execute_thread(Table::Iterator begin, Table::Iterator end, int *count);

  std::string toString() override;

  QueryType getQueryType() const override { return QueryType::WRITE; }
};

#endif // ADD_QUERY_H