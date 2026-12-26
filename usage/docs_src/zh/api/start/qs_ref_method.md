---
id: qs_ref_method
title: "反射示例 2：方法注册与调用"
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

本例演示成员方法（含引用返回值、`volatile`/`const volatile`/`noexcept`/引用限定符、超过 255 参数的方法）注册、`invoke_into` / `invoke_void_call` / `invoke` / `try_invoke` 调用、按名与按参数重载查询、继承方法查找、软失败兜底、遍历与 `rename_method` 重命名。

## 完整示例

```cpp
#include "reflection/manager.hpp"
#include <cstdio>
#include <optional>
#include <utility>

struct Calc
{
    int base = 100;

    int add(int a, int b) const noexcept { return base + a + b; }
    int sub(int a, int b) const { return base + a - b; }

    // 引用返回值：合法支持（不再 static_assert 拒绝）
    int& slot() noexcept { return base; }
    const int& cslot() const noexcept { return base; }

    // 全限定符支持：volatile、const volatile、noexcept 任意组合、& / && 引用限定
    int cv_func(int x) const volatile noexcept { return int(x) + 1; }
    int lref_func() & { return 11; }
    int rref_func() && noexcept { return 22; }

    // 静态/自由函数
    static int twice(int v) noexcept { return 2 * v; }
};

int static_sum(int a, int b) noexcept { return a + b; }

int main()
{
    reflect::manager m;
    m.add_type<Calc>();

    // 1. 编译期成员指针注册（同名不同参数可重载共存；重复同一函数指针返回 om_err_reflect_duplicate）
    operating_message om = m.add_method<&Calc::add>("add");
    om += m.add_method("sub", static_cast<int (Calc::*)(int, int) const>(&Calc::sub)); // 运行时函数指针重载
    om += m.add_method<&Calc::slot>("slot");
    om += m.add_method<&Calc::cslot>("cslot");
    om += m.add_method<&Calc::cv_func>("cv_func");
    om += m.add_method<&Calc::lref_func>("lref_func");
    om += m.add_method<&Calc::rref_func>("rref_func");
    om += m.add_static_method<Calc>("static_sum", static_sum); // 自由函数作为静态方法
    om += m.add_static_method<Calc, &Calc::twice>("twice");

    if (!om) { return 1; }

    Calc c;
    reflect::query_view q = m.get<Calc>();

    // 2. 推荐：invoke_into（R 必须是非引用值类型），结果写入 out，返回 operating_message
    int out = 0;
    operating_message r1 = q.invoke_into<int>(out, &c, "add", 3, 4);
    std::printf("add -> out=%d ok=%d\n", out, int(r1.ok())); // out = 107

    // 值类型 R 也可直接拷贝引用返回值（R 不能写 int&）
    operating_message r2 = q.invoke_into<int>(out, &c, "slot");
    std::printf("slot copy -> %d ok=%d\n", out, int(r2.ok())); // 100

    // 3. 引用返回拿真实引用：用 try_invoke<T&> / try_invoke<const T&>，返回指针 T* / const T*
    if (int* p = q.try_invoke<int&>(&c, "slot")) { *p = 55; }
    const int* cp = q.try_invoke<const int&>(&c, "cslot");
    std::printf("after ref write, base=%d, cslot=%d\n", c.base, cp ? *cp : -1); // 55, 55

    // 4. void 返回调用：invoke_void_call 只匹配 void 返回方法（非 void 方法返回 om_err_reflect_method_not_found）
    operating_message rv = q.invoke_void_call(&c, "add", 1, 2); // add 返回 int，不匹配 -> 返回失败 om 并上报
    std::printf("void call on int-return ok=%d\n", int(rv.ok())); // 0

    // 5. 软失败 try_invoke：不上报错误钩子，不发心跳式错误；按 R 返回不同兜底类型
    //    R = void -> bool；R 为非引用值 -> std::optional<R>；R 为引用 -> T* / const T*
    bool vb = q.try_invoke<void>(&c, "rref_func"); // rref_func 返回 int，故不匹配 void -> false
    std::optional<int> oi = q.try_invoke<int>(&c, "add", 10, 20);
    std::optional<int> bad = q.try_invoke<int>(&c, "add", 10); // 参数个数不符 -> std::nullopt
    std::printf("try_invoke: vb=%d oi=%d bad_has=%d\n", int(vb), int(oi.value_or(-1)), int(bad.has_value()));

    // 6. 直接返回值接口 invoke<R>：失败不 abort，经 report_error 上报并返回 R{}（引用返回给静态兜底引用）
    int v = q.invoke<int>(&c, "add", 1, 2);             // 正常值
    int missing_v = q.invoke<int>(&c, "missing_fn");    // 未注册 -> 上报 om_err_reflect_method_not_found 并返回 0
    std::printf("invoke v=%d missing_v=%d\n", v, missing_v);

    // 7. 静态方法与继承可见性：is_static 方法调用 obj 传 nullptr 也可；派生类可直接调用基类方法（地址自动调整）
    int s = q.invoke<int>(nullptr, "static_sum", 6, 7); // 13
    std::printf("static_sum=%d\n", s);

    // 8. 重载/方法元数据查找与遍历
    const int ids2[] = { type_id::get_type_id<int>(), type_id::get_type_id<int>() };
    const reflect::method_meta* mm = q.find_overload("add", ids2, 2); // 精确匹配参数 id 列表（不看返回值，支持基类）
    if (mm != nullptr)
    {
        std::printf("overload arg_count=%u return_kind=%u is_const=%d is_noexcept=%d\n",
                    mm->arg_count, unsigned(mm->return_kind), int(mm->is_const), int(mm->is_noexcept));
    }

    // method_view 遍历本类型直接方法（不含基类方法；range-for 得到 const method_meta&）
    reflect::method_view mv = m.get_methods<Calc>();
    for (const reflect::method_meta& entry : mv)
    {
        std::printf("method %s argc=%u ref_qual=%u\n", entry.name, entry.arg_count, unsigned(entry.ref_qual));
    }
    // 按名查单个方法（支持基类）；同名重载只返回第一个命中项
    const reflect::method_meta* any_add = m.method<Calc>("add");

    // 9. 重命名与移除：返回 operating_message，内部哈希索引同步保持一致
    operating_message rr0 = m.rename_method<&Calc::lref_func>("lref_func", "left_only"); // 编译期成员指针指定签名
    operating_message rr1 = m.rename_method<&Calc::sub>("sub", "subtract");
    operating_message rr2 = m.rename_method("add", "plus", static_cast<int (Calc::*)(int, int) const>(&Calc::add)); // 运行时指针：(old_name, new_name, ptr)
    std::printf("rename ok=%d %d %d\n", int(rr0.ok()), int(rr1.ok()), int(rr2.ok()));

    (void)any_add;
    return 0;
}
```

