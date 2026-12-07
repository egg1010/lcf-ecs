// test_module_multi_block_bitmask.cpp - 模块功能测试: multi_block_bitmask
#include "test_common.hpp"
#include "include/part/multi_block_bitmask.hpp"

int main()
{
    t_begin("test_module_multi_block_bitmask — 模块功能测试: multi_block_bitmask");

    t_section(1, "设置与测试位");
    {
        multi_block_bitmask bm;
        bm.resize_entities(4);
        t_check("num_blocks >= 1", bm.num_blocks() >= 1);

        bm.set_bit(0, 0, 3);
        t_check("test_bit 命中", bm.test_bit(0, 0, 3));
        t_check("未设位为 0", !bm.test_bit(0, 0, 2));
        t_check("get_block 位值", bm.get_block(0, 0) == (1ULL << 3));

        bm.clear_bit(0, 0, 3);
        t_check("clear_bit 生效", !bm.test_bit(0, 0, 3));
    }

    t_section(2, "遍历置位");
    {
        multi_block_bitmask bm;
        bm.resize_entities(4);
        bm.set_bit(1, 0, 1);
        bm.set_bit(1, 0, 5);
        bm.set_bit(1, 0, 9);

        uint32_t cnt = 0;
        bm.for_each_set_bit(1, [&cnt](uint32_t, uint32_t) { ++cnt; });
        t_check("for_each_set_bit 计数", cnt == 3);

        uint32_t slots = 0;
        bm.for_each_set_slot([&slots](uint32_t) { ++slots; });
        t_check("for_each_set_slot 计数", slots == 1);
    }

    t_section(3, "批量置位/清位");
    {
        multi_block_bitmask bm;
        bm.resize_entities(4);
        uint32_t offs[] = {2, 4, 6};
        bm.set_bits_at(2, 0, std::span<const uint32_t>(offs, 3));
        t_check("set_bits_at 位 2", bm.test_bit(2, 0, 2));
        t_check("set_bits_at 位 6", bm.test_bit(2, 0, 6));

        bm.clear_bits_at(2, 0, std::span<const uint32_t>(offs, 3));
        t_check("clear_bits_at 生效", !bm.test_bit(2, 0, 2) && !bm.test_bit(2, 0, 6));
    }

    t_section(4, "clear_entity 与 clear");
    {
        multi_block_bitmask bm;
        bm.resize_entities(4);
        bm.set_bit(3, 0, 1);
        bm.set_bit(3, 0, 2);
        bm.clear_entity(3);
        t_check("clear_entity 清空 slot", !bm.test_bit(3, 0, 1) && bm.get_block(3, 0) == 0);

        bm.set_bit(0, 0, 7);
        bm.clear();
        t_check("clear 全部清空", !bm.test_bit(0, 0, 7));
    }

    t_section(5, "contains_all 与 swap");
    {
        multi_block_bitmask a;
        multi_block_bitmask b;
        a.resize_entities(2);
        b.resize_entities(2);
        a.set_bit(0, 0, 1);
        a.set_bit(0, 0, 2);
        b.set_bit(0, 0, 1);
        t_check("a contains_all b", a.contains_all(b));
        b.set_bit(0, 0, 5);
        t_check("b 多出位后不包含", !a.contains_all(b));

        multi_block_bitmask c;
        c.resize_entities(2);
        c.swap(a);
        t_check("swap 交换内容", c.test_bit(0, 0, 2));
    }

    t_section(6, "block_count_for_bits");
    {
        t_check("64 位 → 1 块", multi_block_bitmask::block_count_for_bits(64) == 1);
        t_check("65 位 → 2 块", multi_block_bitmask::block_count_for_bits(65) == 2);
    }

    t_section(7, "assign_slot 短输入边界");
    {
        multi_block_bitmask bm;
        bm.resize_entities(2);
        bm.reserve_blocks(4);
        uint64_t data[] = {1ULL << 1, 1ULL << 2};
        bm.assign_slot(1, std::span<const uint64_t>(data, 2));
        t_check("短输入写入 block 0", bm.get_block(1, 0) == (1ULL << 1));
        t_check("短输入写入 block 1", bm.get_block(1, 1) == (1ULL << 2));
        t_check("短输入未覆盖其余块", bm.get_block(1, 2) == 0 && bm.get_block(1, 3) == 0);
        uint64_t check[] = {0, 0, 0, 0};
        bm.copy_slot_to(1, std::span<uint64_t>(check, 4));
        t_check("短输入不越界且其余块清零", check[0] == (1ULL << 1)
            && check[1] == (1ULL << 2) && check[2] == 0 && check[3] == 0);
    }

    t_section(8, "bit_offset >= 64 拒绝 (B1)");
    {
        multi_block_bitmask bm;
        bm.resize_entities(2);
        bm.reserve_blocks(2);
        bm.set_bit(0, 0, 7);
        bm.set_bit(0, 0, 64);
        bm.set_bit(0, 1, 64);
        t_check("set_bit offset=64 拒绝", bm.get_block(0, 0) == (1ULL << 7) && bm.get_block(0, 1) == 0);
        bm.set_bit(0, 0, 3);
        bm.clear_bit(0, 0, 64);
        t_check("clear_bit offset=64 拒绝", bm.test_bit(0, 0, 3));
        t_check("test_bit offset=64 为 false", !bm.test_bit(0, 0, 64) && !bm.test_bit(0, 0, 128));
        bm.set_bit(0, 0, 63);
        t_check("offset=63 仍合法", bm.test_bit(0, 0, 63));
        uint32_t offs[] = {2, 64, 5};
        bm.set_bits_at(1, 0, std::span<const uint32_t>(offs, 3));
        t_check("set_bits_at 跳过 >=64", bm.get_block(1, 0) == ((1ULL << 2) | (1ULL << 5)));
        bm.toggle_bits_at(1, 0, std::span<const uint32_t>(offs, 3));
        t_check("toggle_bits_at 跳过 >=64", bm.get_block(1, 0) == 0);
        bm.set_bits_at(1, 0, std::span<const uint32_t>(offs, 3));
        bm.clear_bits_at(1, 0, std::span<const uint32_t>(offs, 3));
        t_check("clear_bits_at 跳过 >=64", bm.get_block(1, 0) == 0);
    }

    t_section(9, "find_next_set after_offset 边界 (B2)");
    {
        multi_block_bitmask bm;
        bm.resize_entities(1);
        bm.reserve_blocks(2);
        bm.set_bit(0, 0, 10);
        bm.set_bit(0, 0, 63);
        bm.set_bit(0, 1, 7);
        uint32_t ob = 0;
        uint32_t oo = 0;
        t_check("after=62 找到 63", bm.find_next_set(0, 0, 62, ob, oo) && ob == 0 && oo == 63);
        t_check("after=63 进入 overflow", bm.find_next_set(0, 0, 63, ob, oo) && ob == 1 && oo == 7);
        t_check("after=64 从头开始", bm.find_next_set(0, 0, 64, ob, oo) && ob == 0 && oo == 10);
        t_check("UINT32_MAX 从头开始", bm.find_next_set(0, 0, UINT32_MAX, ob, oo) && ob == 0 && oo == 10);
        bm.reserve_blocks(3);
        bm.set_bit(0, 2, 1);
        t_check("overflow after=63 进入下一块", bm.find_next_set(0, 1, 63, ob, oo) && ob == 2 && oo == 1);
        multi_block_bitmask bm2;
        bm2.resize_entities(1);
        bm2.set_bit(0, 0, 63);
        t_check("after=63 无 overflow 无结果", !bm2.find_next_set(0, 0, 63, ob, oo));
    }

    t_section(10, "and_with 越界 overflow 槽清零 (B3)");
    {
        multi_block_bitmask a;
        multi_block_bitmask b;
        a.resize_entities(4);
        b.resize_entities(2);
        a.reserve_blocks(2);
        b.reserve_blocks(2);
        a.set_bit(3, 0, 0);
        a.set_bit(3, 1, 7);
        a.set_bit(1, 1, 5);
        b.set_bit(1, 1, 5);
        a.and_with(b);
        t_check("slot>=common inline 清零", a.get_block(3, 0) == 0);
        t_check("slot>=common overflow 清零", a.get_block(3, 1) == 0);
        t_check("共同槽 overflow 交集保留", a.get_block(1, 1) == (1ULL << 5));
        multi_block_bitmask c;
        c.resize_entities(2);
        a.set_bit(0, 1, 3);
        a.and_with(c);
        t_check("对端无 overflow 清零", a.get_block(0, 1) == 0);
        multi_block_bitmask d;
        multi_block_bitmask e;
        d.resize_entities(2);
        e.resize_entities(2);
        d.reserve_blocks(2);
        e.reserve_blocks(3);
        e.set_bit(0, 1, 1);
        e.set_bit(0, 2, 2);
        d.set_bit(0, 1, 1);
        e.and_with(d);
        t_check("超出对端的 overflow 块清零", e.get_block(0, 1) == (1ULL << 1) && e.get_block(0, 2) == 0);
    }

    t_section(11, "block_count_for_bits 极大值不回绕 (B4)");
    {
        constexpr size_t mx = static_cast<size_t>(-1);
        t_check("0 位 → 0 块", multi_block_bitmask::block_count_for_bits(0) == 0);
        t_check("64 倍数精确", multi_block_bitmask::block_count_for_bits(64ULL * 0xFFFFFFFFULL) == 0xFFFFFFFFu);
        // SIZE_MAX/64+1 = 2^62, uint32 截断为 0; 契约按无回绕商式取值
        t_check("SIZE_MAX 商式截断", multi_block_bitmask::block_count_for_bits(mx) == static_cast<uint32_t>(mx / 64 + 1));
        t_check("SIZE_MAX-63 商式", multi_block_bitmask::block_count_for_bits(mx - 63) == 0xFFFFFFFFu);
    }

    return t_end("multi_block_bitmask ");
}
