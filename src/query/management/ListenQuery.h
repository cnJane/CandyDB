#ifndef PROJECT_LISTENQUERY_H
#define PROJECT_LISTENQUERY_H

#include <string>

#include "../Query.h"

class ListenQuery : public Query {
  static constexpr const char *qname = "QUIT";
  std::string file_to_listen;
public:
  ListenQuery() = default;

  QueryResult::Ptr execute() override;

  std::string toString() override;

  QueryType getQueryType() const override { return QueryType::LISTEN; }
};

#endif // PROJECT_QUITQUERY_H