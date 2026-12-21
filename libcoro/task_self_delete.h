#pragma once

#include <coroutine>
#include <functional>
#include <utility>

#include "task.h"

class task_self_delete;

class self_delete_promise {
 public:
  self_delete_promise() = default;
  ~self_delete_promise() = default;
  self_delete_promise(const self_delete_promise&) = delete;
  self_delete_promise& operator=(const self_delete_promise&) = delete;
  self_delete_promise(self_delete_promise&& other)
      : user_final_suspend_{std::exchange(other.user_final_suspend_, nullptr)} {}
  self_delete_promise& operator=(self_delete_promise&& other) {
    if (this != &other) {
      user_final_suspend_ = std::exchange(other.user_final_suspend_, nullptr);
    }
    return *this;
  }

  task_self_delete get_return_object();
  auto initial_suspend() noexcept { return std::suspend_always{}; }
  auto final_suspend() noexcept {
    if (user_final_suspend_) {
      user_final_suspend_();
    }
    return std::suspend_never{};
  }

  void unhandled_exception() noexcept {}

  void return_void() noexcept {}

 private:
  std::function<void()> user_final_suspend_{nullptr};
};

class task_self_delete {
 public:
  using promise_type = self_delete_promise;
  task_self_delete(promise_type& promise) : promise_{&promise} {}
  ~task_self_delete() = default;
  task_self_delete(const task_self_delete&) = delete;
  task_self_delete& operator=(const task_self_delete&) = delete;
  task_self_delete(task_self_delete&& other) : promise_{other.promise_} {}
  task_self_delete& operator=(task_self_delete&& other) {
    if (this != &other) {
      this->promise_ = other.promise_;
    }
    return *this;
  }

 private:
  promise_type* promise_{nullptr};
};

task_self_delete self_delete_promise::get_return_object() { return task_self_delete{*this}; }

task_self_delete make_task_self_delete(task<void> user_task) {
  co_await user_task;
  co_return;
}