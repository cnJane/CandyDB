#ifndef PROJECT_QUERYMANAGER_H
#define PROJECT_QUERYMANAGER_H

#include "Query.h"

#include <future>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>

#include "./QueryParser.h"

class ThreadPool {
public:
  ThreadPool(size_t threadLimit);
  template<class F, class... Args>
  auto enqueue(F&& f, Args&&... args) -> std::future<decltype(f(args...))>;
  ~ThreadPool();
private:
  void work(std::stop_token stop_token);

  std::queue<std::function<void()>> tasks;
  std::vector<std::jthread> threads;
  std::mutex queue_mutex;
  std::condition_variable_any condition;
  bool stop;
};
 


class QueryManager {
  QueryParser *parser;
  std::istream *in;      // for LISTEN
//   size_t curThreads = 0;
  ThreadPool* threadPool;
  size_t result_size_limit;
  size_t counter = 0;
  std::queue<std::future<QueryResult::Ptr>> resultQueue;
  void executeRead(Query::Ptr &&query);
  void executeWrite(Query::Ptr &&query);
  void executeLoad(Query::Ptr &&query);
  void executeQuit(Query::Ptr &&query);
  void executeListen(Query::Ptr &&query);
  void processResult(std::future<QueryResult::Ptr> *future);

public:
  explicit QueryManager(size_t result_size_limit, std::istream *in, QueryParser *parser, ThreadPool* threadPool)
      : result_size_limit(result_size_limit), in(in), parser(parser), threadPool(threadPool) {}

  void execute(const std::string& queryStr);
};

#endif // PROJECT_QUERYMANAGER_H
