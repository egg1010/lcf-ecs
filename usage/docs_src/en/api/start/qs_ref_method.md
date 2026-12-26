---
id: qs_ref_method
title: "Reflection Example 2: Methods & Invocation"
band: api
group: start
group_title: "快速上手"
group_title_en: "Quick Start"
band_title: "库接口"
band_title_en: "Library API"
order: 5
icon: R
header: reflection/manager.hpp
---

This example demonstrates compile-time and pointer-based method registration, full cv/ref/`noexcept` qualifiers, reference returns, calls with `invoke_into` / `invoke_void_call` / `invoke` / `try_invoke`, overload lookup, inherited method invocation, non-aborting fallbacks, iteration, and `rename_method`.

## Complete example

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <optional>

struct Calc
{
    int base = 100;

    int add(int a, int b) const noexcept { return base + a + b; }
    int sub(int a, int b) const { return base + a - b; }

    // Reference returns are fully supported (no static_assert rejection)
    int& slot() noexcept { return base; }
    const int& cslot() const noexcept { return base; }

    // Full qualifiers: volatile, const volatile, noexcept, & and && ref-qualifiers
    int cv_func(int x) const volatile noexcept { return int(x) + 1; }
    int lref_func() & { return 11; }
    int rref_func() && noexcept { return 22; }

    static int twice(int v) noexcept { return 2 * v; }
};

int static_sum(int a, int b) noexcept { return a + b; }

int main()
{
    reflect::manager m;
    m.add_type<Calc>();

    // 1. Registration (same name with different parameter lists can coexist; identical function pointer -> duplicate)
    operating_message om = m.add_method<&Calc::add>("add");
    om += m.add_method("sub", static_cast<int (Calc::*)(int, int) const>(&Calc::sub)); // runtime pointer overload
    om += m.add_method<&Calc::slot>("slot");
    om += m.add_method<&Calc::cslot>("cslot");
    om += m.add_method<&Calc::cv_func>("cv_func");
    om += m.add_method<&Calc::lref_func>("lref_func");
    om += m.add_method<&Calc::rref_func>("rref_func");
    om += m.add_static_method<Calc>("static_sum", static_sum); // free function as static method
    om += m.add_static_method<Calc, &Calc::twice>("twice");

    if (!om) { return 1; }

    Calc c;
    reflect::query_view q = m.get<Calc>();

    // 2. Recommended error-code call: invoke_into (R must be a NON-reference value type)
    int out = 0;
    operating_message r1 = q.invoke_into<int>(out, &c, "add", 3, 4);
    std::printf("add -> out=%d ok=%d\n", out, int(r1.ok())); // out = 107

    // A value R can also copy from a reference-returning method (write int, not int&)
    q.invoke_into<int>(out, &c, "slot");
    std::printf("slot copy -> %d\n", out); // 100

    // 3. Get the real reference: use try_invoke<T&> / try_invoke<const T&>, which return T* / const T*
    if (int* p = q.try_invoke<int&>(&c, "slot")) { *p = 55; }
    const int* cp = q.try_invoke<const int&>(&c, "cslot");
    std::printf("after ref write, base=%d, cslot=%d\n", c.base, cp ? *cp : -1); // 55, 55

    // 4. void calls: invoke_void_call matches ONLY void-returning methods
    operating_message rv = q.invoke_void_call(&c, "add", 1, 2); // add returns int -> fails (no match)
    std::printf("void call on int-return ok=%d\n", int(rv.ok())); // 0

    // 5. Soft-failure try_invoke: never reports to the error hook; return type depends on R:
    //    R = void -> bool; non-reference value R -> std::optional<R>; reference R -> T* / const T*
    bool vb = q.try_invoke<void>(&c, "rref_func"); // rref_func returns int, not void -> false
    std::optional<int> oi = q.try_invoke<int>(&c, "add", 10, 20);
    std::optional<int> bad = q.try_invoke<int>(&c, "add", 10); // wrong arity -> std::nullopt
    std::printf("try_invoke: vb=%d oi=%d bad_has=%d\n", int(vb), int(oi.value_or(-1)), int(bad.has_value()));

    // 6. Value-returning invoke<R>: on failure reports via report_error (never aborts) and returns R{} / static fallback
    int v = q.invoke<int>(&c, "add", 1, 2);
    int missing_v = q.invoke<int>(&c, "missing_fn"); // reports om_err_reflect_method_not_found and returns 0
    std::printf("invoke v=%d missing_v=%d\n", v, missing_v);

    // 7. Static methods can be called with nullptr obj; inherited methods are also callable on derived objects
    int s = q.invoke<int>(nullptr, "static_sum", 6, 7); // 13
    std::printf("static_sum=%d\n", s);

    // 8. Overload lookup and method metadata iteration
    const int ids2[] = { type_id::get_type_id<int>(), type_id::get_type_id<int>() };
    const reflect::method_meta* mm = q.find_overload("add", ids2, 2); // exact arg type ids (ignores return, includes bases)
    if (mm != nullptr)
    {
        std::printf("overload arg_count=%u return_kind=%u is_const=%d is_noexcept=%d\n",
                    mm->arg_count, unsigned(mm->return_kind), int(mm->is_const), int(mm->is_noexcept));
    }

    // method_view iterates DIRECT methods of Calc only (range-for yields const method_meta&)
    reflect::method_view mv = m.get_methods<Calc>();
    for (const reflect::method_meta& entry : mv)
    {
        std::printf("method %s argc=%u ref_qual=%u\n", entry.name, entry.arg_count, unsigned(entry.ref_qual));
    }
    const reflect::method_meta* any_add = m.method<Calc>("add");

    // 9. Rename & remove: return operating_message and keep hash-name indexes consistent
    operating_message rr1 = m.rename_method<&Calc::sub>("sub", "subtract"); // compile-time member pointer overload
    operating_message rr2 = m.rename_method("add", "plus",
        static_cast<int (Calc::*)(int, int) const>(&Calc::add)); // runtime pointer: (old_name, new_name, ptr)
    if (!rr1 || !rr2)
    {
        std::printf("rename failed: %.*s\n", int(::om_error_desc(rr1 ? rr2 : rr1).size()),
                    ::om_error_desc(rr1 ? rr2 : rr1).data());
    }

    (void)any_add;
    return 0;
}
```

## Key points

### 1. Argument and overload matching rules

- **Arguments match by exact canonical type id**: `canonical_type_t<T>` is `std::remove_cv_t<std::remove_reference_t<T>>` (strips reference and top-level cv, keeps pointee/element constness). **No implicit numeric conversions** happen: passing an `int` literal will not match a `long` parameter.
- **String literals and arrays do not match pointer parameters**: a string literal (`const char[N]`) or array argument canonicalizes to an array type id, which differs from `const char*` or `int*`. Store it in a pointer variable first:
  ```cpp
