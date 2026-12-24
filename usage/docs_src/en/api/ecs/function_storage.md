---
id: function_storage
title: "Function storage (callbacks as components)"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 9
icon:
header: "part/type/t_fun.hpp"
---
`t_fun` can be used directly as an ECS component with no wrapper struct. Different function signatures are automatically deduced as different component types, and are stored and invoked through the standard component interfaces of `ecs::manager`. See [t_fun](t_fun).

## Usage

```cpp

// Target functions for the callback
int  on_add(int a, int b) { return a + b; }
void on_callback(int x) { std::printf("cb: %d\n", x); }

ecs::manager mgr;
entity e = mgr.create_entity();

// Store t_fun directly as a component (no wrapper struct needed)
mgr.add(e, t_fun{on_add, 10, 20});

// Fetch and invoke
auto* cb = mgr.get_ptr<t_fun<int(int,int)>>(e);
if (cb)
{
    (*cb)();               // 30, invoked with bound arguments
    (*cb)(3, 4);           // 7,  invoked with overriding arguments
    cb->set_arg<0>(100);
    (*cb)();               // 300
}
```

## void return value and functions without parameters

```cpp
// void callback
entity e2 = mgr.create_entity();
mgr.add(e2, t_fun{on_callback, 42});
auto* v = mgr.get_ptr<t_fun<void(int)>>(e2);
(*v)();                    // prints "cb: 42"
v->result_ptr();           // nullptr

// Function without parameters
void on_noop() {}
entity e3 = mgr.create_entity();
mgr.add(e3, t_fun{on_noop});
auto* n = mgr.get_ptr<t_fun<void()>>(e3);
(*n)();
```

## Batch invocation through a View

```cpp
// Add a callback to multiple entities
entity e1 = mgr.create_entity();
entity e2 = mgr.create_entity();
entity e3 = mgr.create_entity();
mgr.add(e1, t_fun{on_add, 1, 2});
mgr.add(e2, t_fun{on_add, 10, 20});
mgr.add(e3, t_fun{on_add, 100, 200});

// Iterate all callback components and invoke them
size_t count = 0;
int sum = 0;
mgr.view<t_fun<int(int,int)>>().for_each([&](entity, t_fun<int(int,int)>& c) {
    sum += c();
    ++count;
});
// count == 3, sum == 333
```

## Changes inside a component persist

```cpp
entity e = mgr.create_entity();
mgr.add(e, t_fun{on_add, 1, 2});

// Modify on the first query
auto* p1 = mgr.get_ptr<t_fun<int(int,int)>>(e);
p1->set_arg<0>(100);
p1->set_arg<1>(200);

// Verify persistence on the second query
auto* p2 = mgr.get_ptr<t_fun<int(int,int)>>(e);
(*p2)();                   // 300, the modification persisted
```
