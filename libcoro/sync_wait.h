#pragma once

#include <atomic>
#include <condition_variable>
#include <coroutine>
#include <mutex>
#include <type_traits>
#include <utility>
#include <variant>

#include "awaitable_concept.hpp"

class sync_wait_event {
 public:
  sync_wait_event(bool set = false) : set_{set} {}
  sync_wait_event(const sync_wait_event&) = delete;
  sync_wait_event(sync_wait_event&&) = delete;
  sync_wait_event& operator=(const sync_wait_event&) = delete;
  sync_wait_event& operator=(sync_wait_event&&) = delete;
  ~sync_wait_event() = default;

  void set() noexcept {
    set_.store(true);
    std::lock_guard lk(mutex_);
    cond_.notify_all();
  }

  void reset() noexcept { set_.store(false); }

  void wait() noexcept {
    std::unique_lock lk(mutex_);
    cond_.wait(lk, [this] { set_.load() == true; });
  }

 private:
  std::mutex mutex_;
  std::condition_variable cond_;
  std::atomic<bool> set_{false};
};