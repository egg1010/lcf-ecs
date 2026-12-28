#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "config/reflect_config.hpp"
#include "part/dense.hpp"
#include "part/stable_array.hpp"
#include "part/type/type_id.hpp"
#include "part/type/void_any.hpp"
#include "reflection/base/foundation.hpp"
#include "reflection/base/invoke.hpp"
#include "reflection/base/type_ops.hpp"

// meta.hpp - 字段 / 方法 / 类型 / 枚举元数据
// 命名空间: reflect
// 既有字段顺序保持不变, 新增字段一律追加在结构体尾部并带默认初始化器

namespace reflect {

class storage;
struct type_meta;

// 字段属性/注解
struct attr_entry
{
    uint64_t key_hash{0};   // FNV-1a(key)
    void_any value;         // 类型擦除值
};

// 字段标志
inline constexpr uint8_t field_flag_const = 1u << 0;
inline constexpr uint8_t field_flag_private = 1u << 1;
inline constexpr uint8_t field_flag_accessor = 1u << 2; // 字段走访问器读写 (热路径无需读冷块)

// 类型槽位状态
enum class type_state : uint8_t
{
    empty = 0,
    live = 1,
    retired = 2
};

// 字段访问器回调 (用于位域/引用成员/计算属性等无单一对象内偏移字段):
// read_fn(obj, dst_val): 把字段当前值拷入 dst_value (dst_value 指向 field 类型对象);
// write_fn(obj, src_val): 把 src_value 的值写入字段 (只读访问器可为 nullptr)。
using field_read_func = void (*)(const void* obj, void* dst_value) noexcept;
using field_write_func = void (*)(void* obj, const void* src_value) noexcept;

// 字段元数据
// 非数组字段 offset 相对所属类型子对象起点; 数组字段 type_id 为元素类型 id
struct field_cold_meta
{
    std::array<size_t, 4> extents{0, 0, 0, 0}; // 数组前 4 维长度
    dense<size_t> ext_extents{};                // 数组第 5 维起长度 (>4 维时非空)
    dense<attr_entry> attrs;                    // 字段属性列表 (默认空)
    field_read_func read_accessor{nullptr};     // 非空表示走访问器读值, get_ptr 不返回其地址
    field_write_func write_accessor{nullptr};   // 非空表示支持访问器写入; 为空且 read_accessor 非空表示只读
};

// 字段热元数据: 56B 平凡可复制 POD, 高频查询/寻址只读前部字段; 属性/维度/访问器存于所属 type_meta 的 stable_array 冷块池
struct field_meta
{
    const char* name{nullptr};          // 字段名 (storage 字符串池驻留, 生命周期随 storage)
    ptrdiff_t offset{0};                // 相对所属类型子对象起始的字节偏移 (accessor 字段不用 offset)
    size_t total_elements{0};           // 数组元素总数 (0=非数组)
    size_t element_stride{0};           // 元素字节步长
    field_cold_meta* cold{nullptr};     // 冷块指针 (冷池分块地址稳定; 仅数组/访问器/有属性字段按需分配)
    int type_id{-1};                    // 字段类型 id (数组时为元素类型 id)
    uint32_t array_rank{0};             // 数组维数 (0=非数组, >=1 为数组维数, 支持任意维数)
    uint8_t flags{0};                   // field_flag_* 位标志
    bool trivially_copyable{true};      // 字段(数组为元素)是否可平凡复制

    [[nodiscard]] bool is_const() const noexcept { return (flags & field_flag_const) != 0; }
    [[nodiscard]] bool is_private() const noexcept { return (flags & field_flag_private) != 0; }
    [[nodiscard]] bool has_accessor() const noexcept { return (flags & field_flag_accessor) != 0; }

    // 数组第 dim 维长度 (dim 从 0 起, 越界或非数组返回 0, 不上报)
    [[nodiscard]] size_t extent_at(size_t dim) const noexcept
    {
        if (dim >= array_rank) { return 0; }
        if (cold != nullptr)
        {
            if (dim < 4) { return cold->extents[dim]; }
            const size_t ei = dim - 4;
            return ei < cold->ext_extents.size() ? cold->ext_extents[ei] : 0;
        }
        return dim == 0 ? total_elements : 0;
    }

    // 属性列表 (无属性或未分配冷块时返回静态空列表)
    [[nodiscard]] const dense<attr_entry>& attrs() const noexcept
    {
        static const dense<attr_entry> empty_attrs{};
        return cold != nullptr ? cold->attrs : empty_attrs;
    }

