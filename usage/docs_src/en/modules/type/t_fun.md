---
id: t_fun
title: "t_fun — Function wrappers"
band: modules
group: type
group_title: "类型工具"
group_title_en: "Type Utilities"
band_title: "模块接口"
band_title_en: "Module Interfaces"
order: 2
icon:
header: "part/type/t_fun.hpp"
---
Global namespace. `noexcept`.

A deferred invoker whose function type is deduced at compile time; supports function pointers and member function pointers (const/non-const). The user does not need to specify template arguments — CTAD deduces them automatically. void return values are specialized so that `result_ptr()` returns `nullptr`.

## Interfaces

| Interface | Description |
|------|------|
| `t_fun v{f, args...}` | Construct, binding the function and arguments (deduced via CTAD) |
| `v()` | Call with the bound arguments |
| `v(a, b)` | Call with the supplied arguments, without modifying the bound arguments |
| `v.fun()` / `v.fun(a, b)` | Equivalent to operator() |
| `v.result_ptr()` | For non-void returns `R*`; for void returns `nullptr` |
| `v.result_reset()` | For non-void resets to the default value; for void has no effect |
| `v.target()` | The original callable object (function pointer / member function pointer) |
| `v.bound_arg<I>()` | Reference to the I-th bound argument (const/non-const overloads) |
| `v.set_arg<I>(v)` | Modify the I-th bound argument |
| `v.object()` | For member function pointer versions, the object pointer |
| `v.arity` | Compile-time constant, number of arguments |
| `v.return_type` | Compile-time type alias, return value type |
| `v.args_tuple` | Compile-time type alias, tuple of arguments |
| `v.then_call(g)` | Chained call, `g(v())`; void version `v(); g();` |
| `v.compose(g, more...)` | Multi-level composition, calls g, more... in sequence |
| `v.bind_front(args...)` | Set the first N bound arguments |
| `v.apply_n(count)` | Call repeatedly N times, returns the last result |
| `v.apply_range(data, n)` | Batch call over an array (arity==1) |
| `v.swap(other)` | swap |
| `v == other` / `v != other` | Compare target and bound arguments |
| `v.hash()` | Hash value |
| `v.empty()` | Whether it has been released |
| `v.release()` | Release ownership |
| `v.reset(args...)` | Reset all bound arguments |
| `os << v` | Stream diagnostic information |

## Usage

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

// === function pointer: calling with bound arguments ===
t_fun v1{free_add, 10, 20};
v1();                  // 30, uses the bound 10,20
v1.fun();              // 30, equivalent
v1(3, 4);              // 7,  uses supplied arguments, bound arguments unchanged
v1();                  // still 30, bound arguments were not overwritten

// === result_ptr / result_reset ===
int* p = v1.result_ptr();   // &result_, *p == 30
v1.result_reset();          // *p becomes 0
v1.result_ptr();            // &result_, *p == 0

// === target / bound_arg / set_arg ===
v1.target()(10, 20);        // 30, calls the original function pointer directly
v1.bound_arg<0>();          // 10
v1.set_arg<0>(100);
v1.set_arg<1>(200);
v1();                       // 300

// === compile-time metadata ===
static_assert(decltype(v1)::arity == 2);
static_assert(std::is_same_v<decltype(v1)::return_type, int>);

// === void return value ===
t_fun v2{free_void, 42};
v2();                       // call, no return value
void* p2 = v2.result_ptr(); // nullptr
v2.result_reset();          // no effect

t_fun v3{free_noop};        // function without arguments
v3();

// === std::string return value ===
t_fun v4{free_make_str, "abc"};
std::string s = v4();       // "abc"
std::string* p4 = v4.result_ptr();  // &result_, *p4 == "abc"
v4.result_reset();          // empty string

// === member function pointer ===
Calculator calc;
t_fun m1{&Calculator::add, &calc, 10, 20};
m1();                       // 30, binds object and arguments
m1(3, 4);                   // 7,  call with arguments
m1.object();                // &calc
m1.target();                // &Calculator::add

// const member function
t_fun m2{&Calculator::is_positive, &calc, 5};
m2();                       // true

// void member function
t_fun m3{&Calculator::no_return, &calc, 0};
m3();

// === move and copy ===
t_fun v5{std::move(v1)};    // move construction
t_fun v6{v5};                // copy construction
v5 = std::move(v6);          // move assignment

// === then_call chained call ===
t_fun v7{free_add, 10, 20};
int doubled = v7.then_call([](int x){ return x * 2; });  // 60
// void version: v(); g();

// === compose multi-level composition ===
int composed = v7.compose(
    [](int x){ return x * 2; },
    [](int x){ return x + 1; }
);  // (30*2)+1 = 61

// === bind_front sets the first N arguments ===
t_fun v8{free_add, 0, 0};
v8.bind_front(100);          // sets argument 0 to 100
v8.set_arg<1>(200);
v8();                        // 300

// === apply_n batch call ===
t_fun v9{free_add, 1, 2};
int last = v9.apply_n(1000); // calls 1000 times, returns the last result (3)

// === apply_range range application (arity==1) ===
t_fun v10{free_identity};
int data[] = {1, 2, 3, 4, 5};
int last_r = v10.apply_range(data, 5);  // calls for each element, returns the last (5)

// === swap ===
t_fun a{free_add, 1, 2};
t_fun b{free_add, 10, 20};
a.swap(b);
a();                         // 30 (after swap)
b();                         // 3

// === operator== / != ===
t_fun c1{free_add, 10, 20};
t_fun c2{free_add, 10, 20};
t_fun c3{free_add, 30, 40};
c1 == c2;                    // true (same target and bound arguments)
c1 != c3;                    // true

// === hash ===
size_t h = c1.hash();        // hash value

// === empty / release ===
t_fun v11{free_add, 10, 20};
v11.empty();                 // false
v11.release();               // release ownership
v11.empty();                 // true

// === reset all bound arguments ===
t_fun v12{free_add, 0, 0};
v12.reset(5, 6);
v12();                       // 11

// === operator<< stream output ===
t_fun v13{free_add, 10, 20};
std::cout << v13;            // [t_fun arity=2 target=set]
v13.release();
std::cout << v13;            // [t_fun arity=2 target=null]
```

## Caveats

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Return type is not default-constructible | Compile-time error | Ensure `R` is default-constructible |
| `set_arg<I>` out of range | Compile-time error | I < arity |
| `bound_arg<I>` out of range | Compile-time error | I < arity |
| Number of arguments in a parameterized call differs from the signature | Compile-time error | Number of arguments matches the function signature |
| Member function pointer version without an object | Compile-time error | Pass `C*` as the second constructor argument |
| Passing a non-const object pointer to a const member function | Compile-time error | Pass `const C*` |
| Dereferencing `result_ptr()` before calling | Reads the default-constructed value | Call `v()` first |
| Forgetting `result_reset()` after use | Reads the previous call's result | Call it when a reset is needed |
| `apply_range` used with arity != 1 | Compile-time error | Only usable when arity == 1 |
| Calling after `release` | Dereferences a null pointer | Check `empty()` before calling |
| `bind_front` with more arguments than arity | Compile-time error | Number of arguments <= arity |
| `reset` argument count differs from arity | Compile-time error | Number of arguments == arity |
| `then_call` g parameter type mismatch | Compile-time error | g accepts an argument of type R |
