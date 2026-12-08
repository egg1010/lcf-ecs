// test_module_entity_version.cpp - 功能测试: entity 版本回绕防护 (审查 C-2)
#include "test_common.hpp"
#include "include/ecs/entity/entity_manager.hpp"
#include <cstdint>
#include <limits>

int main()
{
    t_begin("test_module_entity_version — 功能测试: entity 版本回绕防护");

    constexpr uint32_t ver_max = std::numeric_limits<uint32_t>::max();

    t_section(1, "常规版本递增与陈旧句柄拒绝");
    {
        ecs::entity_manager em;
        ecs::entity e1 = em.get_entity();
        t_check("初始版本为 1", e1.version() == 1u);
        t_check("新句柄存活", em.is_entity_alive(e1));
        em.destroy_entity(e1);
        t_check("销毁后版本递增至 2", em.get_version_at(e1.index()) == 2u);
        t_check("旧句柄版本失配", !em.is_version_valid(e1));
        t_check("旧句柄判死", !em.is_entity_alive(e1));
        ecs::entity e2 = em.get_entity();
        t_check("同槽复用", e2.index() == e1.index());
        t_check("复用句柄携带新版本", e2.version() == 2u);
        t_check("新句柄存活", em.is_entity_alive(e2));
        t_check("旧句柄仍被拒绝", !em.is_entity_alive(e1));
    }

    t_section(2, "回绕跳 0 (UINT32_MAX -> 1)");
    {
        ecs::entity_manager em;
        ecs::entity e = em.get_entity();
        const uint32_t idx = e.index();
        em.set_version_at(idx, ver_max);
        ecs::entity e_max(idx, ver_max);
        t_check("近回绕句柄存活", em.is_entity_alive(e_max));
        em.destroy_entity(e_max);
        t_check("回绕跳 0 落在 1", em.get_version_at(idx) == 1u);
        t_check("回绕后存储版本非 0", em.get_version_at(idx) != 0u);
        ecs::entity e_new = em.get_entity();
        t_check("复用槽回到同一索引", e_new.index() == idx);
        t_check("发放版本非 0", e_new.version() != 0u);
        t_check("发放版本为 1", e_new.version() == 1u);
        t_check("新句柄存活", em.is_entity_alive(e_new));
        t_check("回绕前旧句柄版本失配", !em.is_version_valid(e_max));
        t_check("回绕前旧句柄判死", !em.is_entity_alive(e_max));
        t_check("版本 0 句柄永不匹配", !em.is_version_valid(ecs::entity(idx, 0u)));
    }

    t_section(3, "两步回绕 MAX-1 -> MAX -> 1");
    {
        ecs::entity_manager em;
        ecs::entity e = em.get_entity();
        const uint32_t idx = e.index();
        em.set_version_at(idx, ver_max - 1u);
        ecs::entity e1(idx, ver_max - 1u);
        em.destroy_entity(e1);
        t_check("MAX-1 递增至 MAX", em.get_version_at(idx) == ver_max);
        ecs::entity e2 = em.get_entity();
        t_check("MAX 版本正常发放", e2.version() == ver_max);
        em.destroy_entity(e2);
        t_check("MAX 再递增跳 0 至 1", em.get_version_at(idx) == 1u);
        ecs::entity e3 = em.get_entity();
        t_check("回绕后句柄存活", em.is_entity_alive(e3));
        t_check("MAX 旧句柄判死", !em.is_entity_alive(e2));
        t_check("MAX-1 旧句柄判死", !em.is_entity_alive(e1));
    }

    t_section(4, "反复回绕永不发放 0");
    {
        ecs::entity_manager em;
        ecs::entity e = em.get_entity();
        const uint32_t idx = e.index();
        bool never_zero = true;
        bool always_reusable = true;
        for (int round = 0; round < 8; ++round)
        {
            em.set_version_at(idx, ver_max);
            ecs::entity e_max(idx, ver_max);
            em.destroy_entity(e_max);
            if (em.get_version_at(idx) == 0u)
            {
                never_zero = false;
            }
            ecs::entity e_new = em.get_entity();
            if (e_new.version() == 0u || !em.is_entity_alive(e_new))
            {
                always_reusable = false;
            }
            em.destroy_entity(e_new);
        }
        t_check("8 轮回绕存储版本永不为 0", never_zero);
        t_check("每轮发放句柄非 0 且存活", always_reusable);
    }

    t_section(5, "set_version_at 归一化: 0 不落库");
    {
        ecs::entity_manager em;
        ecs::entity e = em.get_entity();
        const uint32_t idx = e.index();
        em.set_version_at(idx, 0u);
        t_check("置 0 归一化为 1", em.get_version_at(idx) == 1u);
        t_check("版本 0 句柄失配", !em.is_version_valid(ecs::entity(idx, 0u)));
        em.set_version_at(idx, 7u);
        t_check("非 0 置入原样保留", em.get_version_at(idx) == 7u);
        ecs::entity e7(idx, 7u);
        t_check("置入版本句柄存活", em.is_entity_alive(e7));
        em.destroy_entity(e7);
        t_check("置入后销毁正常递增", em.get_version_at(idx) == 8u);
    }

    t_section(6, "is_valid 语义保持不变");
    {
        t_check("默认实体无效", !ecs::entity().is_valid());
        t_check("idx0+ver0 无效", !ecs::entity(0u, 0u).is_valid());
        t_check("idx0+ver>0 有效", ecs::entity(0u, 1u).is_valid());
        t_check("idx>0+ver0 结构上有效", ecs::entity(5u, 0u).is_valid());
        ecs::entity_manager em;
        t_check("越界版本查询返回 0", em.get_version_at(999u) == 0u);
        t_check("越界句柄拒绝", !em.is_version_valid(ecs::entity(999u, 1u)));
    }

    t_section(7, "预分配路径版本非 0");
    {
        ecs::entity_manager em(4u);
        bool all_nonzero = true;
        for (int i = 0; i < 4; ++i)
        {
            ecs::entity e = em.get_entity();
            if (e.version() == 0u || !em.is_entity_alive(e))
            {
                all_nonzero = false;
            }
        }
        t_check("预分配发放版本非 0 且存活", all_nonzero);

        ecs::entity_manager em2;
        ecs::entity e = em2.get_entity();
        em2.set_version_at(e.index(), ver_max);
        ecs::entity e_max(e.index(), ver_max);
        em2.destroy_entity(e_max);
        em2.preallocate_entities(2);
        ecs::entity r1 = em2.get_entity();
        t_check("回绕后预分配复用版本一致",
                r1.index() == e.index() && r1.version() == em2.get_version_at(e.index())
                && r1.version() != 0u && em2.is_entity_alive(r1));
    }

    return t_end("entity_version ");
}
