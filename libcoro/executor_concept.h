#pragma once
#include <concepts>
#include <coroutine>
#include <utility>

#include "awaitable_concept.hpp"

namespace concepts {

template <typename executor_type>
concept executor = requires(executor_type e, std::coroutine_handle<> c) {
  { e.schedule() } -> concepts::awaiter;
  { e.spawn_detached(std::declval<task<void>>()) } -> std::same_as<bool>;
  { e.spawn_joinable(std::declval<task<void>>()) } -> std::same_as<task<void>>;
  { e.yield() } -> concepts::awaiter;
  { e.resume(c) } -> std::same_as<bool>;
  { e.empty() } -> std::same_as<bool>;
  { e.shutdown() } -> std::same_as<bool>;
};

}  // namespace concepts