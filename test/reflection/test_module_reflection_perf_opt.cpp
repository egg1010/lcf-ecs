#include "test_common.hpp"
#include "reflection/manager.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

// P0-1..P2-1 性能优化专项功能回归测试: 覆盖缓存失效粒度、重载链保序、16B 桶哈希与页式驻留池、直写与直调

namespace
{

struct po_base_a
{
    int ax = 1;
    int a_extra = 10;
};

struct po_base_b : po_base_a
{
    int bx = 2;
};

struct po_derived : po_base_b
{
    int cx = 3;
};

struct po_unrelated
{
    int u1 = 4;
    int u2 = 5;
};

struct po_left
{
    int lx = 7;
};

struct po_right
{
    int rx = 8;
};

struct po_multi : po_left, po_right
{
    int mx = 9;
};

struct po_acc_cls
{
    unsigned bit_field = 0;
};

void acc_read_bit(const void* obj, void* dst) noexcept
{
    const auto* self = static_cast<const po_acc_cls*>(obj);
    *static_cast<unsigned*>(dst) = (self->bit_field & 0x7u);
}

void acc_write_bit(void* obj, const void* src) noexcept
{
    auto* self = static_cast<po_acc_cls*>(obj);
    const unsigned v = *static_cast<const unsigned*>(src) & 0x7u;
    self->bit_field = (self->bit_field & ~0x7u) | v;
}

template<int I>
struct po_tag
{
    int v = 0;
};

struct po_over_many
{
    template<int I>
    int f(po_tag<I> t) noexcept
    {
        return I * 1000 + t.v;
    }
};

template<int I, int N>
void register_many_overloads(reflect::manager& m)
{
    if constexpr (I < N)
    {
        (void)m.add_method<&po_over_many::f<I>>("huge");
        register_many_overloads<I + 1, N>(m);
    }
}

struct po_sa
{
    int x = 0;
    int y = 0;
};

struct po_sb
{
    int x = 0;
};

struct po_bulk
{
    int v = 0;
};

struct po_pod3
{
    int a;
    double b;
    int c;
};

struct po_ret_cls
{
    int iv = 77;
    double dv = 3.5;
    int& ref_get() noexcept { return iv; }
    po_pod3 pod_get() noexcept { return po_pod3{iv, dv, 5}; }
    int plain_get() const noexcept { return iv + 1; }
};

// 用名池顺序固定 hash 地址稳定性 (栈/静态池)
char g_hash_names[20000][16];

} // namespace

