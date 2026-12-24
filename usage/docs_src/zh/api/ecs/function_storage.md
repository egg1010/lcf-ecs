---
id: function_storage
title: "函数存储（回调作为组件）"
band: api
group: ecs
group_title: "ECS 实体组件系统"
group_title_en: "ECS"
band_title: "库接口"
band_title_en: "Library API"
order: 9
icon: F
header: "part/type/t_fun.hpp"
---
`t_fun` 可直接作为 ECS 组件，无需任何包装结构体。不同函数签名自动推导为不同组件类型，通过 `ecs::manager` 的标准组件接口存储与调用。详见 [t_fun](t_fun)。

## 使用

```cpp

// 回调目标函数
int  on_add(int a, int b) { return a + b; }
void on_callback(int x) { std::printf("cb: %d\n", x); }

ecs::manager mgr;
entity e = mgr.create_entity();

// 直接存储 t_fun 作为组件 (无需包装结构体)
mgr.add(e, t_fun{on_add, 10, 20});

// 获取并调用
auto* cb = mgr.get_ptr<t_fun<int(int,int)>>(e);
if (cb)
{
    (*cb)();               // 30, 用绑定参数调用
    (*cb)(3, 4);           // 7,  带参覆盖调用
    cb->set_arg<0>(100);
    (*cb)();               // 300
}
```

## void 返回值与无参函数

```cpp
// void 回调
entity e2 = mgr.create_entity();
mgr.add(e2, t_fun{on_callback, 42});
auto* v = mgr.get_ptr<t_fun<void(int)>>(e2);
(*v)();                    // 打印 "cb: 42"
v->result_ptr();           // nullptr

// 无参函数
void on_noop() {}
entity e3 = mgr.create_entity();
mgr.add(e3, t_fun{on_noop});
auto* n = mgr.get_ptr<t_fun<void()>>(e3);
(*n)();
```

## 通过 View 批量调用

```cpp
// 为多个实体添加回调
entity e1 = mgr.create_entity();
entity e2 = mgr.create_entity();
entity e3 = mgr.create_entity();
mgr.add(e1, t_fun{on_add, 1, 2});
mgr.add(e2, t_fun{on_add, 10, 20});
mgr.add(e3, t_fun{on_add, 100, 200});

// 遍历所有回调组件并调用
size_t count = 0;
int sum = 0;
mgr.view<t_fun<int(int,int)>>().for_each([&](entity, t_fun<int(int,int)>& c) {
    sum += c();
    ++count;
});
// count == 3, sum == 333
```

## 组件内修改持久化

```cpp
entity e = mgr.create_entity();
mgr.add(e, t_fun{on_add, 1, 2});

// 第一次查询修改
auto* p1 = mgr.get_ptr<t_fun<int(int,int)>>(e);
p1->set_arg<0>(100);
p1->set_arg<1>(200);

// 第二次查询验证持久化
auto* p2 = mgr.get_ptr<t_fun<int(int,int)>>(e);
(*p2)();                   // 300, 修改已持久化
```
