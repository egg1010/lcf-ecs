---
id: t_fun
title: "t_fun — 函数类型延迟调用器"
band: modules
group: type
group_title: "类型工具"
group_title_en: "Type Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 2
icon: F
header: "part/type/t_fun.hpp"
---
全局命名空间。`noexcept`。

编译期推导函数类型的延迟调用器，支持函数指针、成员函数指针（const/非 const）。用户无需输入模板参数，通过 CTAD 自动推导。void 返回值特化，`result_ptr()` 返回 `nullptr`。

## 接口

| 接口 | 说明 |
|------|------|
| `t_fun v{f, args...}` | 构造，绑定函数与参数（CTAD 推导） |
| `v()` | 用绑定参数调用 |
| `v(a, b)` | 用传入参数调用，不修改绑定参数 |
| `v.fun()` / `v.fun(a, b)` | 等价 operator() |
| `v.result_ptr()` | 非 void 返回 `R*`；void 返回 `nullptr` |
| `v.result_reset()` | 非 void 重置为默认值；void 无副作用 |
| `v.target()` | 原始可调用对象（函数指针 / 成员函数指针） |
| `v.bound_arg<I>()` | 第 I 个绑定参数引用（const/非 const 重载） |
| `v.set_arg<I>(v)` | 修改第 I 个绑定参数 |
| `v.object()` | 成员函数指针版本，对象指针 |
| `v.arity` | 编译期常量，参数数量 |
| `v.return_type` | 编译期类型别名，返回值类型 |
| `v.args_tuple` | 编译期类型别名，参数 tuple |
| `v.then_call(g)` | 链式调用，`g(v())`；void 版本 `v(); g();` |
| `v.compose(g, more...)` | 多级组合，依次调用 g, more... |
| `v.bind_front(args...)` | 设置前 N 个绑定参数 |
| `v.apply_n(count)` | 重复调用 N 次，返回最后结果 |
| `v.apply_range(data, n)` | 对数组批量调用（arity==1） |
| `v.swap(other)` | 交换 |
| `v == other` / `v != other` | 比较 target 与绑定参数 |
| `v.hash()` | 哈希值 |
| `v.empty()` | 是否已释放 |
| `v.release()` | 释放所有权 |
| `v.reset(args...)` | 重置所有绑定参数 |
| `os << v` | 流输出诊断信息 |

## 使用

