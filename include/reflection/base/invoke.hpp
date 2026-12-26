#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <tuple>
#include <type_traits>
#include <utility>

#include "config/reflect_config.hpp"
#include "part/dense.hpp"
#include "part/force_inline.hpp"
#include "part/operating_message.hpp"
#include "part/type/type_id.hpp"

// invoke.hpp - 类型擦除的方法调用器
// 命名空间: reflect
// invoker 第四参数 fn 指向 method_meta 内的指针副本: 模板注册忽略它, 运行期注册从它取指针
// 返回值约定:
//   void           -> 不触碰 result
//   非 void 非引用 -> result != nullptr 时在 result 上 placement new 构造返回值
//   引用返回 T&    -> result != nullptr 时在 result 处 memcpy 写入一个 void* 地址值 (指向返回对象)
// 注意: 非静态成员方法 obj 为空时 invoker 不调用直接返回; 运行期函数指针为空时不调用

namespace reflect {

// 成员函数指针存储容量 (Itanium 16 字节, MSVC 最大 16 字节)
inline constexpr size_t fn_storage_size = 32;

// invoker 函数指针类型 (统一签名)
using invoker_func = void(*)(void* obj, const void* const* args, void* result, const void* fn);

namespace detail {

template<typename T>
using canonical_type_t = std::remove_cv_t<std::remove_reference_t<T>>;

// 方法签名 traits
template<typename MFnType>
struct mfn_traits;

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...)> {
    using type = R(C::*)(Args...);
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 0;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) noexcept> {
    using type = R(C::*)(Args...) noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 0;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) &> {
    using type = R(C::*)(Args...) &;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 1;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) & noexcept> {
    using type = R(C::*)(Args...) & noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 1;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) &&> {
    using type = R(C::*)(Args...) &&;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 2;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) && noexcept> {
    using type = R(C::*)(Args...) && noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 2;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const> {
    using type = R(C::*)(Args...) const;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 0;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const noexcept> {
    using type = R(C::*)(Args...) const noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 0;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const &> {
    using type = R(C::*)(Args...) const &;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 1;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const & noexcept> {
    using type = R(C::*)(Args...) const & noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 1;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const &&> {
    using type = R(C::*)(Args...) const &&;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 2;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const && noexcept> {
    using type = R(C::*)(Args...) const && noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 2;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) volatile> {
    using type = R(C::*)(Args...) volatile;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 0;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) volatile noexcept> {
    using type = R(C::*)(Args...) volatile noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 0;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) volatile &> {
    using type = R(C::*)(Args...) volatile &;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 1;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) volatile & noexcept> {
    using type = R(C::*)(Args...) volatile & noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 1;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) volatile &&> {
    using type = R(C::*)(Args...) volatile &&;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 2;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) volatile && noexcept> {
    using type = R(C::*)(Args...) volatile && noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 2;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const volatile> {
    using type = R(C::*)(Args...) const volatile;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 0;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const volatile noexcept> {
    using type = R(C::*)(Args...) const volatile noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 0;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const volatile &> {
    using type = R(C::*)(Args...) const volatile &;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 1;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const volatile & noexcept> {
    using type = R(C::*)(Args...) const volatile & noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 1;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const volatile &&> {
    using type = R(C::*)(Args...) const volatile &&;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 2;
};

template<typename C, typename R, typename... Args>
struct mfn_traits<R(C::*)(Args...) const volatile && noexcept> {
    using type = R(C::*)(Args...) const volatile && noexcept;
    using class_type = C;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = true;
    static constexpr bool is_volatile = true;
    static constexpr bool is_static = false;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 2;
};

template<typename R, typename... Args>
struct mfn_traits<R(*)(Args...)> {
    using type = R(*)(Args...);
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = true;
    static constexpr bool is_noexcept = false;
    static constexpr unsigned ref_qual = 0;
};

template<typename R, typename... Args>
struct mfn_traits<R(*)(Args...) noexcept> {
    using type = R(*)(Args...) noexcept;
    using return_type = R;
    using args_tuple = std::tuple<Args...>;
    static constexpr size_t arg_count = sizeof...(Args);
    static constexpr bool is_const = false;
    static constexpr bool is_volatile = false;
    static constexpr bool is_static = true;
    static constexpr bool is_noexcept = true;
    static constexpr unsigned ref_qual = 0;
};

// 按方法形参类型转发实参:
//   右值引用形参 T&& -> std::move; 左值引用形参 T& -> 左值;
//   仅移动按值形参 (如 unique_ptr) -> std::move; 可拷贝按值形参 -> 左值拷贝
template<typename A>
LCF_FORCE_INLINE decltype(auto) forward_arg(const void* p) noexcept
{
    using T = std::remove_reference_t<A>;
    T* tp = static_cast<T*>(const_cast<void*>(p));
    if constexpr (std::is_rvalue_reference_v<A>)
    {
        return std::move(*tp);
    }
    else if constexpr (std::is_lvalue_reference_v<A>)
    {
        return *tp;
    }
    else if constexpr (!std::is_copy_constructible_v<T>)
    {
        return std::move(*tp);
    }
    else
    {
        return *tp;
    }
}

// 统一收尾: 把 call 的结果按 void / 引用 / 值 三类写入 result (result 允许为 nullptr)
template<typename R, typename Call>
LCF_FORCE_INLINE void write_invoker_result(void* result, Call&& call) noexcept
{
    if constexpr (std::is_void_v<R>)
    {
        std::forward<Call>(call)();
        (void)result;
    }
    else if constexpr (std::is_reference_v<R>)
    {
        if (result == nullptr)
        {
            std::forward<Call>(call)();
            return;
        }
        using bare_t = std::remove_cv_t<std::remove_reference_t<R>>;
        void* addr = const_cast<void*>(static_cast<const volatile void*>(
            std::addressof(std::forward<Call>(call)())));
        std::memcpy(result, &addr, sizeof(addr));
        (void)sizeof(bare_t);
    }
    else
    {
        if (result != nullptr)
        {
            new (result) R(std::forward<Call>(call)());
        }
        else
        {
            std::forward<Call>(call)();
        }
    }
}


// 编译期成员函数模板 invoker
template<auto Fn, typename MFnType>
struct mfn_invoker_t;

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...)> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) &> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) & noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) &&> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) && noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const &> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const & noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const &&> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const && noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) volatile> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) volatile noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) volatile &> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) volatile & noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) volatile &&> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) volatile && noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const volatile> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const volatile noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const volatile &> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const volatile & noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const volatile &&> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*Fn)(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename C, typename R, typename... Args>
struct mfn_invoker_t<Fn, R(C::*)(Args...) const volatile && noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        if (obj == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*Fn)(forward_arg<Args>(args[Is])...);
    }
};