## 要点与注意事项

### 1. 参数与重载匹配规则（务必注意）

- **参数匹配按规范化类型 id 精确相等**：`canonical_type_t<T>` 为 `std::remove_cv_t<std::remove_reference_t<T>>`（去引用、去顶层 cv，但保留指向的元素的 const）。**不做隐式数值转换**（实参 `int` 不会匹配形参 `long`）。
- **字符串字面量与数组实参的坑**：字符串字面量（`const char[N]`）和数组实参在规范化后仍是数组类型 id，不会匹配 `const char*` / `int*` 形参 id。调用带指针参数的方法时，先放进指针变量再传：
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
- **同名重载与限定符遮蔽**：
  - `add_method` 允许同一类型下注册**同名不同参数**的多个方法（数量不受固定上限约束），仅当 `invoker` 与函数指针字节完全相同时判为 `om_err_reflect_duplicate`。
  - 调用匹配只看 `名称 + arg_count + 各参数规范化 type_id + return_compatible<R>`，**不检查方法上的 `const`/`volatile`/`ref_qual` 与对象是否匹配**，也不按限定符区分优先级。因此若把签名参数相同但限定符不同的重载（如 `foo()` 与 `foo() const`）注册为**同一个名字**，解析会命中**本类中先注册的那个**。如需精确区分调用它们，建议注册为不同名称，或让同名重载在参数类型/个数上有区别。
  - `&&` 引用限定方法的底层调用器内部执行 `(std::move(*self).*Fn)(...)`，即每次反射调用都会以右值方式作用于传入对象（对象状态可能被移动消耗，与直接写 `std::move(obj).rref_func()` 一致）。

