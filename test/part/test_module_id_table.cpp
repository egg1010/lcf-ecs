// test_module_id_table.cpp - 模块功能测试: 稠密 id 表
#include "test_common.hpp"
#include "include/part/id_table.hpp"

#include <cstdint>
#include <climits>
#include <cstring>
#if defined(_WIN32)
#include <process.h>
#endif

namespace
{
int g_err_hook_hits = 0;
void count_err_hook(const operating_message&, const om_error_site&, void*) noexcept
{
    ++g_err_hook_hits;
}
}

namespace
{
struct entry
{
    int id{0};
    int value{0};
};
} // namespace

int main(int argc, char** argv)
{
#if defined(_WIN32)
    // 子进程模式: 触发 at 越界上报并返回兜底, 预期退出码 0
    if (argc > 1 && std::strcmp(argv[1], "trap-at") == 0)
    {
        id_table<entry> table;
        (void)table.ensure(1, entry{1, 1});
        const entry& e = table.at(999);
        std::printf("%d\n", e.value);
        return 0;
    }
#else
    (void)argc;
    (void)argv;
#endif
    t_begin("test_module_id_table — 模块功能测试: id_table");

    t_section(1, "插入与查找");
    {
        id_table<entry> table;
        t_check("初始为空", table.empty() && table.size() == 0);
        t_check("插入返回新建", table.ensure(3, entry{3, 30}));
        const entry* found = table.find(3);
        t_check("按 id 找到", found != nullptr && found->value == 30);
        t_check("未注册 id 为空", table.find(4) == nullptr);
        t_check("负 id 拒绝", !table.ensure(-1, entry{-1, 0}));
        t_check("负 id 查找为空", table.find(-1) == nullptr);
    }

    t_section(2, "更新");
    {
        id_table<entry> table;
        (void)table.ensure(1, entry{1, 10});
        t_check("重复 id 返回更新", !table.ensure(1, entry{1, 11}));
        t_check("值已更新", table.find(1)->value == 11);
        t_check("条目数不变", table.size() == 1);
    }

    t_section(3, "稀疏 id");
    {
        id_table<entry> table;
        (void)table.ensure(1000, entry{1000, 1});
        t_check("大 id 可插入", table.find(1000) != nullptr);
        t_check("小 id 仍为空", table.find(999) == nullptr);
        t_check("索引映射正确", table.index_of(1000) == 0);
    }

    t_section(4, "遍历");
    {
        id_table<entry> table;
        (void)table.ensure(2, entry{2, 20});
        (void)table.ensure(5, entry{5, 50});
        int sum = 0;
        int count = 0;
        table.for_each([&sum, &count](int id, const entry& e) noexcept
        {
            ++count;
            sum += id + e.value;
        });
        t_check("遍历条目数", count == 2);
        t_check("遍历内容正确", sum == 2 + 20 + 5 + 50);
        t_check("按索引取 id", table.id_at(0) == 2 && table.id_at(1) == 5);
        t_check("按索引取值", table.at(1).value == 50);
    }

    t_section(5, "清空");
    {
        id_table<entry> table;
        (void)table.ensure(7, entry{7, 70});
        table.clear();
        t_check("清空后为空", table.empty());
        t_check("清空后查找为空", table.find(7) == nullptr);
        t_check("清空后可重新插入", table.ensure(7, entry{7, 71}));
    }

    t_section(6, "set_max_id 上限拒绝");
    {
        id_table<entry> table;
        table.set_max_id(100);
        t_check("max_id 可读", table.max_id() == 100);
        t_check("id==上限 拒绝", !table.ensure(100, entry{100, 1}));
        t_check("巨大 id 拒绝", !table.ensure(50000000, entry{1, 1}));
        t_check("拒绝不增长索引", table.index_of(99) == -1 && table.size() == 0);
        t_check("上限内 id 可插", table.ensure(99, entry{99, 99}));
        t_check("小 id 仍可插", table.ensure(0, entry{0, 0}));
        id_table<entry> big;
        t_check("默认上限 INT_MAX", big.max_id() == static_cast<size_t>(INT_MAX));
        t_check("INT_MAX id 拒绝", !big.ensure(INT_MAX, entry{1, 1}));
        t_check("拒绝后表为空", big.empty());
    }

    t_section(7, "at 越界上报并返回兜底 (不终止, B6)");
    {
#if defined(_WIN32)
        char self[MAX_PATH] = {0};
        (void)GetModuleFileNameA(nullptr, self, MAX_PATH);
        const std::intptr_t rc = _spawnl(_P_WAIT, self, self, "trap-at", nullptr);
        t_check("at 越界子进程安全退出码 0", rc == 0);
#endif
        id_table<entry> table;
        (void)table.ensure(1, entry{1, 10});
        const auto prev_hook = ::get_om_error_hook();
        g_err_hook_hits = 0;
        ::set_om_error_hook(&count_err_hook, nullptr);
        const int ov = table.at(999).value;
        ::set_om_error_hook(prev_hook, nullptr);
        t_check("at 越界不终止且返回兜底 0", ov == 0);
        t_check("at 越界触发上报钩子", g_err_hook_hits >= 1);
        t_check("界内 at 正常", table.at(0).value == 10);
    }

    return t_end("test_module_id_table");
}
