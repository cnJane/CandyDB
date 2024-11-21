#ifndef PROJECT_QUERYMANAGER_H
#define PROJECT_QUERYMANAGER_H

#include "Query.h"
#include <future>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>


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
  std::istream *in;                                     // for LISTEN
  std::unordered_map<std::string, size_t> writeToTable; // LOAD is also write
  std::unordered_map<std::string, size_t> readOnTable;
  size_t numThreads;
//   size_t curThreads = 0;
  size_t counter = 0;
  size_t backQueryID = 0;
  std::queue<std::future<QueryResult::Ptr>> resultQueue;
  void executeRead(Query::Ptr &&query);
  void executeWrite(Query::Ptr &&query);
  void executeLoad(Query::Ptr &&query);
  void executeQuit(Query::Ptr &&query);
  void executeListen(Query::Ptr &&query);
  void processResult(std::future<QueryResult::Ptr> *future);

public:
  explicit QueryManager(size_t numThreads, std::istream *in)
      : in(in), numThreads(numThreads) {}

  void execute(Query::Ptr &&query);
};

#endif // PROJECT_QUERYMANAGER_H
