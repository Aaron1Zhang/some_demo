#pragma once
#include <atomic>
#include <exception>
#include <memory>
#include <thread>

#include "executor_concept.h"

template <concepts::executor executor_type>
class task_group {
 public:
  explicit task_group(executor_type* executor) : executor_{executor} {
    if (executor == nullptr) {
      throw std::runtime_error("executor can not be nullptr");
    }
  }

  explicit task_group(executor_type* executor, task<void>&& t) : task_group(executor) {
    start(std::forward<task<void>>(t));
  }

  explicit task_group(std::unique_ptr<executor_type>& executor) : task_group(executor.get()) {}

  explicit task_group(std::unique_ptr<executor_type>& executor, task<void>&& t)
      : task_group(executor.get(), std::forward<task<void>>(t)) {}

  ~task_group() {
    while (!empty()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
  }

  task_group(const task_group&) = delete;
  task_group& operator=(const task_group&) = delete;
  task_group(task_group&&) = delete;
  task_group& operator=(task_group&&) = delete;

  bool empty() const { return size_.load() == 0; }

 private:
  std::atomic<int> size_{0};
  executor_type* executor_{nullptr};
};