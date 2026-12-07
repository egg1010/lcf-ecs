// test_module_t_fun.cpp - 模块功能测试: t_fun
#include "test_common.hpp"
#include "include/part/type/t_fun.hpp"

static int add_ints(int a, int b) { return a + b; }
static int g_accum = 0;
static void accumulate(int x) { g_accum += x; }

struct calc
{
    int base;
    int add_to(int x) { return base + x; }
    void bump(int x) { base += x; }
    int peek() const { return base; }
};

int main()
{
    t_begin("test_module_t_fun — 模块功能测试: t_fun");

    t_section(1, "返回值版本");
    {
        t_fun<int(int, int)> f{add_ints, 2, 3};
        t_check("arity == 2", t_fun<int(int, int)>::arity == 2);
        t_check("绑定参数调用", f() == 5);
        t_check("重复调用稳定", f() == 5);
        t_check("传入参数调用", f(10, 20) == 30);
    }

    t_section(2, "result_ptr / result_reset");
    {
        t_fun<int(int, int)> f{add_ints, 6, 7};
        int* rp = f.result_ptr();
        t_check("result_ptr 非空", rp != nullptr);
        f();
        t_check("result_ptr 反映结果", rp != nullptr && *rp == 13);
        f.result_reset();
        t_check("result_reset 归零", rp != nullptr && *rp == 0);
    }

    t_section(3, "void 版本");
    {
        g_accum = 0;
        t_fun<void(int)> vf{accumulate, 0};
        vf();
        t_check("void 绑定调用", g_accum == 0);
        vf(5);
        t_check("void 传入参数调用", g_accum == 5);
        vf(3);
        t_check("void 累加", g_accum == 8);
    }

    t_section(4, "类型属性");
    {
        using tf = t_fun<int(int, int)>;
        t_check("return_type", std::is_same_v<typename tf::return_type, int>);
        t_check("args_tuple", std::is_same_v<typename tf::args_tuple, std::tuple<int, int>>);
    }

    t_section(5, "空目标调用与 release");
    {
        t_fun<int(int, int)> f{nullptr, 0, 0};
        t_check("空目标 empty", f.empty());
        t_check("空目标调用返回 R{}", f() == 0);
        t_check("空目标传参调用返回 R{}", f(3, 4) == 0);

        t_fun<int(int, int)> g{add_ints, 2, 3};
        g.release();
        t_check("release 后 empty", g.empty());
        t_check("release 后调用返回 R{}", g() == 0);
        t_check("release 后传参调用返回 R{}", g(8, 9) == 0);

        g_accum = 0;
        t_fun<void(int)> vf{accumulate, 7};
        vf.release();
        vf();
        vf(5);
        t_check("void release 后调用无副作用", g_accum == 0);
    }

    t_section(6, "成员指针版本");
    {
        calc c{100};
        t_fun<int (calc::*)(int)> mf{&calc::add_to, &c, 5};
        t_check("成员指针绑定调用", mf() == 105);
        t_check("成员指针传参调用", mf(7) == 107);
        t_check("成员指针 empty 为假", !mf.empty());

        // 空对象指针: empty() 为真, 调用返回 R{} 而非崩溃
        t_fun<int (calc::*)(int)> mn{&calc::add_to, nullptr, 0};
        t_check("空 obj empty", mn.empty());
        t_check("空 obj 调用返回 R{}", mn() == 0);
        t_check("空 obj 传参调用返回 R{}", mn(9) == 0);

        // release 后成员指针调用 (原空指针解引用崩溃点)
        mf.release();
        t_check("release 后成员 empty", mf.empty());
        t_check("release 后成员调用返回 R{}", mf() == 0);
        t_check("release 后成员传参调用", mf(1) == 0);

        // const 成员版本
        const calc cc{42};
        t_fun<int (calc::*)() const> cf{&calc::peek, &cc};
        t_check("const 成员绑定调用", cf() == 42);
        cf.release();
        t_check("const 成员 release 后调用", cf() == 0);

        // void 成员版本
        t_fun<void (calc::*)(int)> vmf{&calc::bump, &c, 0};
        vmf(3);
        t_check("void 成员传参调用", c.base == 103);
        vmf.release();
        vmf(100);
        t_check("void 成员 release 后无副作用", c.base == 103);

        // hash 稳定性 (填充字节清零后确定)
        t_fun<int (calc::*)(int)> h1{&calc::add_to, &c, 5};
        t_fun<int (calc::*)(int)> h2 = h1;
        t_check("hash 拷贝一致", h1.hash() == h2.hash());
        calc c2{100};
        t_fun<int (calc::*)(int)> h3{&calc::add_to, &c2, 5};
        t_check("hash 不同对象不同", h1.hash() != h3.hash());
    }

    t_section(7, "noexcept 约束编译期性质");
    {
        // 可抛类型的编译期拒绝负例见独立探针 probe_t_fun_throw.cpp (预期编译失败)
        using tf = t_fun<int(int, int)>;
        using mf_t = t_fun<int (calc::*)(int)>;
        static_assert(std::is_nothrow_move_constructible_v<tf>);
        static_assert(std::is_nothrow_move_assignable_v<tf>);
        static_assert(std::is_nothrow_move_constructible_v<mf_t>);
        static_assert(std::is_nothrow_move_assignable_v<mf_t>);
        t_check("nothrow 移动构造", std::is_nothrow_move_constructible_v<tf>);
        t_check("nothrow 移动赋值", std::is_nothrow_move_assignable_v<tf>);
        t_check("nothrow 构造", (std::is_nothrow_constructible_v<tf, int(*)(int, int), int, int>));
        t_check("成员版 nothrow 移动", std::is_nothrow_move_constructible_v<mf_t>);
    }

    return t_end("t_fun ");
}
