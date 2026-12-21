#include <boost/capy.hpp>
#include <iostream>

namespace capy = boost::capy;

capy::task<void> say_hello() {
  std::cout << "hello from capy\n";
  co_return;
}

int main(int argc, char const* argv[]) {
  capy::thread_pool pool;
  capy::run_async(pool.get_executor())(say_hello());
  pool.join();
  return 0;
}
