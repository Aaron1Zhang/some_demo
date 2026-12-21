#pragma once

#include <atomic>
#include <condition_variable>
#include <coroutine>
#include <exception>
#include <mutex>
#include <stdexcept>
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
    cond_.wait(lk, [this] { return set_.load() == true; });
  }

 private:
  std::mutex mutex_;
  std::condition_variable cond_;
  std::atomic<bool> set_{false};
};

class sync_wait_promise_base {
 public:
  sync_wait_promise_base() = default;
  auto initial_suspend() noexcept { return std::suspend_always{}; }

 protected:
  sync_wait_event* event_{nullptr};
  virtual ~sync_wait_promise_base() = default;
};

template <typename return_type>
class sync_wait_promise : public sync_wait_promise_base {
 public:
  sync_wait_promise() = default;
  ~sync_wait_promise() = default;
  sync_wait_promise(const sync_wait_promise&) = delete;
  sync_wait_promise& operator=(const sync_wait_promise&) = delete;
  sync_wait_promise(sync_wait_promise&&) = delete;
  sync_wait_promise& operator=(sync_wait_promise&&) = delete;

  static constexpr bool is_ref = std::is_reference_v<return_type>;
  using store_type =
      std::conditional_t<is_ref, std::remove_reference_t<return_type>*, std::remove_const_t<return_type>>;
  using coro_handle = std::coroutine_handle<sync_wait_promise<return_type>>;

  template <typename val>
    requires(is_ref and std::is_constructible_v<return_type, val &&> or
             !is_ref and std::is_constructible_v<store_type, val &&>)
  decltype(auto) return_value(val&& value) {
    if constexpr (is_ref) {
      return_type ref = static_cast<val&&>(value);  // std::forward
      ret_.template emplace<store_type>(std::addressof(ref));
    } else {
      ret_.template emplace<store_type>(std::forward<val>(value));
    }
  }

  decltype(auto) return_value(store_type&& value)
    requires(not is_ref)
  {
    if constexpr (std::is_move_constructible_v<store_type>) {
      ret_.template emplace<store_type>(std::move(value));
    } else {
      ret_.template emplace<store_type>(value);
    }
  }
  void unhandled_exception() { ret_.template emplace<std::exception_ptr>(std::current_exception()); }

  decltype(auto) result() & {
    if (std::holds_alternative<std::monostate>(ret_)) {
      throw std::runtime_error("No value");
    } else if (std::holds_alternative<std::exception_ptr>(ret_)) {
      std::rethrow_exception(std::get<std::exception_ptr>(ret_));
    } else {
      if constexpr (is_ref) {
        return static_cast<return_type>(*std::get<store_type>(ret_));
      } else {
        return static_cast<return_type&>(std::get<store_type>(ret_));
      }
    }
  }

  decltype(auto) result() const& {
    if (std::holds_alternative<std::monostate>(ret_)) {
      throw std::runtime_error("No value");
    } else if (std::holds_alternative<std::exception_ptr>(ret_)) {
      std::rethrow_exception(std::get<std::exception_ptr>(ret_));
    } else {
      if constexpr (is_ref) {
        return static_cast<std::add_const_t<return_type>>(*std::get<store_type>(ret_));
      } else {
        return static_cast<const return_type&>(std::get<store_type>(ret_));
      }
    }
  }

  decltype(auto) result() && {
    if (std::holds_alternative<std::monostate>(ret_)) {
      throw std::runtime_error("No value");
    } else if (std::holds_alternative<std::exception_ptr>(ret_)) {
      std::rethrow_exception(std::get<std::exception_ptr>(ret_));
    } else {
      // 这里返回的是引用，并不考虑reuslt的右值引用特性，原因是返回对象的生命周期不一定是task来控制，比如它可能是static类型的变量
      if constexpr (is_ref) {
        return static_cast<return_type>(*std::get<store_type>(ret_));
      } else if (std::is_move_constructible_v<return_type>) {
        return std::move(std::get<store_type>(ret_));
      } else {
        return static_cast<const return_type&&>(std::get<store_type>(ret_));
      }
    }
  }