#include "reflection/manager.hpp"
#include <cstdio>

struct StrParser
{
    static int first_char(const char* s) noexcept { return s != nullptr ? static_cast<int>(s[0]) : -1; }
};

int main()
{
    reflect::manager m;
    m.add_type<StrParser>();
    m.add_static_method<StrParser>("parse", StrParser::first_char);
    reflect::query_view q = m.get<StrParser>();

    const char* text = "hello"; // canonical_type_t 去掉顶层引用/ cv，参数为 const char*
    int out = 0;
    operating_message om = q.invoke_into<int>(out, nullptr, "parse", text);
    std::printf("parse ok=%d out=%d\n", int(om.ok()), out); // 'h' == 104
    return (om.ok() && out == 104) ? 0 : 1;
}```
- **Overloads and qualifier shadowing**:
  - Registering multiple methods with the **same name and different parameter lists** is allowed with no fixed count limit. Only an identical `invoker` + function-pointer byte sequence is rejected as `om_err_reflect_duplicate`.
  - Invocation matching checks only **name + `arg_count` + canonical `arg_type_ids` + `return_compatible<R>`**. It does **not** filter by `is_const`/`is_volatile`/`ref_qual` or by object cv/value category, and never aborts. So if you register `foo()` and `foo() const` (same parameters) under the **same name**, the **first registered** one on the type wins regardless of call-site qualifiers. To call qualifier-specific overloads deterministically, register them under distinct names (or give them distinguishable parameter lists).
  - An `&&`-qualified method's invoker executes `(std::move(*self).*Fn)(...)`, so every reflected call applies it as an rvalue on the passed object (its state may be moved from, exactly like `std::move(obj).rref_func()`).

### 2. Four call interfaces compared (none ever abort)

| API | `R` requirement | Success result | Behavior on failure |
|-----|-----------------|----------------|---------------------|
| `q.invoke_into<R>(out, obj, name, args...)` / `m.invoke<R>(out, obj, name, args...)` | **`R` must be non-reference value** (`static_assert(!std::is_reference_v<R>)`) | `operating_message` ok, writes `out` (copies referent if method returns `T&`) | Returns failed `operating_message` and reports via `report_error` (`om_err_reflect_method_not_found`, `om_err_null_pointer` for null non-static `obj`, `om_err_unsupported_operation` if `out` not assignable) |
| `q.invoke_void_call(obj, name, args...)` / `m.invoke_void(obj, name, args...)` | Matches `void`-returning methods only | `operating_message` ok | Returns failed `om` and reports (`om_err_reflect_method_not_found` if return is non-void, etc.) |
| `q.invoke<R = void>(obj, name, args...)` | Value `R` must be default-constructible; `R = T&` / `const T&` also supported | Returns `R` directly (or referent reference) | **Reports** concrete code via `report_error`, then returns `R{}` (value) or a **static default-constructed fallback reference** (`R&`) |
| `q.try_invoke<R = void>(obj, name, args...)` / `m.try_invoke<R = void>(obj, name, args...)` | `R = void` matches `void`; value `R` matches value or copyable ref return of same `type_id`; `R = T&` matches non-const `T&` return; `R = const T&` matches `T&` or `const T&` return | `R = void` → `bool`; non-ref value `R` → `std::optional<R>`; reference `R` → `T*` / `const T*` (real object member address) | **Soft failure, no error report**: returns `false`, `std::nullopt`, or `nullptr` |

### 3. Reference return values — what changed

- Older notes saying "reference return types are unsupported" or "`method_meta` cannot represent `T&`" are **obsolete**. Both `T&` and `const T&` register normally, and `method_meta::return_kind` is `method_return_ref` with `return_type_id` equal to the cv-stripped referent's `type_id` (plus `return_is_const` recording constness).
- To modify the target object through a reference return, call `try_invoke<T&>` (returns `T*`) or `try_invoke<const T&>` (returns `const T*`):
  ```cpp
