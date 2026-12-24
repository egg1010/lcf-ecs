// test_module_list_memory_pool_debug.cpp - 诊断模式: list_memory_pool canary/leak 报告
#include "test_common.hpp"
#include "include/part/memory/list_memory_pool.hpp"

using memory::list_memory_pool;

int main()
{
    t_begin("test_module_list_memory_pool_debug — 诊断模式: list_memory_pool");

    list_memory_pool pool;
    t_check("默认 debug 关闭", !pool.debug_enabled());
    pool.set_debug_enabled(true);
    t_check("debug 可开启", pool.debug_enabled());

    void* p = pool.acquire(100);
    t_check("debug 分配非空", p != nullptr);
    t_check("debug 分配后 debug_validate 通过", pool.debug_validate());
    t_check("debug 泄漏计数为 1", pool.debug_leak_count() == 1);

    const std::size_t usable = pool.usable_size(p);
    t_check("usable > 0", usable > 0);
    reinterpret_cast<unsigned char*>(p)[usable - 1] ^= 0xFFu;
    t_check("canary 被改后 hard_delete 仍可返回", pool.hard_delete(p));
    t_check("canary 破坏被记录", pool.debug_bad_canary_count() == 1);
    t_check("释放后泄漏计数为 0", pool.debug_leak_count() == 0);

    pool.set_debug_enabled(false);
    void* q = pool.acquire(64);
    t_check("关闭 debug 后可正常分配", q != nullptr);
    t_check("关闭 debug 后 debug_validate 通过", pool.debug_validate());
    pool.hard_delete(q);

    // 隔离区：debug 模式下释放的块先进入 quarantine，不立即复用
    list_memory_pool qpool;
    qpool.set_debug_enabled(true);
    void* a = qpool.acquire_tagged(200, "tag-a");
    t_check("acquire_tagged 非空", a != nullptr);
    t_check("debug_tag_of 返回标签", qpool.debug_tag_of(a) != nullptr);
    t_check("debug_leak_tag_count 为 1", qpool.debug_leak_tag_count("tag-a") == 1);
    t_check("hard_delete 成功", qpool.hard_delete(a));
    t_check("quarantine 计数 1", qpool.debug_quarantine_size() == 1);
    t_check("释放后标签计数清 0", qpool.debug_leak_tag_count("tag-a") == 0);
    t_check("quarantine 后 debug_validate 通过", qpool.debug_validate());

    // 重复释放记入 debug_invalid_free_count
    const std::size_t invalid_before = qpool.debug_invalid_free_count();
    t_check("重复释放返回假", !qpool.hard_delete(a));
    t_check("无效释放计数增加", qpool.debug_invalid_free_count() == invalid_before + 1);

    // 隔离区容量有限：满后 flush 旧块回桶
    for (int i = 0; i < 40; ++i)
    {
        void* x = qpool.acquire(64);
        if (x != nullptr)
            qpool.hard_delete(x);
    }
    t_check("quarantine 不超过容量", qpool.debug_quarantine_size() <= 32);
    t_check("批量隔离后 debug_validate 通过", qpool.debug_validate());
    qpool.debug_flush_quarantine();
    t_check("flush 后 quarantine 为空", qpool.debug_quarantine_size() == 0);
    t_check("flush 后 debug_validate 通过", qpool.debug_validate());

    return t_end("list_memory_pool debug ");
}
