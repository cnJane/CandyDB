#ifndef SUB_QUERY_H
#define SUB_QUERY_H

#include <string>
#include <vector>

#include "../../db/Table.h"
#include "../Query.h"

class SubQuery : public ComplexQuery {
  static constexpr const char *qname = "SUB";
  std::vector<Table::FieldIndex> fieldId;

public:
  using ComplexQuery::ComplexQuery;

  QueryResult::Ptr execute() override;

  void execute_thread(Table::Iterator begin, Table::Iterator end, int &count);

  std::string toString() override;

  QueryType getQueryType() const override { return QueryType::WRITE; }
};

#endif // SUB_QUERY_H