    [[nodiscard]] field_read_func read_accessor() const noexcept { return cold != nullptr ? cold->read_accessor : nullptr; }
    [[nodiscard]] field_write_func write_accessor() const noexcept { return cold != nullptr ? cold->write_accessor : nullptr; }
};
static_assert(sizeof(field_meta) == 56, "field_meta must stay 56 bytes");
static_assert(std::is_trivially_copyable_v<field_meta>, "field_meta must be trivially copyable POD");

// 方法返回值类别 (method_meta::return_kind)
inline constexpr uint8_t method_return_void = 0;
inline constexpr uint8_t method_return_value = 1;
inline constexpr uint8_t method_return_ref = 2;

// 方法元数据
// invoker 约定: return_kind == method_return_ref 时向 result 写入返回对象地址 (一个 void* 大小的指针值)
struct method_meta
{
    const char* name{nullptr};          // 方法名
    invoker_func invoker{nullptr};      // 类型擦除调用器
    const int* arg_type_ids{nullptr};   // 参数类型 id 数组 (静态存储生命周期, nullptr=0 参数)
    std::array<std::byte, fn_storage_size> fn_storage{}; // 成员/静态函数指针副本

    int32_t next_same_name{-1};         // 同名重载链下一项下标 (-1=链尾)
    int return_type_id{-1};             // 返回类型 id (void = -1, 引用返回为被引用类型 id)
    int declaring_type_id{-1};          // 声明该方法所属类型的 type_id
    int vtable_offset{-1};              // 虚函数 vtable 偏移 (-1=非虚)
    uint32_t arg_count{0};              // 参数数量 (无 255 上限)

    uint8_t fn_size{0};                 // 指针副本字节数 (0=未存)
    uint8_t return_kind{method_return_void}; // method_return_* (void/值/引用)
    uint8_t ref_qual{0};                // 引用限定 (0=无, 1=&, 2=&&)
    bool is_const{false};               // const 方法
    bool is_static{false};              // 静态方法
    bool is_noexcept{false};            // noexcept 限定
    bool is_volatile{false};            // volatile 限定
    bool return_is_const{false};        // 引用返回指向的对象是否 const
};

// 构造/销毁函数指针
using construct_func = void* (*)(void* result_buf) noexcept; // result_buf=nullptr 时堆分配
using destruct_func = void (*)(void* obj) noexcept;

// 继承关系条目
struct base_offset_entry
{
    int base_type_id{-1};
    ptrdiff_t offset{0};                        // 派生类→基类指针调整量
    void* (*adjust_fn)(void*) noexcept{nullptr}; // 类型化调整 (优先于 offset, 支持虚继承/多继承)
};

// 类型转换条目 (ctx_fn 非空时调用 ctx_fn(src, dst, ctx), 否则调用 convert_fn)
struct convert_entry
{
    int target_type_id{-1};
    void (*convert_fn)(const void* src, void* dst) noexcept{nullptr};
    void (*ctx_fn)(const void* src, void* dst, void* ctx) noexcept{nullptr};
    void* ctx{nullptr};

    void invoke(const void* src, void* dst) const noexcept
    {
        if (ctx_fn != nullptr) { ctx_fn(src, dst, ctx); }
        else if (convert_fn != nullptr) { convert_fn(src, dst); }
    }
};

// 枚举值条目
struct enum_value_entry
{
    uint64_t value{0};          // 枚举值 (按 underlying type 存储)
    const char* name{nullptr};  // 枚举值名
    uint64_t name_hash{0};      // FNV-1a(name)
};

// 枚举元数据
struct enum_meta
{
    const char* name{nullptr};
    int underlying_type_id{-1};
    int type_id{-1};
    dense<enum_value_entry> values;
    bool registered{false};
};

namespace detail
{
    struct flat_base_step
    {
        ptrdiff_t offset{0};
        void* (*adjust)(void*) noexcept{nullptr};
    };

    struct flat_field_entry
{
    const field_meta* meta{nullptr};   // 字段元数据指针
    ptrdiff_t merged_offset{0};        // 合并后的字段偏移 (纯固定偏移链已并入)
    uint32_t step_start{0};            // 在 type_meta::flat_step_pool 中的起始下标
    uint32_t step_count{0};            // 非纯偏移链步进数 (0 表示纯固定偏移)
};
}

// 含基类解析后的字段定位项 (由 find_field 返回): 命中后寻址无需再次查基类表
struct resolved_field
{
    const field_meta* meta{nullptr};
    ptrdiff_t merged_offset{0};
    const detail::flat_base_step* steps{nullptr};
    size_t step_count{0};

    [[nodiscard]] bool valid() const noexcept { return meta != nullptr; }
    [[nodiscard]] explicit operator bool() const noexcept { return meta != nullptr; }

    [[nodiscard]] void* address(void* obj) const noexcept
    {
        if (meta == nullptr || obj == nullptr || meta->has_accessor()) { return nullptr; }
        char* p = static_cast<char*>(obj);
        if (steps != nullptr && step_count > 0)
        {
            for (size_t i = 0; i < step_count; ++i)
            {
                if (steps[i].adjust != nullptr) { p = static_cast<char*>(steps[i].adjust(p)); }
                else { p += steps[i].offset; }
                if (p == nullptr) { return nullptr; }
            }
        }
        return p + merged_offset;
    }

