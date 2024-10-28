//
// Created by Jinlock on 24-10-28
//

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

  std::string toString() override;
};


#endif // ADD_QUERY_H