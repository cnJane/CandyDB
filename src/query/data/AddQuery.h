#ifndef ADD_QUERY_H
#define ADD_QUERY_H

#include "../../db/Table.h"
#include "../Query.h"

class AddQuery : public ComplexQuery {
  static constexpr const char *qname = "ADD";
  
  std::vector<Table::FieldIndex> fieldId;

public:
  using ComplexQuery::ComplexQuery;

  QueryResult::Ptr execute() override;

  void execute_thread(Table::Iterator begin, Table::Iterator end, size_t &count);

  std::string toString() override;
};


#endif // ADD_QUERY_H