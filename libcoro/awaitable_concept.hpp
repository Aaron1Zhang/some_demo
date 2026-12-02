#pragma once

#include <concepts>
#include <coroutine>
#include <type_traits>
#include <utility>

template <typename type, typename... types>
concept in_types = (std::same_as<type, types> || ...);


template <typename type>
concept awaiter = requires(type t, std::coroutine_handle<> c) {
    {t.await_ready()} -> std::same_as<bool>;
    {t.await_suspend(c)} -> in_types<void, bool, std::coroutine_handle<>>;
    {t.await_resume()};
};

template <typename type>
concept member_co_await_awaitable = requires(type t) {
    {t.operator co_await()} -> awaiter;
};

template <typename type>
concept global_co_await_awaitable = requires(type t) {
    {operator co_await(t)} -> awaiter;
}