  auto get_return_object() { return coro_handle::from_promise(*this); }

  void start(sync_wait_event& event) {
    event_ = &event;
    coro_handle::from_promise(*this).resume();
  }

  auto final_suspend() {
    struct final_awaiter {
      bool await_ready() noexcept { return false; }
      auto await_suspend(coro_handle self) noexcept { self.promise().event_->set(); }
      void await_resume() noexcept {}
    };
    return final_awaiter{};
  }

 private:
  std::variant<std::monostate, std::exception_ptr, store_type> ret_;
};

template <>
class sync_wait_promise<void> : public sync_wait_promise_base {
 public:
  sync_wait_promise() = default;
  ~sync_wait_promise() = default;

  using coro_handle = std::coroutine_handle<sync_wait_promise<void>>;

  void unhandled_exception() noexcept { ret_ = std::current_exception(); }

  void return_void() noexcept {}

  void result() {
    if (ret_) {
      std::rethrow_exception(ret_);
    }
  }
  auto get_return_object() { return coro_handle::from_promise(*this); }

  void start(sync_wait_event& event) {
    event_ = &event;
    coro_handle::from_promise(*this).resume();
  }

  auto final_suspend() {
    struct final_awaiter {
      bool await_ready() { return false; }
      auto await_suspend(coro_handle self) { self.promise().event_->set(); }
      void await_resume() {}
    };
    return final_awaiter{};
  }

 private:
  std::exception_ptr ret_{nullptr};
};

template <typename return_type>
class sync_wait_task {
 public:
  using promise_type = sync_wait_promise<return_type>;
  using coro_handle = std::coroutine_handle<promise_type>;

  sync_wait_task(coro_handle handle) : coro_handle_{handle} {}
  ~sync_wait_task() {
    if (coro_handle_) {
      coro_handle_.destroy();
      coro_handle_ = nullptr;
    }
  }

  sync_wait_task(const sync_wait_task&) = delete;
  sync_wait_task& operator=(const sync_wait_task&) = delete;
  sync_wait_task(sync_wait_task&& other) : coro_handle_{std::exchange(other.coro_handle_, nullptr)} {}
  sync_wait_task& operator=(sync_wait_task&& other) {
    if (this != &other) {
      coro_handle_ = std::exchange(other.coro_handle_, nullptr);
    }
    return *this;
  }

  promise_type& promise() & { return coro_handle_.promise(); }
  const promise_type& promise() const& { return coro_handle_.promise(); }
  promise_type&& promise() && { return std::move(coro_handle_.promise()); }

 private:
  coro_handle coro_handle_;
};

template <concepts::awaitable awaitable_type,
          typename return_type = concepts::awaitable_traits<awaitable_type>::awaiter_return_type>
static sync_wait_task<return_type> make_sync_wait_task(awaitable_type&& a) __attribute__((used));

template <concepts::awaitable awaitable_type, typename return_type>
static sync_wait_task<return_type> make_sync_wait_task(awaitable_type&& a) {
  if constexpr (std::is_void_v<return_type>) {
    co_await std::forward<awaitable_type>(a);
    co_return;
  } else {
    co_return co_await std::forward<awaitable_type>(a);
  }
}

template <concepts::awaitable awaitable_type,
          typename return_type = typename concepts::awaitable_traits<awaitable_type>::awaiter_return_type>
auto sync_wait(awaitable_type&& a) -> return_type {
  sync_wait_event e{};
  auto task = make_sync_wait_task(std::forward<awaitable_type>(a));
  task.promise().start(e);
  e.wait();

  if constexpr (std::is_void_v<return_type>) {
    task.promise().result();
    return;
  } else if constexpr (std::is_reference_v<return_type>) {
    return task.promise().result();
  } else if constexpr (std::is_move_constructible_v<std::remove_const_t<return_type>>) {
    return std::move(task).promise().result();
  } else {
    return task.promise().result();
  }
}