//
// Created by Jinlock on 24-10-29
//

#ifndef SUB_QUERY_H
#define SUB_QUERY_H

#include "../../db/Table.h"
#include "../Query.h"

class SubQuery : public ComplexQuery {
  static constexpr const char *qname = "SUB";
  std::vector<Table::FieldIndex> fieldId;

public:
  using ComplexQuery::ComplexQuery;

  QueryResult::Ptr execute() override;

  std::string toString() override;
};


#endif // SUB_QUERY_H