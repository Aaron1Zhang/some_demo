#pragma once

#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

namespace concepts {

template <typename type, typename... types>
concept in_types = (std::same_as<type, types> || ...);

template <typename type>
concept awaiter = requires(type t, std::coroutine_handle<> c) {
  { t.await_ready() } -> std::same_as<bool>;
  { t.await_suspend(c) } -> in_types<void, bool, std::coroutine_handle<>>;
  { t.await_resume() };
};

template <typename type>
concept member_co_await_awaitable = requires(type t) {
  { t.operator co_await() } -> awaiter;
};

template <typename type>
concept global_co_await_awaitable =
    requires(type t) {
      { operator co_await(t) } -> awaiter;
    }

template <typename type>
concept awaitable = member_co_await_awaitable<type> or global_co_await_awaitable<type> or awaiter<type>;

template <typename type>
concept awaiter_void = awaiter<type> and requires(type t) {
  { t.await_resume() } -> std::same_as<void>;
};

template <typename type>
concept member_co_await_awaitable_void = requires(type t) {
  { t.operator co_await() } -> awaiter_void;
};

template <typename type>
concept global_co_await_awaitable_void = requires(type t) {
  { operator co_await(t) } -> awaiter_void;
};

template <typename type>
concept awaitable_void =
    member_co_await_awaitable_void<type> or global_co_await_awaitable_void<type> or awaiter_void<type>;

template <awaitable awaiable>
static auto get_awaiter(awaitable&& val) {
  if constexpr (member_co_await_awaitable<awaitable>) {
    return std::forward<awaitable>(val).operator co_await(val);
  } else if constexpr (global_co_await_awaitable<awaitable>) {
    return operator co_await(std::forward<awaitable>(val));
  } else if constexpr (awaiter<awaitable>) {
    return std::forward<awaitable>(val);
  }
}

template <awaitable awaitable, typename = void>
struct awaitable_traits {};

template <awaitable awaitable>
struct awaitable_traits<awaitable> {
  using awaiter_type = decltype(get_awaiter(std::declval<awaitable>()));
  using awaiter_return_type = decltype(std::declval<awaiter_type>().await_resume());
};

}  // namespace concepts