int main()
{
    t_begin("反射性能优化 P0-P2 专项功能回归");

    t_section(1, "name_index 16B 桶 tombstone 复用与预留免扩容");
    {
        std::string_view views[20000];
        for (int i = 0; i < 20000; ++i)
        {
            const int n = std::snprintf(g_hash_names[i], sizeof(g_hash_names[i]), "k_%05d", i);
            views[i] = std::string_view(g_hash_names[i], static_cast<size_t>(n));
        }

        reflect::detail::name_index ni;
        t_check("reserve(50000) 预留成功且容量充足", ni.reserve(50000) && ni.capacity() >= 50000);
        const size_t cap_reserved = ni.capacity();
        bool all_bound = true;
        for (int i = 0; i < 20000; ++i)
        {
            if (!ni.bind(views[i], i + 1)) { all_bound = false; break; }
        }
        t_check("预留容量内连续 bind 20000 项全部成功", all_bound && ni.size() == 20000);
        t_check("预留容量内未触发任何扩容 (capacity 不变)", ni.capacity() == cap_reserved);

        bool all_resolve = true;
        for (int i = 0; i < 20000; ++i)
        {
            if (ni.resolve(views[i]) != i + 1) { all_resolve = false; break; }
        }
        t_check("20000 项哈希精确解析无错配", all_resolve);

        for (int i = 0; i < 20000; i += 3)
        {
            (void)ni.unbind(views[i]);
        }
        t_check("删除 1/3 后 size 精确且 tombstone 不计入 size", ni.size() == 20000 - (20000 / 3 + 1));
        t_check("tombstone 后已删名字查询返回未命中", ni.resolve(views[0]) == -1 && ni.resolve(views[3]) == -1);
        t_check("tombstone 未删项解析不受相邻墓碑干扰", ni.resolve(views[1]) == 2 && ni.resolve(views[4]) == 5);

        // 新名字复用 tombstone 槽位
        static char refill_pool[2000][20];
        std::string_view refill_sv[2000];
        bool refill_ok = true;
        for (int i = 0; i < 2000; ++i)
        {
            const int n = std::snprintf(refill_pool[i], sizeof(refill_pool[i]), "ref_%06d", i);
            refill_sv[i] = std::string_view(refill_pool[i], static_cast<size_t>(n));
            if (!ni.bind(refill_sv[i], 50000 + i)) { refill_ok = false; }
        }
        t_check("新名绑定复用墓碑槽成功", refill_ok);
        bool refill_resolve_ok = true;
        for (int i = 0; i < 2000; ++i)
        {
            if (ni.resolve(refill_sv[i]) != 50000 + i) { refill_resolve_ok = false; break; }
        }
        t_check("复用墓碑的新名解析值精确", refill_resolve_ok);

        t_check("同名同 id 幂等 bind 成功", ni.bind(views[1], 2));
        t_check("同名异 id 冲突 bind 返回 false", !ni.bind(views[1], 9999) && ni.resolve(views[1]) == 2);

        t_check("rebind 到新名成功且旧名失效新名命中",
                ni.rebind(views[1], std::string_view("renamed_k1"), 777)
                && ni.resolve(views[1]) == -1 && ni.resolve(std::string_view("renamed_k1")) == 777);
        t_check("rebind 到已占用名失败且原名保留",
                !ni.rebind(views[4], std::string_view("renamed_k1"), 888)
                && ni.resolve(views[4]) == 5 && ni.resolve(std::string_view("renamed_k1")) == 777);

        ni.clear_keep_capacity();
        t_check("clear_keep_capacity 清空 size 且保留桶容量",
                ni.empty() && ni.size() == 0 && ni.capacity() == cap_reserved);
        t_check("clear_keep_capacity 后旧名全部不可查且可重新绑定",
                ni.resolve(std::string_view("renamed_k1")) == -1 && ni.bind(views[1], 42) && ni.resolve(views[1]) == 42);

        static char long_name_buf[65536];
        std::memset(long_name_buf, 'a', sizeof(long_name_buf));
        long_name_buf[65534] = '\0';
        reflect::detail::name_index long_ni;
        t_check("65534 字节长名可正常绑定与解析",
                long_ni.bind(std::string_view(long_name_buf, 65534), 9)
                && long_ni.resolve(std::string_view(long_name_buf, 65534)) == 9);
        t_check("65535 字节及以上超限长度名安全拒绝不越界", !long_ni.bind(std::string_view(long_name_buf, 65535), 10));
    }

    t_section(2, "本地版本号驱动扁平缓存按类型精确失效");
    {
        reflect::manager m;
        m.add_type<po_base_a>();
        m.add_type<po_base_b>();
        m.add_type<po_derived>();
        m.add_type<po_unrelated>();
        t_check("继承链注册成功",
                m.add_base<po_base_b, po_base_a>().ok() && m.add_base<po_derived, po_base_b>().ok());
        m.add_field<po_base_a>("ax", &po_base_a::ax);
        m.add_field<po_base_b>("bx", &po_base_b::bx);
        m.add_field<po_derived>("cx", &po_derived::cx);
        m.add_field<po_unrelated>("u1", &po_unrelated::u1);
        m.add_field<po_unrelated>("u2", &po_unrelated::u2);

        po_derived d;
        reflect::query_view qd = m.get<po_derived>();
        reflect::resolved_field rf_ax = qd.find_field("ax");
        t_check("派生视图初始找到基类字段 ax", rf_ax.valid() && rf_ax.address(&d) == &d.ax);

        const uint64_t epoch_before = qd.meta()->flat_built_epoch;
        t_check("扁平缓存已建立非零版本", epoch_before != 0);

        // 反复修改无关类型的元数据 (改字段/加字段/删字段), 派生类型缓存版本不应失效
        (void)m.rename_field<po_unrelated>("u2", "u2_renamed");
        (void)m.add_field<po_base_b>("bx", &po_base_b::bx); // 故意同名重复注册失败, 不产生无关变更
        m.add_type<po_sa>();
        m.add_field<po_sa>("x", &po_sa::x);
        const uint64_t epoch_after_unrelated = qd.meta()->flat_built_epoch;
        t_check("无关类型增改后本派生类型扁平缓存版本保持不变", epoch_after_unrelated == epoch_before);

        // 给基类 A 添加新字段, 派生 D 的扁平缓存应立即失效并看到新字段
        t_check("基类 A 追加字段成功", m.add_field<po_base_a>("a_extra", &po_base_a::a_extra).ok());
        reflect::resolved_field rf_extra = qd.find_field("a_extra");
        t_check("基类加字段后派生视图立即查到新基类字段",
                rf_extra.valid() && rf_extra.address(&d) == &d.a_extra && *static_cast<int*>(rf_extra.address(&d)) == 10);
        t_check("基类变更正确触发派生类型扁平缓存重建", qd.meta()->flat_built_epoch != epoch_before);

        // 本类字段改名与删除也立即反映
        t_check("派生本类字段改名后立即可查", m.rename_field<po_derived>("cx", "cx_new").ok()
                && qd.find_field("cx_new").valid() && !qd.find_field("cx").valid());
        t_check("删除基类字段后派生视图同步不可见", m.remove_field<po_base_a>("a_extra").ok() && !qd.find_field("a_extra").valid());
    }

    t_section(3, "扁平字段寻址一致性与访问器地址契约");
    {
        reflect::manager m;
        m.add_type<po_left>();
        m.add_type<po_right>();
        m.add_type<po_multi>();
        t_check("多继承基类偏移注册", m.add_base<po_multi, po_left>().ok() && m.add_base<po_multi, po_right>().ok());
        m.add_field<po_left>("lx", &po_left::lx);
        m.add_field<po_right>("rx", &po_right::rx);
        m.add_field<po_multi>("mx", &po_multi::mx);

        po_multi obj;
        reflect::query_view q = m.get<po_multi>();
        reflect::resolved_field rf = q.find_field("rx");
        t_check("find_field 多继承 rx 地址精确指向真实成员", rf.valid() && rf.address(&obj) == &obj.rx);
        t_check("get_ptr 与 try_get_by_name 与真实成员地址一致",
                q.get_ptr(&obj, "rx") == &obj.rx && q.try_get_by_name<int>(&obj, "rx") == &obj.rx);
        t_check("get_by_name 引用读写直达正确成员",
                q.get_by_name<int>(&obj, "rx") == 8 && (q.get_by_name<int>(&obj, "rx") = 88, obj.rx == 88));

        // 访问器字段: get_ptr/try_get_by_name/address 返回空, read_field/write_field 正常
        m.add_type<po_acc_cls>();
        t_check("访问器字段注册成功", m.add_field_accessor<po_acc_cls>("bits", type_id::get_type_id<unsigned>(),
                                                                       &acc_read_bit, &acc_write_bit).ok());
        po_acc_cls ac;
        ac.bit_field = 5;
        reflect::query_view qa = m.get<po_acc_cls>();
        unsigned v = 0;
        t_check("访问器字段 read_field 正确读出", qa.read_field(&ac, "bits", v).ok() && v == 5);
        t_check("访问器字段 write_field 正确写入", qa.write_field(&ac, "bits", 3u).ok() && (ac.bit_field & 7u) == 3u);
        t_check("访问器字段 get_ptr 与 try_get_by_name 均返回 nullptr",
                qa.get_ptr(&ac, "bits") == nullptr && qa.try_get_by_name<unsigned>(&ac, "bits") == nullptr);
        reflect::resolved_field rf_acc = qa.find_field("bits");
        t_check("访问器字段 find_field meta 有效但 address 为 nullptr",
                rf_acc.valid() && rf_acc.address(&ac) == nullptr);
    }

    t_section(4, "同名重载链保序 O(1) 尾插与删除重建一致性");
    {
        constexpr int N_OVER = 200;
        reflect::manager m;
        m.add_type<po_over_many>();
        register_many_overloads<0, N_OVER>(m);

        reflect::query_view q = m.get<po_over_many>();
        t_check("200 个同名重载全部注册成功且同名索引归并为一个链头",
                q.method_count() == N_OVER && q.meta()->method_names.size() == 1);

        po_over_many obj;
        auto r_last = q.try_invoke<int>(&obj, "huge", po_tag<N_OVER - 1>{7});
        auto r_mid = q.try_invoke<int>(&obj, "huge", po_tag<99>{3});
        auto r_first = q.try_invoke<int>(&obj, "huge", po_tag<0>{1});
        t_check("按精确参数类型命中链末/中/首重载",
                r_last.has_value() && *r_last == (N_OVER - 1) * 1000 + 7
                && r_mid.has_value() && *r_mid == 99 * 1000 + 3
                && r_first.has_value() && *r_first == 1);

        // 首重载 method_by_name 返回第一个注册的同名人
        const reflect::method_meta* first_mm = q.method_by_name("huge");
        t_check("method_by_name 对同名重载返回首个注册项",
                first_mm != nullptr && first_mm->arg_count == 1
                && first_mm->arg_type_ids != nullptr && first_mm->arg_type_ids[0] == type_id::get_type_id<po_tag<0>>());

        // 沿 next_same_name 链走一遍, 应恰好访问 200 项、下标严格递增且无环
        size_t chain_len = 0;
        int prev_idx = -1;
        bool strictly_inc = true;
        int pos1 = q.meta()->method_names.resolve(std::string_view("huge"));
        int cur = (pos1 > 0) ? pos1 - 1 : -1;
        while (cur >= 0 && chain_len <= q.method_count())
        {
            if (cur <= prev_idx) { strictly_inc = false; break; }
            prev_idx = cur;
            ++chain_len;
            cur = q.meta()->methods[static_cast<size_t>(cur)].next_same_name;
        }
        t_check("同名链下标严格递增无环且包含全部 200 项", strictly_inc && chain_len == N_OVER);

        // 删除首重载后链保持保序, 首项自动变为下一个重载
        t_check("按模板句柄删除首重载成功", m.remove_method<&po_over_many::f<0>>("huge").ok());
        const reflect::method_meta* new_first = q.method_by_name("huge");
        t_check("删除首重载后 method_by_name 顺延为下一注册重载",
                new_first != nullptr && new_first->arg_type_ids != nullptr
                && new_first->arg_type_ids[0] == type_id::get_type_id<po_tag<1>>());
        auto r_deleted = q.try_invoke<int>(&obj, "huge", po_tag<0>{1});
        auto r_after_del = q.try_invoke<int>(&obj, "huge", po_tag<150>{2});
        t_check("删除重载不再可调, 其余重载调用不受影响",
                !r_deleted.has_value() && r_after_del.has_value() && *r_after_del == 150002);

        // 连续删除多个不同位置重载触发 rebuild_method_index 后检查链完整性
        m.remove_method<&po_over_many::f<50>>("huge");
        m.remove_method<&po_over_many::f<120>>("huge");
        m.remove_method<&po_over_many::f<199>>("huge");
        const reflect::type_meta* meta = q.meta();
        pos1 = meta->method_names.resolve(std::string_view("huge"));
        cur = (pos1 > 0) ? pos1 - 1 : -1;
        chain_len = 0;
        strictly_inc = true;
        prev_idx = -1;
        while (cur >= 0 && chain_len <= q.method_count())
        {
            if (cur <= prev_idx) { strictly_inc = false; break; }
            prev_idx = cur;
            ++chain_len;
            cur = meta->methods[static_cast<size_t>(cur)].next_same_name;
        }
        t_check("多次删除重建索引后同名链无环、严格递增、长度精确",
                strictly_inc && chain_len == q.method_count());
    }

    t_section(5, "字符串页式池跨类型驻留共享与指针生命周期");
    {
        reflect::manager m;
        m.add_type<po_sa>();
        m.add_type<po_sb>();
        t_check("两个类型注册同名字段成功",
                m.add_field<po_sa>("shared_long_field_name", &po_sa::x).ok()
                && m.add_field<po_sb>("shared_long_field_name", &po_sb::x).ok());

        const char* p1 = m.field<po_sa>("shared_long_field_name")->name;
        const char* p2 = m.field<po_sb>("shared_long_field_name")->name;
        t_check("跨类型相同字段名共享同一驻留字符串指针", p1 != nullptr && p1 == p2);

        // 超长字段名跨页分配 (3000 字节) 正确驻留与检索
        std::string huge_name(3000, 'z');
        t_check("跨页超长字段名注册成功", m.add_field_raw<po_sa>(huge_name.c_str(), 4, type_id::get_type_id<int>(), 4, true).ok());
        t_check("跨页超长字段名按名查询命中",
                m.field<po_sa>(huge_name.c_str()) != nullptr && m.field<po_sa>(huge_name.c_str())->name != nullptr
                && std::strcmp(m.field<po_sa>(huge_name.c_str())->name, huge_name.c_str()) == 0);

        // 改名往返后原驻留字符串地址依然有效并被复用
        t_check("字段改名再改回原字符串成功",
                m.rename_field<po_sa>("shared_long_field_name", "temp_other_name").ok()
                && m.rename_field<po_sa>("temp_other_name", "shared_long_field_name").ok());
        const char* p_back = m.field<po_sa>("shared_long_field_name")->name;
        t_check("改回原名复用原驻留指针且原指针未悬空虚置", p_back == p1 && std::strcmp(p1, "shared_long_field_name") == 0);
    }

    t_section(6, "批量预留容量与句柄直调直写正确性");
    {
        reflect::manager m;
        m.add_type<po_bulk>();
        m.add_type<po_ret_cls>();
        t_check("reserve_fields 预分配不改变当前字段数",
                m.reserve_fields<po_bulk>(30000).ok() && m.get<po_bulk>().field_count() == 0);
        size_t added = 0;
        dense<std::string> name_storage;
        name_storage.increase_capacity(20000);
        for (size_t i = 0; i < 20000; ++i)
        {
            name_storage.emplace_back("bf_" + std::to_string(i));
            const std::string& nm = name_storage[i];
            if (m.add_field_raw<po_bulk>(nm.c_str(), static_cast<size_t>(i % 64) * 4, type_id::get_type_id<int>(), 4, true).ok())
            {
                ++added;
            }
        }
        t_check("预留后批量注册 20000 字段全部成功",
                added == 20000 && m.get<po_bulk>().field_count() == 20000);

        t_check("reserve_methods 预分配成功且不改方法数",
                m.reserve_methods<po_bulk>(1000).ok() && m.get<po_bulk>().method_count() == 0);
        m.freeze();
        const operating_message fro = m.reserve_fields<po_bulk>(100);
        t_check("冻结后调用 reserve_fields 返回 reflect_frozen",
                !fro && fro.code() == om_err_reflect_frozen.code);
        m.unfreeze();

        po_ret_cls obj;
        reflect::query_view q = m.get<po_ret_cls>();
        t_check("注册测试返回方法成功",
                m.add_method("plain_get", &po_ret_cls::plain_get).ok()
                && m.add_method("ref_get", &po_ret_cls::ref_get).ok()
                && m.add_method("pod_get", &po_ret_cls::pod_get).ok());

        int out_plain = 0;
        t_check("invoke_method_into 直接句柄直写 int 返回值正确",
                q.invoke_method_into<int>(out_plain, &obj, q.method_by_name("plain_get")).ok() && out_plain == 78);

        int out_ref = 0;
        t_check("invoke_method_into 对 int& 引用返回方法拷贝值到 out 正确",
                q.invoke_method_into<int>(out_ref, &obj, q.method_by_name("ref_get")).ok() && out_ref == 77);

        po_pod3 out_pod{0, 0.0, 0};
        t_check("invoke_method_into 对平凡结构体返回值直写正确",
                q.invoke_method_into<po_pod3>(out_pod, &obj, q.method_by_name("pod_get")).ok()
                && out_pod.a == 77 && out_pod.b == 3.5 && out_pod.c == 5);
    }

    return t_end("反射性能优化 P0-P2 专项功能回归");
}