// 编译期静态函数模板 invoker
template<auto Fn, typename MFnType>
struct sfn_invoker_t;

template<auto Fn, typename R, typename... Args>
struct sfn_invoker_t<Fn, R(*)(Args...)> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        (void)obj;
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const void* const* args, std::index_sequence<Is...>) noexcept {
        return Fn(forward_arg<Args>(args[Is])...);
    }
};

template<auto Fn, typename R, typename... Args>
struct sfn_invoker_t<Fn, R(*)(Args...) noexcept> {
    static void invoke(void* obj, const void* const* args, void* result, const void*) noexcept {
        (void)obj;
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const void* const* args, std::index_sequence<Is...>) noexcept {
        return Fn(forward_arg<Args>(args[Is])...);
    }
};

// 运行期成员函数指针 invoker: 指针从 fn 参数读取
template<typename MFnType>
struct mfn_ptr_invoker;

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...)> {
    using fn_type = R(C::*)(Args...);
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) noexcept> {
    using fn_type = R(C::*)(Args...) noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) &> {
    using fn_type = R(C::*)(Args...) &;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) & noexcept> {
    using fn_type = R(C::*)(Args...) & noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) &&> {
    using fn_type = R(C::*)(Args...) &&;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) && noexcept> {
    using fn_type = R(C::*)(Args...) && noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const> {
    using fn_type = R(C::*)(Args...) const;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const noexcept> {
    using fn_type = R(C::*)(Args...) const noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const &> {
    using fn_type = R(C::*)(Args...) const &;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const & noexcept> {
    using fn_type = R(C::*)(Args...) const & noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const &&> {
    using fn_type = R(C::*)(Args...) const &&;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const && noexcept> {
    using fn_type = R(C::*)(Args...) const && noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) volatile> {
    using fn_type = R(C::*)(Args...) volatile;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) volatile noexcept> {
    using fn_type = R(C::*)(Args...) volatile noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) volatile &> {
    using fn_type = R(C::*)(Args...) volatile &;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) volatile & noexcept> {
    using fn_type = R(C::*)(Args...) volatile & noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) volatile &&> {
    using fn_type = R(C::*)(Args...) volatile &&;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) volatile && noexcept> {
    using fn_type = R(C::*)(Args...) volatile && noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        C* self = static_cast<C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const volatile> {
    using fn_type = R(C::*)(Args...) const volatile;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const volatile noexcept> {
    using fn_type = R(C::*)(Args...) const volatile noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const volatile &> {
    using fn_type = R(C::*)(Args...) const volatile &;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const volatile & noexcept> {
    using fn_type = R(C::*)(Args...) const volatile & noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (self->*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const volatile &&> {
    using fn_type = R(C::*)(Args...) const volatile &&;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*fp)(forward_arg<Args>(args[Is])...);
    }
};

template<typename C, typename R, typename... Args>
struct mfn_ptr_invoker<R(C::*)(Args...) const volatile && noexcept> {
    using fn_type = R(C::*)(Args...) const volatile && noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        if (fn == nullptr || obj == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        const C* self = static_cast<const C*>(obj);
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(self, fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(const C* self, fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return (std::move(*self).*fp)(forward_arg<Args>(args[Is])...);
    }
};

// 运行期静态函数指针 invoker
template<typename FnType>
struct sfn_ptr_invoker;

template<typename R, typename... Args>
struct sfn_ptr_invoker<R(*)(Args...)> {
    using fn_type = R(*)(Args...);
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        (void)obj;
        if (fn == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return fp(forward_arg<Args>(args[Is])...);
    }
};

template<typename R, typename... Args>
struct sfn_ptr_invoker<R(*)(Args...) noexcept> {
    using fn_type = R(*)(Args...) noexcept;
    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept {
        (void)obj;
        if (fn == nullptr) { return; }
        fn_type fp = nullptr;
        std::memcpy(&fp, fn, sizeof(fp));
        if (fp == nullptr) { return; }
        write_invoker_result<R>(result, [&]() -> R {
            return call_impl(fp, args, std::index_sequence_for<Args...>{});
        });
    }
private:
    template<size_t... Is>
    static R call_impl(fn_type fp, const void* const* args, std::index_sequence<Is...>) noexcept {
        return fp(forward_arg<Args>(args[Is])...);
    }
};

// 返回类型 id (引用返回取被引用类型 canonical id)
template<typename R>
LCF_FORCE_INLINE int return_type_id() noexcept
{
    if constexpr (std::is_void_v<R>) { return -1; }
    else { return type_id::get_type_id<canonical_type_t<R>>(); }
}

template<typename... Args>
dense<int> make_arg_ids() noexcept
{
    dense<int> ids;
    if constexpr (sizeof...(Args) > 0)
    {
        ids.increase_capacity(sizeof...(Args));
        (ids.emplace_back(type_id::get_type_id<canonical_type_t<Args>>()), ...);
    }
    return ids;
}

template<typename Tuple>
struct arg_ids_tuple_helper;

template<typename... Args>
struct arg_ids_tuple_helper<std::tuple<Args...>>
{
    static dense<int> make_dense() noexcept { return make_arg_ids<Args...>(); }
    static constexpr size_t count = sizeof...(Args);
};

template<typename MFnType>
struct arg_ids_maker
{
    using tuple_t = typename mfn_traits<MFnType>::args_tuple;
    using helper = arg_ids_tuple_helper<tuple_t>;
    static dense<int> make() noexcept { return helper::make_dense(); }
};

// 无堆分配的静态参数 id 数组 (函数内 static const 生命周期至程序结束, 零动态内存)
template<typename MFnType>
const auto& static_arg_ids_array() noexcept
{
    using tuple_t = typename mfn_traits<MFnType>::args_tuple;
    constexpr size_t n = std::tuple_size_v<tuple_t>;
    auto build = []<size_t... Is>(std::index_sequence<Is...>) noexcept
    {
        return std::array<int, n>{type_id::get_type_id<
            canonical_type_t<std::tuple_element_t<Is, tuple_t>>>()...};
    };
    static const auto ids = build(std::make_index_sequence<n>{});
    return ids;
}


// === 仿函数 / lambda 方法注册支持 (内联平凡拷贝存储于 method_meta::fn_storage, 零堆分配) ===

template<typename Tuple, typename = void>
struct lambda_first_arg
{
    using type = void;
};

template<typename Tuple>
struct lambda_first_arg<Tuple, std::enable_if_t<(std::tuple_size_v<Tuple> > 0)>>
{
    using type = std::tuple_element_t<0, Tuple>;
};

template<typename Tuple, size_t... Is>
auto drop_first_tuple_impl(std::index_sequence<Is...>) noexcept -> std::tuple<std::tuple_element_t<Is + 1, Tuple>...>;

template<typename Tuple>
using drop_first_tuple_t = decltype(drop_first_tuple_impl<Tuple>(std::make_index_sequence<
    (std::tuple_size_v<Tuple> > 0 ? std::tuple_size_v<Tuple> - 1 : 0)>{}));

// 判断 lambda 首参是否为宿主对象参数 (T&, const T&, T*, const T* 等)
template<typename T, typename First>
inline constexpr bool is_lambda_self_arg_v =
    !std::is_void_v<First> &&
    (std::is_convertible_v<T&, First> || std::is_convertible_v<T*, First>);

template<typename T, typename Fn, typename Tuple, bool TakesObj>
struct lambda_traits_impl;

template<typename T, typename Fn, typename... RawArgs>
struct lambda_traits_impl<T, Fn, std::tuple<RawArgs...>, true>
{
    using raw_tuple = std::tuple<RawArgs...>;
    static_assert(sizeof...(RawArgs) >= 1, "lambda takes_obj requires self parameter");
    using args_tuple = drop_first_tuple_t<raw_tuple>;
    static constexpr size_t arg_count = std::tuple_size_v<args_tuple>;
    static constexpr bool is_static = false;

    template<typename Tuple>
    struct result_select;

    template<typename... Args>
    struct result_select<std::tuple<Args...>>
    {
        using type = std::invoke_result_t<const Fn&, std::tuple_element_t<0, raw_tuple>, Args...>;
    };

    using return_type = typename result_select<args_tuple>::type;

    template<size_t... Is>
    static return_type invoke_with_self(const Fn& f, void* obj, const void* const* args, std::index_sequence<Is...>) noexcept
    {
        using first_t = std::tuple_element_t<0, raw_tuple>;
        if constexpr (std::is_pointer_v<first_t>)
        {
            return f(static_cast<first_t>(obj), forward_arg<std::tuple_element_t<Is, args_tuple>>(args[Is])...);
        }
        else
        {
            using ref_target = std::remove_reference_t<first_t>;
            ref_target* self_ptr = static_cast<ref_target*>(obj);
            return f(*self_ptr, forward_arg<std::tuple_element_t<Is, args_tuple>>(args[Is])...);
        }
    }
};

template<typename T, typename Fn, typename... RawArgs>
struct lambda_traits_impl<T, Fn, std::tuple<RawArgs...>, false>
{
    using raw_tuple = std::tuple<RawArgs...>;
    using args_tuple = raw_tuple;
    static constexpr size_t arg_count = sizeof...(RawArgs);
    static constexpr bool is_static = true;

    template<typename Tuple>
    struct result_select;

    template<typename... Args>
    struct result_select<std::tuple<Args...>>
    {
        using type = std::invoke_result_t<const Fn&, Args...>;
    };

    using return_type = typename result_select<args_tuple>::type;

    template<size_t... Is>
    static return_type invoke_no_self(const Fn& f, const void* const* args, std::index_sequence<Is...>) noexcept
    {
        return f(forward_arg<std::tuple_element_t<Is, args_tuple>>(args[Is])...);
    }
};

template<typename T, typename Fn>
struct lambda_method_traits
{
    using callable_t = std::remove_cv_t<Fn>;
    using raw_tuple = typename mfn_traits<decltype(&callable_t::operator())>::args_tuple;
    static constexpr size_t raw_count = std::tuple_size_v<raw_tuple>;
    using first_arg_t = typename lambda_first_arg<raw_tuple>::type;
    static constexpr bool takes_obj = is_lambda_self_arg_v<T, first_arg_t>;

    using impl = lambda_traits_impl<T, Fn, raw_tuple, takes_obj>;
    using args_tuple = typename impl::args_tuple;
    using return_type = typename impl::return_type;
    static constexpr size_t arg_count = impl::arg_count;
    static constexpr bool is_static = impl::is_static;
};

template<typename T, typename Fn>
struct fn_lambda_invoker
{
    using tr = lambda_method_traits<T, Fn>;
    using return_type = typename tr::return_type;

    static void invoke(void* obj, const void* const* args, void* result, const void* fn) noexcept
    {
        if (fn == nullptr || (obj == nullptr && !tr::is_static)) { return; }
        alignas(Fn) std::byte buf[sizeof(Fn)];
        std::memcpy(buf, fn, sizeof(Fn));
        const Fn* f = std::launder(reinterpret_cast<const Fn*>(buf));
        write_invoker_result<return_type>(result, [&]() -> return_type {
            if constexpr (tr::takes_obj)
            {
                return tr::impl::invoke_with_self(*f, obj, args, std::make_index_sequence<tr::arg_count>{});
            }
            else
            {
                return tr::impl::invoke_no_self(*f, args, std::make_index_sequence<tr::arg_count>{});
            }
        });
    }
};

template<typename T, typename Fn>
const auto& lambda_arg_ids_holder() noexcept
{
    using tr = lambda_method_traits<T, Fn>;
    using tuple_t = typename tr::args_tuple;
    constexpr size_t n = tr::arg_count;
    auto build = []<size_t... Is>(std::index_sequence<Is...>) noexcept
    {
        return std::array<int, n>{type_id::get_type_id<
            canonical_type_t<std::tuple_element_t<Is, tuple_t>>>()...};
    };
    static const auto ids = build(std::make_index_sequence<n>{});
    return ids;
}

} // namespace detail
} // namespace reflect
