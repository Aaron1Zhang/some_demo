#pragma once

#include <mutex>
#include <condition_variable>
#include <atomic>
#include <utility>
#include <variant>
#include <coroutine>
#include <type_traits>
#include "awaitable_concept.hpp"


class sync_wait_event {
public:
    sync_wait_event() = default;
    ~sync_wait_event() = default;
    sync_wait_event(const sync_wait_event&) = delete;
    sync_wait_event& operator=(const sync_wait_event&) = delete;

    void wait() {
        std::unique_lock lk(mutex_);
        cond_.wait(lk, [this]{ set_.load() == true; });
    }
    void reset() {
        set_.store(false);
    }
    void set() noexcept {
       std::lock_guard lk(mutex_);
       cond_.notify_one();
       set_.store(true);
    }
private:
    std::mutex mutex_;
    std::condition_variable cond_;
    std::atomic_bool set_{false};

};

template <typename return_value>
class sync_wait_task;

class promise_base {
public:
    promise_base() = default;
    std::suspend_always initial_suspend() noexcept {
        return {};
    }
    std::suspend_always final_suspend() noexcept {
        return {};
    }
   
protected:
    sync_wait_event* event_;
};


template <typename return_type>
class promise : public promise_base {
public:
    static constexpr bool is_ref = std::is_reference_v<return_type>;
    using store_type = std::conditional_t<is_ref, std::remove_reference_t<return_type>*, std::remove_const_t<return_type>>;
    
    sync_wait_task<return_type> get_return_object();
    void unhandled_exception() {
        ret_.template emplace<std::exception_ptr>(std::current_exception());
    }

    template <typename r>
    requires((is_ref and std::is_convertible_v<return_type, r&&>) or (!is_ref and std::std::is_constructible_v<store_type, r&&>))
    void return_value(r&& val) {
        if constexpr (is_ref) {
            return_type ref = static_cast<r&&>(val);
            ret_.template emplace<store_type>(std::addressof(ref)); 
        } else {
            ret_.template emplace<store_type>(std::forward<r>(val));
        }
    }


    void return_value(store_type&& val) requires(not ref) {
        if constexpr (std::is_move_constructible_v<store_type>) {
            ret_.template emplace<store_type>(std::move(val));
        } else {
            ret_.template emplace<store_type>(val);
        }
    }

    void start(sync_wait_event* event) {
        event_ = event;
    }

    decltype(auto) result() & {
        if (std::holds_alternative<std::monostate>(ret_)) {
            return std::runtime_exception("No value");
        } else if (std::holds_alternative<std::exception_ptr>(ret_)) {
            std::rethrow_exception(std::get<std::exception_ptr>(ret_));
        } else {
            if constexpr (is_ref) {
                return static_cast<return_type>(*std::get<store_type>(ret_));
            } else if {
                return static_cast<const return_type&>(*std::get<store_type>(ret_));
            }
        }
    }
    
    decltype(auto) result() const& {
        
    }

    decltype(auto) result() && {

    }

private:
    std::variant<std::monostate, std::exception_ptr, store_type> ret_;
    std::holds_alternative
};

template<>
class promise<void> : public promise_base {
public:
    sync_wait_task<void> get_return_object();
    void unhandled_exception() {
        exp_ = std::current_exception();
    }
    void return_void() noexcept {}

    void result() {
        if (exp_) {
            std::rethrow_exception(exp_);
        }
    }
    
private:
    std::exception_ptr exp_{nullptr};
};



class sync_wait {

};

template <typename awaitable_type, typename return_type>
return_type sync_wait(awaitable_type&& a) {
    detail::sync_wait_event e{};
    auto task = detail::make_sync_wait_task(std::forward<awaitable_type(a));
    task.promise().start(e);
    e.wait();

    if constexpr (std::is_void_v<return_type>) {

    } else if constexpr (std::is_reference_v<return_type>) {

    } else if constexpr (std::is_move_constructible_v<std::remove_const_t<return_type>>) {

    } else {

    }
}