```cpp

int  free_add(int a, int b) { return a + b; }
void free_void(int x) { (void)x; }
void free_noop() {}
std::string free_make_str(const char* s) { return std::string(s); }

class Calculator
{
public:
    int add(int a, int b) { return a + b; }
    bool is_positive(int x) const { return x > 0; }
    void no_return(int x) { (void)x; }
};

// === 函数指针: 绑定参数调用 ===
t_fun v1{free_add, 10, 20};
v1();                  // 30, 用绑定的 10,20
v1.fun();              // 30, 等价
v1(3, 4);              // 7,  用传入参数, 不修改绑定参数
v1();                  // 仍 30, 绑定参数未被覆盖

// === result_ptr / result_reset ===
int* p = v1.result_ptr();   // &result_, *p == 30
v1.result_reset();          // *p 变为 0
v1.result_ptr();            // &result_, *p == 0

// === target / bound_arg / set_arg ===
v1.target()(10, 20);        // 30, 直接调用原始函数指针
v1.bound_arg<0>();          // 10
v1.set_arg<0>(100);
v1.set_arg<1>(200);
v1();                       // 300

// === 编译期元信息 ===
static_assert(decltype(v1)::arity == 2);
static_assert(std::is_same_v<decltype(v1)::return_type, int>);

// === void 返回值 ===
t_fun v2{free_void, 42};
v2();                       // 调用, 无返回值
void* p2 = v2.result_ptr(); // nullptr
v2.result_reset();          // 无副作用

t_fun v3{free_noop};        // 无参函数
v3();

// === std::string 返回值 ===
t_fun v4{free_make_str, "abc"};
std::string s = v4();       // "abc"
std::string* p4 = v4.result_ptr();  // &result_, *p4 == "abc"
v4.result_reset();          // 空字符串

// === 成员函数指针 ===
Calculator calc;
t_fun m1{&Calculator::add, &calc, 10, 20};
m1();                       // 30, 绑定对象与参数
m1(3, 4);                   // 7,  带参调用
m1.object();                // &calc
m1.target();                // &Calculator::add

// const 成员函数
t_fun m2{&Calculator::is_positive, &calc, 5};
m2();                       // true

// void 成员函数
t_fun m3{&Calculator::no_return, &calc, 0};
m3();

// === 移动与拷贝 ===
t_fun v5{std::move(v1)};    // 移动构造
t_fun v6{v5};                // 拷贝构造
v5 = std::move(v6);          // 移动赋值

// === then_call 链式调用 ===
t_fun v7{free_add, 10, 20};
int doubled = v7.then_call([](int x){ return x * 2; });  // 60
// void 版本: v(); g();

// === compose 多级组合 ===
int composed = v7.compose(
    [](int x){ return x * 2; },
    [](int x){ return x + 1; }
);  // (30*2)+1 = 61

// === bind_front 设置前 N 个参数 ===
t_fun v8{free_add, 0, 0};
v8.bind_front(100);          // 设置第 0 个参数为 100
v8.set_arg<1>(200);
v8();                        // 300

// === apply_n 批量调用 ===
t_fun v9{free_add, 1, 2};
int last = v9.apply_n(1000); // 调用 1000 次, 返回最后结果 (3)

// === apply_range 范围应用 (arity==1) ===
t_fun v10{free_identity};
int data[] = {1, 2, 3, 4, 5};
int last_r = v10.apply_range(data, 5);  // 对每个元素调用, 返回最后 (5)

// === swap 交换 ===
t_fun a{free_add, 1, 2};
t_fun b{free_add, 10, 20};
a.swap(b);
a();                         // 30 (交换后)
b();                         // 3

// === operator== / != ===
t_fun c1{free_add, 10, 20};
t_fun c2{free_add, 10, 20};
t_fun c3{free_add, 30, 40};
c1 == c2;                    // true (target 与绑定参数相同)
c1 != c3;                    // true

// === hash ===
size_t h = c1.hash();        // 哈希值

// === empty / release ===
t_fun v11{free_add, 10, 20};
v11.empty();                 // false
v11.release();               // 释放所有权
v11.empty();                 // true

// === reset 重置所有绑定参数 ===
t_fun v12{free_add, 0, 0};
v12.reset(5, 6);
v12();                       // 11

// === operator<< 流输出 ===
t_fun v13{free_add, 10, 20};
std::cout << v13;            // [t_fun arity=2 target=set]
v13.release();
std::cout << v13;            // [t_fun arity=2 target=null]
```

## 注意事项

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 返回值类型不可默认构造 | 编译期报错 | 确保 `R` 可默认构造 |
| `set_arg<I>` 越界 | 编译期报错 | I < arity |
| `bound_arg<I>` 越界 | 编译期报错 | I < arity |
| 带参调用参数数与签名不符 | 编译期报错 | 参数数量与函数签名一致 |
| 成员函数指针版本不传对象 | 编译期报错 | 构造时第二参数传 `C*` |
| const 成员函数传非 const 对象指针 | 编译期报错 | 传 `const C*` |
| `result_ptr()` 未调用就解引用 | 读到默认构造值 | 先调用 `v()` |
| 使用后忘记 `result_reset()` | 读到上次调用结果 | 需要重置时调用 |
| `apply_range` 用于 arity != 1 | 编译期报错 | 仅 arity == 1 时可用 |
| `release` 后再调用 | 解引用空指针 | 调用前检查 `empty()` |
| `bind_front` 参数数超过 arity | 编译期报错 | 参数数 <= arity |
| `reset` 参数数与 arity 不符 | 编译期报错 | 参数数 == arity |
| `then_call` 的 g 参数类型不匹配 | 编译期报错 | g 接受 R 类型参数 |
