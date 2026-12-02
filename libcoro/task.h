#pragma once

#include <coroutine>
#include <exception>
#include <iostream>
#include <memory>
#include <variant>
#include <stdexcept>
#include <vector>
#include <type_traits>
#include <utility>

template <typename return_type = void>
class task;

namespace internal {

class promise_base {
public:
    struct final_awaiter {
        bool await_ready() noexcept { return false; }
        template <typename Promise>
        auto await_suspend(std::coroutine_handle<Promise> self) noexcept {
            if (auto cont = self.promise().continuation_) {
                return cont;
            } else {
                return std::noop_coroutine();
            }
        }

        void await_resume() noexcept {}
    };
    
    friend class final_awaiter;

    std::suspend_always initial_suspend() noexcept { return {}; }
    auto final_suspend() noexcept { return final_awaiter{}; }
    void set_continuation(std::coroutine_handle<> cont) { continuation_ = cont; }


private:
    std::coroutine_handle<> continuation_;
};

template <typename return_type>
class promise : public promise_base {
public:
    
    static constexpr bool is_ref = std::is_reference_v<return_type>;
    using store_type = std::conditional_t<is_ref, std::remove_reference_t<return_type>*, std::remove_const_t<return_type>>;
    using coroutine_handle = std::coroutine_handle<promise<return_type>>;

    promise() noexcept = default;
    promise(const promise&) = delete;
    promise(promise&&) = delete;
    promise& operator=(const promise&) = delete;
    promise& operator=(promise&&) = delete;
    ~promise() = default;

    template <typename value_type>
    requires ((is_ref and std::is_constructible_v<return_type, value_type&&>) or (not is_ref and std::is_constructible_v<store_type, value_type&&>))
    void return_value(value_type&& val) {
        if constexpr (is_ref) {
            return_type ref = static_cast<value_type&&>(val);
            ret_.template emplace<store_type>(std::addressof(ref));
        } else {
            ret_.template emplace<store_type>(std::forward<value_type>(val));
        }
        
    }

    
    void return_value(store_type&& val) requires(not is_ref) {
        if constexpr (std::is_move_constructible_v<store_type>) {
            ret_.template emplace<store_type>(std::move(val));
        } else {
            ret_.template emplace<store_type>(val);
        }
    }

    task<return_type> get_return_object();

    void unhandled_exception() {
        ret_.template emplace<std::exception_ptr>(std::current_exception());
    }

    decltype(auto) result() & {
        if (auto exp = std::get_if<std::exception_ptr>(&ret_)) {
            std::rethrow_exception(*exp);
        } else if (std::holds_alternative<std::monostate>(ret_)) {
            throw std::runtime_error("No value");
        } else {
            if constexpr (is_ref) {
                return static_cast<return_type>(*std::get<store_type>(ret_));
            } else {
                return static_cast<const return_type&>(std::get<store_type>(ret_));
            }
        }
    }

    decltype(auto) result() const& {
        if (auto exp = std::get_if<std::exception_ptr>(&ret_)) {
            std::rethrow_exception(*exp);
        } else if (std::holds_alternative<std::monostate>(ret_)) {
            throw std::runtime_error("No value");
        } else {
            if constexpr (is_ref) {
                return static_cast<std::add_const_t<return_type>>(*std::get<store_type>(ret_));
            } else {
                return static_cast<const return_type&>(std::get<store_type>(ret_));
            }
        }
    }

    decltype(auto) result() && {
        if (auto exp = std::get_if<std::exception_ptr>(&ret_)) {
            std::rethrow_exception(*exp);
        } else if (std::holds_alternative<std::monostate>(ret_)) {
            throw std::runtime_error("No value");
        } else {
            if constexpr (is_ref) {
                return static_cast<return_type>(*std::get<store_type>(ret_));
            } else if (std::is_move_constructible_v<return_type>){
                return std::move(std::get<store_type>(ret_));
            } else {
                return static_cast<const return_type&&>(*std::get<store_type>(ret_));
            }
        }
    }

private:
    std::variant<std::monostate, std::exception_ptr, store_type> ret_; 

};

template <>
class promise<void> : public promise_base {
public:
    promise() noexcept = default;
    promise(const promise&) = delete;
    promise(promise&&) = delete;
    promise& operator=(const promise&) = delete;
    promise& operator=(promise&&) = delete;
    ~promise() = default;
    using coroutine_handle = std::coroutine_handle<promise<void>>;

    task<> get_return_object();
    void unhandled_exception() { ret_ = std::current_exception(); }
    void return_void() noexcept {}
    void result() {
        if (ret_) {
            std::rethrow_exception(ret_);
        }
    }
private:
    std::exception_ptr ret_{nullptr};
};

}

template <typename return_type>
class [[nodiscard]] task {
public:
    using promise_type = internal::promise<return_type>;
    using coro_handle = std::coroutine_handle<promise_type>;

    explicit task(coro_handle handle) : handle_{handle} {}
    ~task() { destroy(); }
    task(task&& other) : handle_{std::exchange(other.handle_, nullptr)} {}
    task(const task& ) = delete;
    task& operator=(const task&) = delete;

    task& operator=(task&& other) {
        if (this != &other) {
            if (handle_) {
                destroy();
            }
            
            handle_ = std::exchange(other.handle_, nullptr);
        }
        return *this;
    }

    bool is_ready() const noexcept { return handle_ == nullptr || handle_.done(); }

    bool resume() {
        if (handle_) {
            handle_.resume();
            return !handle_.done();
        }
        return false;
    }

    struct awaiter_base {
        coro_handle self;
        bool await_ready() {
            return self == nullptr || self.done();
        }
        auto await_suspend(std::coroutine_handle<> cont) {
            self.promise().set_continuation(cont);
            return self;
        }
    };

    auto operator co_await() const& {
        struct awaiter : awaiter_base {
            decltype(auto) await_resume() {
                return awaiter_base::self.promise().result();
            }  
        };
        return awaiter{handle_};
    }

    auto operator co_await() const&& {
        struct awaiter : awaiter_base {
            decltype(auto) await_resume() {
                return std::move(awaiter_base::self.promise()).result();
            }
        };

        return awaiter{handle_};
    }

    auto handle() {return handle_; }
     
    
private:
    void destroy() {
        if (handle_) {
            handle_.destroy();
            handle_ = nullptr;
        }
    }
    coro_handle handle_;
};

namespace internal {

template <typename return_value>
inline task<return_value> promise<return_value>::get_return_object() {
    return task{coroutine_handle::from_promise(*this)};
}
    

inline task<> promise<void>::get_return_object() {
    return task{coroutine_handle::from_promise(*this)};
}

}