### 2. 四种调用接口对比

| 接口（`query_view` / `manager`） | `R` 约束 | 成功返回 | 失败行为（**全部不 abort**） |
|----------------------------------|----------|----------|------------------------------|
| `q.invoke_into<R>(out, obj, name, args...)` / `m.invoke<R>(out, obj, name, args...)` | **`R` 必须是非引用值类型**（`static_assert(!std::is_reference_v<R>)`） | `operating_message`（成功），结果写 `out`；若方法返回 `T&` 则拷贝其值 | 返回失败 `operating_message` 并经 `report_error` 上报（未找到 `om_err_reflect_method_not_found`、对象为空 `om_err_null_pointer`、`out` 不可赋值 `om_err_unsupported_operation` 等） |
| `q.invoke_void_call(obj, name, args...)` / `m.invoke_void(obj, name, args...)` | 匹配 `void` 返回方法 | `operating_message` 成功 | 不匹配/失败返回失败 `om` 并上报（非 `void` 返回方法不会被它匹配） |
| `q.invoke<R = void>(obj, name, args...)`（`manager` 上对应封装为 `invoke<R>(out, ...)`，直接返回值版在 `query_view` 上） | 值返回要求 `R` 可默认构造；引用返回 `R = T&`/`const T&` 也支持（同样要求被引用类型可默认构造作为兜底） | 直接返回 `R`（引用返回给真实引用） | **不 abort，经 `report_error` 上报具体原因**，返回 `R{}`；引用返回失败返回**静态默认构造兜底对象引用** |
| `q.try_invoke<R = void>(obj, name, args...)` / `m.try_invoke<R = void>(obj, name, args...)` | `R = void` 匹配 void；`R` 值匹配值/可拷贝引用返回；`R = T&` 匹配非 const 引用返回；`R = const T&` 匹配 `T&` 或 `const T&` 返回 | `R = void` → `bool`；`R` 非引用 → `std::optional<R>`；`R` 引用 → `T*` / `const T*`（指向对象内真实成员，可写） | **软失败，不上报错误**：分别返回 `false`、`std::nullopt`、`nullptr` |

### 3. 引用返回值支持总结（旧 FAQ 已过时）

- “引用返回值不支持”已经**完全过时**：`T&`、`const T&`（以及普通值类型返回）的成员函数都能通过 `add_method` 正常注册。
- 拿到原引用指针用 `try_invoke<T&>`（对 `T&` 返回）或 `try_invoke<const T&>`（对 `T&` 或 `const T&` 返回）：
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
- 若只想拿一份值拷贝，直接 `try_invoke<int>` 或 `invoke_into<int>(out, ...)` 即可。
- `q.invoke<T&>(obj, ...)` 也能返回原引用，但失败时必须返回静态兜底引用，因此要求 `T` 可默认构造（不可默认构造类型请用 `try_invoke<T&>`，同时注意 `q.invoke` 要求非 const `void*` 调用对象时子对象非空）。

### 4. 继承方法查找与遍历边界

- `method_by_name`、`find_overload` 以及所有调用接口都会**沿已注册基类向上查找**，并对对象子对象指针做正确的 `offset` / `adjust_fn` 调整（兼容多继承、虚继承、`add_base_with_adjuster`）。派生类自身有匹配项优先于基类；本类没有匹配参数的重载时会继续到基类中找匹配重载。向上查找深度受 `LCF_REFLECT_MAX_INHERITANCE_DEPTH`（默认 128）限制。
- 同名基类/派生类字段方法遮蔽规则与字段一致：本类优先，同名同级多基类按基类注册顺序取第一个命中。
- `method_count()`、`method(i)`、`method_ptr(i)`、`m.get_methods<T>()`（`method_view`）**只统计/遍历本类型直接方法**（一个方法重载占一项，`size() == method_count()`），不含基类。`at(i)` 越界返回 `nullptr` 不上报；`operator[](i)` 越界上报 `om_err_out_of_range` 并返回静态兜底引用。
- 更多 `method_meta` 公开字段（`return_kind`、`return_is_const`、`is_volatile`、`ref_qual` 等）见同分组（Reflection 反射）中的《reflection — 元数据字段与容量》页面。
