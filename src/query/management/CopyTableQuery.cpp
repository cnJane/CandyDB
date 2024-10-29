//
// Created by Jiayin on 24-10-29.
//

#include "CopyTableQuery.h"

#include <fstream>

#include "../../db/Database.h"

constexpr const char *CopyTableQuery::qname;

QueryResult::Ptr CopyTableQuery::execute() {
  using namespace std;
  Database &db = Database::getInstance();
  try {
    db.copyTable(targetTable, this->fileName);
    return make_unique<SuccessMsgResult>(qname, targetTable);
  } catch (const TableNameNotFound &e) {
    return make_unique<ErrorMsgResult>(qname, targetTable, "No such table."s);
  } catch (const exception &e) {
    return make_unique<ErrorMsgResult>(qname, e.what());
  }
}

// QueryResult::Ptr CopyTableQuery::execute() {
//   using namespace std;
//   Database &db = Database::getInstance();
//   try {
//     ifstream infile(this->fileName);
//     if (!infile.is_open()) {
//       return make_unique<ErrorMsgResult>(qname, "Cannot open file '?'"_f %
//                                                     this->fileName);
//     }
//     db.loadTableFromStream(infile, this->fileName);
//     infile.close();
//     return make_unique<SuccessMsgResult>(qname, targetTable);
//   } catch (const exception &e) {
//     return make_unique<ErrorMsgResult>(qname, e.what());
//   }
// }

std::string CopyTableQuery::toString() {
  return "QUERY = Copy TABLE, FILE = \"" + this->fileName + "\"";
}