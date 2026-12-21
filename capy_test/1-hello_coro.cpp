#include <boost/capy/ex/run_async.hpp>
#include <boost/capy/ex/thread_pool.hpp>
#include <boost/capy/task.hpp>
#include <iostream>

namespace capy = boost::capy;

// A coroutine that returns a value
capy::task<int> answer() { co_return 42; }

// A coroutine that awaits another coroutine
capy::task<void> greet() {
  int n = co_await answer();
  std::cout << "The answer is " << n << "\n";
}

capy::task<std::string> hello(std::string str) { co_return "hello, " + str; }

// int main() {
//   capy::thread_pool pool;
//   capy::run_async(pool.get_executor(),
//                   [](std::string fi) { std::cout << "final str: " << fi << '\n'; })(hello("zhanggggggggg"));
//   capy::run_async(pool.get_executor(), [](std::string ft) { std::cout << "other str: " << ft << '\n';
//   })(hello("hao"));

//   pool.join();
//   return 0;
// }

int main() {
  capy::thread_pool pool(1);

  // Start the coroutine on the pool's executor
  capy::run_async(pool.get_executor())(greet());

  // join() waits for outstanding work to complete; the pool
  // destructor does not wait, and abandons any work still queued
  pool.join();
}