#include "reflection/manager.hpp"
#include <cstdio>

struct RefDemo
{
    int value = 7;
    int& slot() noexcept { return value; }
    const int& cslot() const noexcept { return value; }
};

int main()
{
    reflect::manager m;
    m.add_type<RefDemo>();
    m.add_method<&RefDemo::slot>("slot");
    m.add_method<&RefDemo::cslot>("cslot");
    RefDemo obj;
    reflect::query_view q = m.get<RefDemo>();

    int* p = q.try_invoke<int&>(&obj, "slot");              // 指向成员本身，改 *p 即改对象
    const int* cp = q.try_invoke<const int&>(&obj, "cslot"); // const 指针；若按 T& 取 const 返回则返回 nullptr
    int* bad = q.try_invoke<int&>(&obj, "cslot");
    if (p != nullptr) { *p = 42; }
    std::printf("p_val=%d cp_val=%d bad_is_null=%d\n",
                p != nullptr ? *p : -1, cp != nullptr ? *cp : -1, int(bad == nullptr));
    return (p != nullptr && *p == 42 && cp != nullptr && *cp == 42 && bad == nullptr) ? 0 : 1;
}```
- For non-default-constructible referent types `T`, always use `try_invoke<T&>` / `try_invoke<const T&>`: the value-returning `invoke<R>` fallback path requires `T` to be default-constructible for its static fallback object.

### 4. Inheritance lookup and iteration boundaries

- `method_by_name`, `find_overload`, and all invocation helpers search **registered base classes** upward and adjust `obj` to the matching base subobject (`offset` / `adjust_fn`, correct for multiple inheritance, virtual inheritance, and `add_base_with_adjuster`). Matching overloads declared directly on the derived type win first; if none match the argument list on the derived type, matching base overloads are found. Depth is bounded by `LCF_REFLECT_MAX_INHERITANCE_DEPTH` (default `128`).
- `method_count()`, `method(i)`, `method_ptr(i)`, and `m.get_methods<T>()` (`method_view`) cover **direct methods only** (one entry per overload). `at(i)` returns `nullptr` on out-of-range without reporting; `operator[](i)` reports `om_err_out_of_range` and returns a static fallback reference.
- For `arg_count` above 255: `arg_count` is `uint32_t`, so 256+ parameter methods register and invoke normally (only memory limits apply). `fn_storage` holds member/static function pointers up to 32 bytes.

See the metadata reference page in the **Reflection** group (`reflection — Metadata fields and capacity`) for full `method_meta` and `method_view` fields.