    [[nodiscard]] const void* address(const void* obj) const noexcept
    {
        return address(const_cast<void*>(obj));
    }
};

// 类型元数据
// 字段与方法存储按需增长, 元素地址稳定; 数量仅受可用内存约束
struct type_meta
{
    const char* name{nullptr};                          // 类型名
    uint8_t state{0};                                   // type_state
    size_t field_count{0};                              // 本类型直接声明的字段数
    size_t method_count{0};                             // 本类型直接声明的方法数 (含重载)
    size_t size{0};                                     // sizeof(T)
    size_t align{0};                                    // alignof(T)
    int type_id{-1};                                    // type_id::get_type_id<T>()

    stable_array<field_meta, 64> fields{};                  // 字段分块存储
    stable_array<method_meta, 32> methods{};                // 方法分块存储

    // 构造/销毁
    construct_func default_construct_{nullptr};
    destruct_func destruct_{nullptr};
    void (*free_heap_)(void*) noexcept{nullptr};        // 与 create() 匹配的释放 (含对齐)
    bool has_default_construct{false};

    // 继承关系
    dense<base_offset_entry> base_offsets;              // 直接基类
    dense<int> derived_type_ids;                        // 直接派生类

    // 类型转换
    dense<convert_entry> converters;

    // 容器特征
    const container_ops_table* container_ops{nullptr};

    // === 以下为扩展元数据 (不改动前部既有字段偏移语义) ===
    const storage* owner_storage{nullptr};
    uint64_t local_version{1};              // 所属 storage 实例 (用于基类子对象解析)
    mutable detail::name_index field_names{};          // 本类型字段名哈希索引: 值为 field_index + 1
    mutable detail::name_index method_names{};         // 本类型方法名哈希索引: 值为首个同名 method_index + 1
    mutable dense<int> method_chain_tails{};            // 以链首下标索引的重载链尾下标 (O(1) 保序尾插)

    // 继承展平后的按名 O(1) 字段索引缓存 (由 storage 代次号驱动按需懒重建; 不改动 fields/field_count 直接字段语义)
    mutable dense<detail::flat_field_entry> flat_entries{}; // 连续紧凑条目数组, size() == flat_entry_count
    mutable dense<detail::flat_base_step> flat_step_pool{}; // 非纯偏移链步进共享池 (扁平条目存偏移与数量)
    mutable size_t flat_entry_count{0};
    mutable detail::name_index flat_fields{};          // 名字 -> flat_entries 下标 + 1
    mutable uint64_t flat_built_epoch{0};
    stable_array<field_cold_meta> cold_fields{};    // 字段冷块分块池: 地址终身稳定, 仅递增追加不回收, 析构随 type_meta 自动销毁
};

namespace detail {

// 为字段取得或按需分配冷块 (仅在 fm.cold 为空时追加新槽位; 新槽位保证从未使用过, 默认状态干净)
[[nodiscard]] inline field_cold_meta* ensure_field_cold_meta(type_meta* m, field_meta& fm) noexcept
{
    if (m == nullptr) { return nullptr; }
    if (fm.cold != nullptr) { return fm.cold; }
    const size_t idx = m->cold_fields.size();
    if (!m->cold_fields.ensure(idx + 1)) { return nullptr; }
    field_cold_meta& c = m->cold_fields[idx];
    fm.cold = &c;
    return &c;
}

} // namespace detail;

namespace detail {

// 单份字段遍历骨架产出: 操作表 + 字段/元素基址 + 对侧基址 + 元素数 + 步长 + 平凡标记
struct field_slot
{
    const type_ops_table* ops;
    const char* base;
    const char* other;
    size_t count;
    size_t stride;
    bool trivially_copyable;
};

// 遍历本类型直接字段: 标量计 1 次, 数组按元素展开; f 返回 false 时提前结束并返回 false
template<typename F>
inline bool visit_field_slots(const void* lhs, const void* rhs,
                              const type_meta& meta, F&& f) noexcept
{
    const size_t n = meta.field_count;
    auto& ops_reg = global_ops();
    int last_tid = -1;
    const type_ops_table* last_ops = nullptr;
    for (size_t i = 0; i < n; ++i)
    {
        const field_meta& fm = meta.fields[i];
        if (fm.has_accessor()) { continue; } // 访问器字段无连续对象内地址, 直接字段视图跳过
        if (fm.type_id != last_tid)
        {
            last_tid = fm.type_id;
            last_ops = ops_reg.get(fm.type_id);
        }
        const field_slot slot{
            last_ops,
            static_cast<const char*>(lhs) + fm.offset,
            rhs ? static_cast<const char*>(rhs) + fm.offset : nullptr,
            fm.array_rank > 0 ? fm.total_elements : size_t{1},
            fm.element_stride,
            fm.trivially_copyable
        };
        if (!f(slot, fm))
        {
            return false;
        }
    }
    return true;
}

} // namespace detail
} // namespace reflect
