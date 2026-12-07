#pragma once
#include <type_traits>
#include <utility>
#include <new>
#include <cstdint>
#include <cstring>
#include "type_id.hpp"
#include "../../config/void_any_config.hpp"
#include "../force_inline.hpp"

#if defined(VOID_ANY_USE_LAYERED_ALLOCATOR)
#include "../memory/layered_allocator.hpp"
#endif

#if defined(VOID_ANY_USE_LAYERED_ALLOCATOR)
inline memory::layered_allocator void_any_pool_{};

[[nodiscard]] inline void* void_any_allocate(size_t n) noexcept
{
    return void_any_pool_.acquire(n);
}

[[nodiscard]] inline void* void_any_allocate_aligned(size_t n, size_t alignment) noexcept
{
    return void_any_pool_.acquire_aligned(n, alignment);
}

inline void void_any_deallocate(void* p) noexcept
{
    void_any_pool_.soft_delete(p);
}
#else
[[nodiscard]] inline void* void_any_allocate(size_t n) noexcept
{
    return ::operator new(n, std::nothrow);
}

[[nodiscard]] inline void* void_any_allocate_aligned(size_t n, size_t alignment) noexcept
{
    if (alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__) [[unlikely]]
    {
        return ::operator new(n, std::align_val_t{alignment}, std::nothrow);
    }
    return ::operator new(n, std::nothrow);
}

inline void void_any_deallocate(void* p) noexcept
{
    ::operator delete(p);
}
#endif

namespace void_any_detail {
    // 类型擦除操作表, 提取到命名空间级别
    // 所有 define_void_any 实例化共享同一 vtable 静态对象
    // 是跨布局交换接口可用的前提
    struct vtable {
        int type_id;
        size_t element_size;
        size_t element_alignment;
        void (*destroy)(void* data) noexcept;
        void (*copy_to)(void* dst, const void* src) noexcept;
        void (*move_to)(void* dst, void* src) noexcept;
        void* (*clone)(const void* src) noexcept;
        const void* heap_counterpart;
    };

    // SSO 模式 vtable 工厂, 跨实例化共享
    template<typename T>
    inline const vtable& get_heap_vtable();

    template<typename T>
    inline const vtable& get_sso_vtable()
    {
        static const vtable vt = []{
            vtable v{};
            v.type_id = type_id::get_type_id<T>();
            v.element_size = sizeof(T);
            v.element_alignment = alignof(T);
            v.heap_counterpart = static_cast<const void*>(&get_heap_vtable<T>());

            if constexpr (std::is_trivially_copyable_v<T>)
            {
                v.copy_to = nullptr;
                v.move_to = nullptr;
                v.destroy = nullptr;
            }
            else
            {
                v.destroy = [](void* p) noexcept { static_cast<T*>(p)->~T(); };

                if constexpr (std::is_copy_constructible_v<T>)
                {
                    v.copy_to = [](void* dst, const void* src) noexcept
                    {
                        new (dst) T(*static_cast<const T*>(src));
                    };
                }
                else
                {
                    v.copy_to = nullptr;
                }

                if constexpr (std::is_move_constructible_v<T>)
                {
                    v.move_to = [](void* dst, void* src) noexcept
                    {
                        new (dst) T(std::move(*static_cast<T*>(src)));
                        static_cast<T*>(src)->~T();
                    };
                }
                else
                {
                    v.move_to = nullptr;
                }
            }

            v.clone = nullptr;
            return v;
        }();
        return vt;
    }

    // heap 模式 vtable 工厂, 跨实例化共享
    template<typename T>
    inline const vtable& get_heap_vtable()
    {
        static const vtable vt = []{
            vtable v{};
            v.type_id = type_id::get_type_id<T>();
            v.element_size = sizeof(T);
            v.element_alignment = alignof(T);
            v.heap_counterpart = nullptr;

            if constexpr (std::is_trivially_copyable_v<T>)
            {
                v.destroy = [](void* p) noexcept
                {
                    void_any_deallocate(p);
                };
                v.copy_to = nullptr;
                v.move_to = nullptr;
                if constexpr (std::is_copy_constructible_v<T>)
                {
                    v.clone = [](const void* src) noexcept -> void*
                    {
                        void* new_ptr = void_any_allocate_aligned(sizeof(T), alignof(T));
                        if (!new_ptr) [[unlikely]]
                        {
                            return nullptr;
                        }
                        std::memcpy(new_ptr, src, sizeof(T));
                        return new_ptr;
                    };
                }
                else
                {
                    v.clone = nullptr;
                }
            }
            else
            {
                v.destroy = [](void* p) noexcept
                {
                    static_cast<T*>(p)->~T();
                    void_any_deallocate(p);
                };
                v.copy_to = nullptr;
                v.move_to = nullptr;
                if constexpr (std::is_copy_constructible_v<T>)
                {
                    v.clone = [](const void* src) noexcept -> void*
                    {
                        void* new_ptr = void_any_allocate_aligned(sizeof(T), alignof(T));
                        if (!new_ptr) [[unlikely]]
                        {
                            return nullptr;
                        }
                        new (new_ptr) T(*static_cast<const T*>(src));
                        return new_ptr;
                    };
                }
                else
                {
                    v.clone = nullptr;
                }
            }
            return v;
        }();
        return vt;
    }
}

// 模板化 void_any: SsoSize 控制 SSO 缓冲区大小, SsoAlign 控制对齐
// 对外仅暴露 void_any 别名, 用户无需选择类型
template<size_t SsoSize = 56, size_t SsoAlign = 8>
class define_void_any
{
    static_assert(SsoSize % 8 == 0, "SsoSize must be a multiple of 8");
    static_assert(SsoSize <= 120, "SsoSize exceeds 7-bit size encoding limit (max 120)");
    static_assert(SsoAlign >= 8, "SsoAlign must be at least 8");

    // 友元: 不同模板实参的实例化可互访私有成员 (跨布局交换需要)
    template<size_t, size_t>
    friend class define_void_any;

private:
    using vtable = void_any_detail::vtable;

#if defined(VOID_ANY_ENABLE_SSO)
    static constexpr size_t sso_buffer_size = SsoSize;
    static constexpr size_t sso_alignment = SsoAlign;

    union storage
    {
        alignas(SsoAlign) uint8_t sso_data_[SsoSize];
        void* ptr_;
    };

    storage storage_;
#else
    void* ptr_{nullptr};
#endif

    // 位编码 (64 位平台):
    // [63:57] element_size (7 位, SSO 模式存储 sizeof(T), heap 模式为 0)
    // [56]    inline_type_id 标志 (1 = 无 vtable, type_id 内联在 [53:1])
    // [55]    trivially_destructible
    // [54]    trivially_copyable
    // [53:1]  vtable 指针 (53 位) 或 type_id (当 [56]=1 时)
    // [0]     sso 标志
    static constexpr uintptr_t sso_bit = 1ULL;
    static constexpr uintptr_t size_shift = 57;
    static constexpr uintptr_t size_mask = 0x7FULL << size_shift;
    static constexpr uintptr_t inline_type_id_bit = 1ULL << 56;
    static constexpr uintptr_t trivial_dtor_bit = 1ULL << 55;
    static constexpr uintptr_t trivial_copy_bit = 1ULL << 54;
    static constexpr uintptr_t ptr_mask = ~(size_mask | inline_type_id_bit
                                            | trivial_dtor_bit | trivial_copy_bit);
    static constexpr uintptr_t vtable_ptr_mask = ptr_mask & ~sso_bit;

#if INTPTR_MAX == INT64_MAX
    uintptr_t vtable_sso_type_{0};

    [[nodiscard]] LCF_FORCE_INLINE const vtable* get_vtable() const noexcept
    {
        return reinterpret_cast<const vtable*>(vtable_sso_type_ & vtable_ptr_mask);
    }

    [[nodiscard]] LCF_FORCE_INLINE bool is_sso() const noexcept
    {
        return (vtable_sso_type_ & sso_bit) != 0;
    }

    [[nodiscard]] LCF_FORCE_INLINE bool is_inline_type_id() const noexcept
    {
        return (vtable_sso_type_ & inline_type_id_bit) != 0;
    }

    [[nodiscard]] LCF_FORCE_INLINE bool is_trivially_destructible() const noexcept
    {
        return (vtable_sso_type_ & trivial_dtor_bit) != 0;
    }

    [[nodiscard]] LCF_FORCE_INLINE bool is_trivially_copyable() const noexcept
    {
        return (vtable_sso_type_ & trivial_copy_bit) != 0;
    }

    [[nodiscard]] LCF_FORCE_INLINE int get_inline_type_id() const noexcept
    {
        return static_cast<int>((vtable_sso_type_ & vtable_ptr_mask) >> 1);
    }

    [[nodiscard]] LCF_FORCE_INLINE uint8_t get_encoded_size() const noexcept
    {
        return static_cast<uint8_t>((vtable_sso_type_ & size_mask) >> size_shift);
    }

    [[nodiscard]] LCF_FORCE_INLINE bool has_value_fast() const noexcept
    {
        return vtable_sso_type_ != 0;
    }

    LCF_FORCE_INLINE void set_encoded(const vtable* vt, bool sso, bool trivial_dtor,
                                   bool trivial_copy, uint8_t size) noexcept
    {
        vtable_sso_type_ = reinterpret_cast<uintptr_t>(vt)
                         | (sso ? sso_bit : 0)
                         | (trivial_dtor ? trivial_dtor_bit : 0)
                         | (trivial_copy ? trivial_copy_bit : 0)
                         | (static_cast<uintptr_t>(size) << size_shift);
    }
#else
    const vtable* vtable_{nullptr};
    bool is_sso_{false};

    [[nodiscard]] LCF_FORCE_INLINE const vtable* get_vtable() const noexcept { return vtable_; }
    [[nodiscard]] LCF_FORCE_INLINE bool is_sso() const noexcept { return is_sso_; }
    [[nodiscard]] LCF_FORCE_INLINE bool is_trivially_destructible() const noexcept
    {
        return vtable_ && vtable_->destroy == nullptr && is_sso_;
    }
    [[nodiscard]] LCF_FORCE_INLINE bool is_trivially_copyable() const noexcept
    {
        return vtable_ && vtable_->copy_to == nullptr && is_sso_;
    }
    [[nodiscard]] LCF_FORCE_INLINE uint8_t get_encoded_size() const noexcept
    {
        return vtable_ ? static_cast<uint8_t>(vtable_->element_size) : 0;
    }
    [[nodiscard]] LCF_FORCE_INLINE bool has_value_fast() const noexcept { return vtable_ != nullptr; }
    LCF_FORCE_INLINE void set_encoded(const vtable* vt, bool sso, bool, bool, uint8_t) noexcept
    {
        vtable_ = vt;
        is_sso_ = sso;
    }
#endif

    [[nodiscard]] LCF_FORCE_INLINE void* get_void_ptr() noexcept
    {
#if defined(VOID_ANY_ENABLE_SSO)
        if (is_sso()) [[likely]]
        {
            return storage_.sso_data_;
        }
        return storage_.ptr_;
#else
        return ptr_;
#endif
    }

    [[nodiscard]] LCF_FORCE_INLINE const void* get_void_ptr() const noexcept
    {
#if defined(VOID_ANY_ENABLE_SSO)
        if (is_sso()) [[likely]]
        {
            return storage_.sso_data_;
        }
        return storage_.ptr_;
#else
        return ptr_;
#endif
    }

    // 全量复制 SSO buffer
    // 用 memcpy 规避严格别名 UB 与越界 (旧分档写法在 SsoSize==24 时会越写 8 字节)
    static LCF_FORCE_INLINE void sso_buffer_copy(void* dst, const void* src) noexcept
    {
        std::memcpy(dst, src, SsoSize);
    }

    // 按 element_size 复制 SSO buffer (sz <= SsoSize 由 SSO 构造路径保证)
    static LCF_FORCE_INLINE void sso_buffer_copy_sized(void* dst, const void* src, uint8_t sz) noexcept
    {
        std::memcpy(dst, src, sz);
    }

    template<typename T>
    static const vtable& get_sso_vtable() noexcept
    {
        return void_any_detail::get_sso_vtable<T>();
    }

    // 内联模式: SSO + trivially_copyable + trivially_destructible, 无需 vtable
    // 全局 type id 编码到 [53:1], 与 vtable 路径共用同一 ID 域
    template<typename T>
    static LCF_FORCE_INLINE uintptr_t get_inline_encoded() noexcept
    {
        const int tid = type_id::get_type_id<T>();
        return inline_type_id_bit | sso_bit
             | trivial_dtor_bit | trivial_copy_bit
             | (static_cast<uintptr_t>(sizeof(T)) << size_shift)
             | (static_cast<uintptr_t>(tid) << 1);
    }

    // SSO vtable 模式: 合并 vtable 初始化与编码值计算, 单次 guard 检查
    template<typename T>
    static uintptr_t get_sso_vtable_encoded()
    {
        static const uintptr_t encoded = []{
            const vtable& vt = void_any_detail::get_sso_vtable<T>();
            uintptr_t v = reinterpret_cast<uintptr_t>(&vt) | sso_bit
                        | (static_cast<uintptr_t>(sizeof(T)) << size_shift);
            if constexpr (std::is_trivially_destructible_v<T>) v |= trivial_dtor_bit;
            if constexpr (std::is_trivially_copyable_v<T>) v |= trivial_copy_bit;
            return v;
        }();
        return encoded;
    }

    // heap vtable 模式: 合并 vtable 初始化与编码值计算, 单次 guard 检查
    template<typename T>
    static uintptr_t get_heap_vtable_encoded()
    {
        static const uintptr_t encoded = []{
            const vtable& vt = void_any_detail::get_heap_vtable<T>();
            uintptr_t v = reinterpret_cast<uintptr_t>(&vt);
            if constexpr (std::is_trivially_destructible_v<T>) v |= trivial_dtor_bit;
            if constexpr (std::is_trivially_copyable_v<T>) v |= trivial_copy_bit;
            return v;
        }();
        return encoded;
    }

    // 编译期判断是否可用内联模式
    template<typename T>
    static constexpr bool use_inline_encoded_v =
        std::is_trivially_destructible_v<T> && std::is_trivially_copyable_v<T>;

    template<typename T>
    static const vtable& get_heap_vtable() noexcept
    {
        return void_any_detail::get_heap_vtable<T>();
    }

    LCF_FORCE_INLINE void destroy_data() noexcept
    {
        if (!has_value_fast()) { return; }

#if INTPTR_MAX == INT64_MAX
        if (is_inline_type_id()) [[likely]]
        {
#if defined(VOID_ANY_ENABLE_SSO)
            if (!is_sso()) [[unlikely]]
            {
                void_any_deallocate(storage_.ptr_);
            }
#endif
            return;
        }
#endif

        if (is_trivially_destructible()) [[likely]]
        {
            if (is_sso()) [[likely]]
            {
                return;
            }
            const vtable* vt = get_vtable();
            if (vt->destroy) [[likely]]
            {
#if defined(VOID_ANY_ENABLE_SSO)
                vt->destroy(storage_.ptr_);
#else
                vt->destroy(ptr_);
#endif
            }
            return;
        }

        const vtable* vt = get_vtable();
        if (!vt->destroy) { return; }
#if defined(VOID_ANY_ENABLE_SSO)
        if (is_sso()) [[likely]]
        {
            vt->destroy(storage_.sso_data_);
        }
        else
        {
            vt->destroy(storage_.ptr_);
        }
#else
        vt->destroy(ptr_);
#endif
    }

    LCF_FORCE_INLINE void clear_metadata() noexcept
    {
#if INTPTR_MAX == INT64_MAX
        vtable_sso_type_ = 0;
#else
        vtable_ = nullptr;
        is_sso_ = false;
#endif
    }

    // 非 SSO 构建下的跨布局交换: 仅堆指针
    template<size_t SsoSize2, size_t SsoAlign2>
    LCF_FORCE_INLINE void cross_layout_swap_heap_only(
        define_void_any<SsoSize2, SsoAlign2>& other) noexcept
    {
#if INTPTR_MAX == INT64_MAX
        uintptr_t tmp_enc = vtable_sso_type_;
        vtable_sso_type_ = other.vtable_sso_type_;
        other.vtable_sso_type_ = tmp_enc;
#else
        const vtable* tmp_vt = vtable_;
        vtable_ = other.vtable_;
        other.vtable_ = tmp_vt;
        bool tmp_sso = is_sso_;
        is_sso_ = other.is_sso_;
        other.is_sso_ = tmp_sso;
#endif
#if defined(VOID_ANY_ENABLE_SSO)
        void* tmp_ptr = storage_.ptr_;
        storage_.ptr_ = other.storage_.ptr_;
        other.storage_.ptr_ = tmp_ptr;
#else
        void* tmp_ptr = ptr_;
        ptr_ = other.ptr_;
        other.ptr_ = tmp_ptr;
#endif
    }

    // 启用 SSO 时的跨布局交换实现
    // 三层路径:
    //   1) 任一方为堆: 双方转堆后交换编码与堆指针
    //   2) 双方 SSO, 容量与对齐互够: 交换编码, 借临时区交换 SSO buffer 有效字节
    //   3) 容量或对齐互不满足: 双方转堆后交换指针
#if defined(VOID_ANY_ENABLE_SSO)
    template<size_t SsoSize2, size_t SsoAlign2>
    LCF_FORCE_INLINE void cross_layout_swap_impl(
        define_void_any<SsoSize2, SsoAlign2>& other) noexcept
    {
        using other_t = define_void_any<SsoSize2, SsoAlign2>;
        constexpr size_t my_sso_capacity = sso_buffer_size;
        constexpr size_t other_sso_capacity = other_t::sso_buffer_size;

        const bool this_empty = !has_value_fast();
        const bool other_empty = !other.has_value_fast();
        if (this_empty && other_empty) [[unlikely]]
        {
            return;
        }

#if INTPTR_MAX == INT64_MAX
        const bool this_sso_or_empty = this_empty || is_sso();
        const bool other_sso_or_empty = other_empty || other.is_sso();
        const bool any_heap = !(this_sso_or_empty && other_sso_or_empty);

        if (any_heap) [[likely]]
        {
            // 任一方为堆: 双方转堆后交换编码与指针
            if (!this_empty && is_sso())
            {
                if (!move_sso_to_heap()) [[unlikely]]
                {
                    reset();  // 分配失败: 销毁变空
                }
            }
            if (!other_empty && other.is_sso())
            {
                if (!other.move_sso_to_heap()) [[unlikely]]
                {
                    other.reset();  // 分配失败: 销毁变空
                }
            }

            uintptr_t tmp_enc = vtable_sso_type_;
            vtable_sso_type_ = other.vtable_sso_type_;
            other.vtable_sso_type_ = tmp_enc;

            void* tmp_ptr = storage_.ptr_;
            storage_.ptr_ = other.storage_.ptr_;
            other.storage_.ptr_ = tmp_ptr;
            return;
        }

        // 双方均为 SSO, 容量与对齐互检
        // 对齐下界: vtable 值取 element_alignment, 内联值取所在容器 sso_alignment
        //   (construct_from 保证 SSO 值 alignof(T) <= 所在容器 sso_alignment)
        uint8_t sz_this = get_encoded_size();
        uint8_t sz_other = other.get_encoded_size();
        const bool trivial_both = is_trivially_copyable() && other.is_trivially_copyable();
        const bool this_inline = is_inline_type_id();
        const bool other_inline = other.is_inline_type_id();
        const vtable* vt_this = this_inline ? nullptr : get_vtable();
        const vtable* vt_other = other_inline ? nullptr : other.get_vtable();
        const size_t align_this = this_inline ? sso_alignment
                                              : (vt_this ? vt_this->element_alignment : sso_alignment);
        const size_t align_other = other_inline ? other_t::sso_alignment
                                                : (vt_other ? vt_other->element_alignment
                                                            : other_t::sso_alignment);

        if (sz_this <= other_sso_capacity && sz_other <= my_sso_capacity
            && align_this <= other_t::sso_alignment && align_other <= sso_alignment)
        {
            uintptr_t tmp_enc = vtable_sso_type_;
            vtable_sso_type_ = other.vtable_sso_type_;
            other.vtable_sso_type_ = tmp_enc;

            if (trivial_both) [[likely]]
            {
                alignas(sso_alignment) uint8_t tmp_buf[my_sso_capacity];
                std::memcpy(tmp_buf, storage_.sso_data_, sz_this);
                std::memcpy(storage_.sso_data_, other.storage_.sso_data_, sz_other);
                std::memcpy(other.storage_.sso_data_, tmp_buf, sz_this);
            }
            else
            {
                // 非 trivially copyable: 走 vtable.move_to (跨布局共享)
                // 内联类型 (trivially copyable) 走 memcpy, 避免解引用 type_tag 伪指针
                alignas(sso_alignment) uint8_t tmp_buf[my_sso_capacity];

                if (this_inline)
                {
                    std::memcpy(tmp_buf, storage_.sso_data_, sz_this);
                }
                else if (vt_this && vt_this->move_to)
                {
                    vt_this->move_to(tmp_buf, storage_.sso_data_);
                }
                else
                {
                    std::memcpy(tmp_buf, storage_.sso_data_, sz_this);
                }

                if (other_inline)
                {
                    std::memcpy(storage_.sso_data_, other.storage_.sso_data_, sz_other);
                }
                else if (vt_other && vt_other->move_to)
                {
                    vt_other->move_to(storage_.sso_data_, other.storage_.sso_data_);
                }
                else
                {
                    std::memcpy(storage_.sso_data_, other.storage_.sso_data_, sz_other);
                }

                if (this_inline)
                {
                    std::memcpy(other.storage_.sso_data_, tmp_buf, sz_this);
                }
                else if (vt_this && vt_this->move_to)
                {
                    vt_this->move_to(other.storage_.sso_data_, tmp_buf);
                }
                else
                {
                    std::memcpy(other.storage_.sso_data_, tmp_buf, sz_this);
                }
            }
            return;
        }

        // 容量或对齐互不满足: 双方转堆后交换指针
        if (!this_empty && is_sso())
        {
            if (!move_sso_to_heap()) [[unlikely]]
            {
                reset();  // 分配失败: 销毁变空
            }
        }
        if (!other_empty && other.is_sso())
        {
            if (!other.move_sso_to_heap()) [[unlikely]]
            {
                other.reset();  // 分配失败: 销毁变空
            }
        }
        uintptr_t tmp_enc = vtable_sso_type_;
        vtable_sso_type_ = other.vtable_sso_type_;
        other.vtable_sso_type_ = tmp_enc;
        void* tmp_ptr = storage_.ptr_;
        storage_.ptr_ = other.storage_.ptr_;
        other.storage_.ptr_ = tmp_ptr;
#else
        // 32 位平台: 退化为堆交换
        if (!this_empty && is_sso())
        {
            if (!move_sso_to_heap()) [[unlikely]]
            {
                reset();  // 分配失败: 销毁变空
            }
        }
        if (!other_empty && other.is_sso())
        {
            if (!other.move_sso_to_heap()) [[unlikely]]
            {
                other.reset();  // 分配失败: 销毁变空
            }
        }
        const vtable* tmp_vt = vtable_;
        vtable_ = other.vtable_;
        other.vtable_ = tmp_vt;
        bool tmp_sso = is_sso_;
        is_sso_ = other.is_sso_;
        other.is_sso_ = tmp_sso;
        void* tmp_ptr = storage_.ptr_;
        storage_.ptr_ = other.storage_.ptr_;
        other.storage_.ptr_ = tmp_ptr;
#endif
    }
#endif

    // 将 SSO 数据迁移到堆分配, 编码切换为 heap vtable / heap 编码
    // 用于跨布局交换时容量或对齐互不满足的场景
    // 返回 false 表示堆分配失败 (不再 abort): 调用点负责把编码清零并保持「空」状态
#if defined(VOID_ANY_ENABLE_SSO)
    LCF_FORCE_INLINE bool move_sso_to_heap() noexcept
    {
        if (!is_sso()) { return true; }
#if INTPTR_MAX == INT64_MAX
        // inline 模式: trivially copyable + trivially destructible, 无 vtable
        // 拷贝 SSO 数据到堆, 清除 sso_bit (析构走 inline 堆分支释放)
        if (is_inline_type_id())
        {
            uint8_t sz = get_encoded_size();
            void* new_ptr = void_any_allocate_aligned(sz, sso_alignment);
            if (!new_ptr) [[unlikely]]
            {
                return false;  // 堆分配失败: part 层无 operating_message 通道, 由调用点静默变空
            }
            std::memcpy(new_ptr, storage_.sso_data_, sz);
            storage_.ptr_ = new_ptr;
            vtable_sso_type_ &= ~sso_bit;
            return true;
        }

        const vtable* vt = get_vtable();
        void* new_ptr = void_any_allocate_aligned(vt->element_size, vt->element_alignment);
        if (!new_ptr) [[unlikely]]
        {
            return false;
        }
        if (vt->move_to)
        {
            vt->move_to(new_ptr, storage_.sso_data_);
        }
        else
        {
            std::memcpy(new_ptr, storage_.sso_data_, vt->element_size);
        }
        storage_.ptr_ = new_ptr;
        const vtable* heap_vt = static_cast<const vtable*>(vt->heap_counterpart);
        vtable_sso_type_ = reinterpret_cast<uintptr_t>(heap_vt)
                         | (vtable_sso_type_ & (trivial_dtor_bit | trivial_copy_bit));
        return true;
#else
        uint8_t sz = get_encoded_size();
        void* new_ptr = void_any_allocate_aligned(
            vtable_ ? vtable_->element_size : sz, vtable_ ? vtable_->element_alignment : sso_alignment);
        if (!new_ptr) [[unlikely]]
        {
            return false;
        }
        if (vtable_ && vtable_->move_to)
        {
            vtable_->move_to(new_ptr, storage_.sso_data_);
        }
        else
        {
            std::memcpy(new_ptr, storage_.sso_data_, sz);
        }
        storage_.ptr_ = new_ptr;
        is_sso_ = false;
        return true;
#endif
    }
#endif

    template<typename T>
    LCF_FORCE_INLINE void construct_from(T&& object) noexcept
    {
        using DecayedT = std::decay_t<T>;
        static_assert(std::is_trivially_copyable_v<DecayedT>
                          || std::is_nothrow_move_constructible_v<DecayedT>,
                      "define_void_any requires nothrow move constructible (or trivially copyable)");
        [[maybe_unused]] constexpr bool trivial_dtor = std::is_trivially_destructible_v<DecayedT>;
        [[maybe_unused]] constexpr bool trivial_copy = std::is_trivially_copyable_v<DecayedT>;

#if defined(VOID_ANY_ENABLE_SSO)
        constexpr bool use_sso = sizeof(DecayedT) <= sso_buffer_size
                              && alignof(DecayedT) <= sso_alignment;

        if constexpr (use_sso)
        {
#if INTPTR_MAX == INT64_MAX
            if constexpr (use_inline_encoded_v<DecayedT>)
            {
                vtable_sso_type_ = get_inline_encoded<DecayedT>();
            }
            else
            {
                vtable_sso_type_ = get_sso_vtable_encoded<DecayedT>();
            }
#else
            set_encoded(&get_sso_vtable<DecayedT>(), true, trivial_dtor, trivial_copy,
                        static_cast<uint8_t>(sizeof(DecayedT)));
#endif
            new (storage_.sso_data_) DecayedT(std::forward<T>(object));
            return;
        }
#endif

#if INTPTR_MAX == INT64_MAX
        vtable_sso_type_ = get_heap_vtable_encoded<DecayedT>();
#else
        set_encoded(&get_heap_vtable<DecayedT>(), false, trivial_dtor, trivial_copy, 0);
#endif

        void* new_ptr = void_any_allocate_aligned(sizeof(DecayedT), alignof(DecayedT));

        if (!new_ptr) [[unlikely]]
        {
#if INTPTR_MAX == INT64_MAX
            vtable_sso_type_ = 0;
#else
            vtable_ = nullptr;
#endif
            return;
        }
        new (new_ptr) DecayedT(std::forward<T>(object));

#if defined(VOID_ANY_ENABLE_SSO)
        storage_.ptr_ = new_ptr;
#else
        ptr_ = new_ptr;
#endif
    }

public:
    define_void_any() noexcept = default;

    template<typename T>
        requires (!std::is_same_v<std::decay_t<T>, define_void_any>)
    LCF_FORCE_INLINE define_void_any(T&& object) noexcept
    {
        construct_from(std::forward<T>(object));
    }

    LCF_FORCE_INLINE ~define_void_any() noexcept
    {
        destroy_data();
    }

    template<typename T>
        requires (!std::is_same_v<std::decay_t<T>, define_void_any>)
    LCF_FORCE_INLINE void set(T&& object) noexcept
    {
        using DecayedT = std::decay_t<T>;

        // 同类型 fast path: 直接赋值, 跳过析构+构造
        if (has_value_fast()) [[likely]]
        {
            bool same_type = false;
            void* data_ptr = nullptr;
#if INTPTR_MAX == INT64_MAX
            if (is_inline_type_id()) [[unlikely]]
            {
                same_type = (get_inline_type_id() == type_id::get_type_id<DecayedT>());
            }
            else
            {
                same_type = (get_vtable()->type_id == type_id::get_type_id<DecayedT>());
            }
#else
            same_type = (vtable_ && vtable_->type_id == type_id::get_type_id<DecayedT>());
#endif
            if (same_type) [[likely]]
            {
                data_ptr = get_void_ptr();
                if constexpr (std::is_trivially_copyable_v<DecayedT>)
                {
                    std::memcpy(data_ptr, &object, sizeof(DecayedT));
                }
                else if constexpr (std::is_nothrow_assignable_v<DecayedT&, T&&>)
                {
                    *static_cast<DecayedT*>(data_ptr) = std::forward<T>(object);
                }
                else
                {
                    // 不可赋值或赋值可能抛异常: 销毁重建
                    destroy_data();
                    clear_metadata();
                    construct_from(std::forward<T>(object));
                }
                return;
            }
        }

        // 慢路径: 析构旧值 + 构造新值
        destroy_data();
        clear_metadata();
        construct_from(std::forward<T>(object));
    }

    LCF_FORCE_INLINE define_void_any(const define_void_any& other) noexcept
    {
#if !defined(VOID_ANY_ENABLE_SSO)
#if INTPTR_MAX == INT64_MAX
        vtable_sso_type_ = other.vtable_sso_type_;
        if (!vtable_sso_type_) { return; }
        const vtable* vt = get_vtable();
        void* cloned = (vt->clone && other.ptr_) ? vt->clone(other.ptr_) : nullptr;
        if (cloned) { ptr_ = cloned; }
        else { vtable_sso_type_ = 0; }
#else
        vtable_ = other.vtable_;
        if (!vtable_) { return; }
        void* cloned = (vtable_->clone && other.ptr_) ? vtable_->clone(other.ptr_) : nullptr;
        if (cloned) { ptr_ = cloned; }
        else { vtable_ = nullptr; }
#endif
#elif INTPTR_MAX == INT64_MAX
        uintptr_t vst = other.vtable_sso_type_;
        vtable_sso_type_ = vst;

        if (!vst) [[unlikely]] { return; }

        if (vst & inline_type_id_bit) [[likely]]
        {
            sso_buffer_copy_sized(storage_.sso_data_, other.storage_.sso_data_,
                                  static_cast<uint8_t>((vst & size_mask) >> size_shift));
            return;
        }

        if (vst & sso_bit) [[likely]]
        {
            if (vst & trivial_copy_bit) [[likely]]
            {
                sso_buffer_copy_sized(storage_.sso_data_, other.storage_.sso_data_,
                                      static_cast<uint8_t>((vst & size_mask) >> size_shift));
            }
            else
            {
                const vtable* vt = reinterpret_cast<const vtable*>(vst & vtable_ptr_mask);
                if (vt->copy_to)
                {
                    vt->copy_to(storage_.sso_data_, other.storage_.sso_data_);
                }
                else
                {
                    // 不可复制类型拒绝复制: 目标保持空状态
                    vtable_sso_type_ = 0;
                }
            }
        }
        else
        {
            const vtable* vt = reinterpret_cast<const vtable*>(vst & vtable_ptr_mask);
            void* cloned = (vt->clone && other.storage_.ptr_) ? vt->clone(other.storage_.ptr_) : nullptr;
            if (cloned)
            {
                storage_.ptr_ = cloned;
            }
            else
            {
                // 复制失败: 目标保持空状态
                vtable_sso_type_ = 0;
            }
        }
#else
        vtable_ = other.vtable_;
        is_sso_ = other.is_sso_;
        if (!other.has_value_fast()) { return; }

        if (other.is_sso()) [[likely]]
        {
            if (other.is_trivially_copyable()) [[likely]]
            {
                sso_buffer_copy(storage_.sso_data_, other.storage_.sso_data_);
            }
            else
            {
                const vtable* vt = other.get_vtable();
                if (vt->copy_to)
                {
                    vt->copy_to(storage_.sso_data_, other.storage_.sso_data_);
                }
                else
                {
                    vtable_ = nullptr;
                    is_sso_ = false;
                }
            }
        }
        else
        {
            const vtable* vt = other.get_vtable();
            void* cloned = (vt->clone && other.storage_.ptr_) ? vt->clone(other.storage_.ptr_) : nullptr;
            if (cloned)
            {
                storage_.ptr_ = cloned;
            }
            else
            {
                vtable_ = nullptr;
                is_sso_ = false;
            }
        }
#endif
    }

    LCF_FORCE_INLINE define_void_any(define_void_any&& other) noexcept
    {
#if !defined(VOID_ANY_ENABLE_SSO)
#if INTPTR_MAX == INT64_MAX
        vtable_sso_type_ = other.vtable_sso_type_;
        ptr_ = other.ptr_;
        other.vtable_sso_type_ = 0;
        other.ptr_ = nullptr;
#else
        vtable_ = other.vtable_;
        ptr_ = other.ptr_;
        other.vtable_ = nullptr;
        other.ptr_ = nullptr;
#endif
#elif INTPTR_MAX == INT64_MAX
        uintptr_t vst = other.vtable_sso_type_;
        vtable_sso_type_ = vst;

        if (!vst) [[unlikely]] { return; }

        if (vst & inline_type_id_bit) [[likely]]
        {
            sso_buffer_copy_sized(storage_.sso_data_, other.storage_.sso_data_,
                                  static_cast<uint8_t>((vst & size_mask) >> size_shift));
            other.vtable_sso_type_ = 0;
            return;
        }

        if (vst & sso_bit) [[likely]]
        {
            if (vst & trivial_copy_bit) [[likely]]
            {
                sso_buffer_copy_sized(storage_.sso_data_, other.storage_.sso_data_,
                                      static_cast<uint8_t>((vst & size_mask) >> size_shift));
            }
            else
            {
                const vtable* vt = reinterpret_cast<const vtable*>(vst & vtable_ptr_mask);
                if (vt->move_to)
                {
                    vt->move_to(storage_.sso_data_, other.storage_.sso_data_);
                }
                else
                {
                    // 不可移动类型拒绝移动: 目标保持空状态, 源保持不变
                    vtable_sso_type_ = 0;
                    return;
                }
            }
        }
        else
        {
            storage_.ptr_ = other.storage_.ptr_;
        }

        other.vtable_sso_type_ = 0;
#else
        vtable_ = other.vtable_;
        is_sso_ = other.is_sso_;

        if (!other.has_value_fast()) { return; }

        if (other.is_sso()) [[likely]]
        {
            if (other.is_trivially_copyable()) [[likely]]
            {
                sso_buffer_copy(storage_.sso_data_, other.storage_.sso_data_);
            }
            else
            {
                const vtable* vt = other.get_vtable();
                if (vt->move_to)
                {
                    vt->move_to(storage_.sso_data_, other.storage_.sso_data_);
                }
                else
                {
                    vtable_ = nullptr;
                    is_sso_ = false;
                    return;
                }
            }
        }
        else
        {
            storage_.ptr_ = other.storage_.ptr_;
        }

        other.vtable_ = nullptr;
#endif
    }

    LCF_FORCE_INLINE define_void_any& operator=(const define_void_any& other) noexcept
    {
        if (this != &other) [[likely]]
        {
            destroy_data();
#if !defined(VOID_ANY_ENABLE_SSO)
#if INTPTR_MAX == INT64_MAX
            vtable_sso_type_ = other.vtable_sso_type_;
            if (!vtable_sso_type_) { return *this; }
            const vtable* vt = get_vtable();
            void* cloned = (vt->clone && other.ptr_) ? vt->clone(other.ptr_) : nullptr;
            if (cloned) { ptr_ = cloned; }
            else { vtable_sso_type_ = 0; }
#else
            vtable_ = other.vtable_;
            if (!vtable_) { return *this; }
            void* cloned = (vtable_->clone && other.ptr_) ? vtable_->clone(other.ptr_) : nullptr;
            if (cloned) { ptr_ = cloned; }
            else { vtable_ = nullptr; }
#endif
#elif INTPTR_MAX == INT64_MAX
            uintptr_t vst = other.vtable_sso_type_;
            vtable_sso_type_ = vst;

            if (!vst) [[unlikely]] { return *this; }

            if (vst & inline_type_id_bit) [[likely]]
            {
                sso_buffer_copy_sized(storage_.sso_data_, other.storage_.sso_data_,
                                      static_cast<uint8_t>((vst & size_mask) >> size_shift));
                return *this;
            }

            if (vst & sso_bit) [[likely]]
            {
                if (vst & trivial_copy_bit) [[likely]]
                {
                    sso_buffer_copy_sized(storage_.sso_data_, other.storage_.sso_data_,
                                          static_cast<uint8_t>((vst & size_mask) >> size_shift));
                }
                else
                {
                    const vtable* vt = reinterpret_cast<const vtable*>(vst & vtable_ptr_mask);
                    if (vt->copy_to)
                    {
                        vt->copy_to(storage_.sso_data_, other.storage_.sso_data_);
                    }
                    else
                    {
                        // 不可复制类型拒绝复制: 目标保持空状态
                        vtable_sso_type_ = 0;
                    }
                }
            }
            else
            {
                const vtable* vt = reinterpret_cast<const vtable*>(vst & vtable_ptr_mask);
                void* cloned = (vt->clone && other.storage_.ptr_) ? vt->clone(other.storage_.ptr_) : nullptr;
                if (cloned)
                {
                    storage_.ptr_ = cloned;
                }
                else
                {
                    // 复制失败: 目标保持空状态
                    vtable_sso_type_ = 0;
                }
            }
#else
            vtable_ = other.vtable_;
            is_sso_ = other.is_sso_;

            if (!other.has_value_fast()) { return *this; }

            if (other.is_sso()) [[likely]]
            {
                if (other.is_trivially_copyable()) [[likely]]
                {
                    sso_buffer_copy(storage_.sso_data_, other.storage_.sso_data_);
                }
                else
                {
                    const vtable* vt = other.get_vtable();
                    if (vt->copy_to)
                    {
                        vt->copy_to(storage_.sso_data_, other.storage_.sso_data_);
                    }
                    else
                    {
                        vtable_ = nullptr;
                        is_sso_ = false;
                    }
                }
            }
            else
            {
                const vtable* vt = other.get_vtable();
                void* cloned = (vt->clone && other.storage_.ptr_) ? vt->clone(other.storage_.ptr_) : nullptr;
                if (cloned)
                {
                    storage_.ptr_ = cloned;
                }
                else
                {
                    vtable_ = nullptr;
                    is_sso_ = false;
                }
            }
#endif
        }
        return *this;
    }

    LCF_FORCE_INLINE define_void_any& operator=(define_void_any&& other) noexcept
    {
        if (this != &other) [[likely]]
        {
            destroy_data();
#if !defined(VOID_ANY_ENABLE_SSO)
#if INTPTR_MAX == INT64_MAX
            vtable_sso_type_ = other.vtable_sso_type_;
            ptr_ = other.ptr_;
            other.vtable_sso_type_ = 0;
            other.ptr_ = nullptr;
#else
            vtable_ = other.vtable_;
            ptr_ = other.ptr_;
            other.vtable_ = nullptr;
            other.ptr_ = nullptr;
#endif
#elif INTPTR_MAX == INT64_MAX
            uintptr_t vst = other.vtable_sso_type_;
            vtable_sso_type_ = vst;

            if (!vst) [[unlikely]] { return *this; }

            if (vst & inline_type_id_bit) [[likely]]
            {
                sso_buffer_copy_sized(storage_.sso_data_, other.storage_.sso_data_,
                                      static_cast<uint8_t>((vst & size_mask) >> size_shift));
                other.vtable_sso_type_ = 0;
                return *this;
            }

            if (vst & sso_bit) [[likely]]
            {
                if (vst & trivial_copy_bit) [[likely]]
                {
                    sso_buffer_copy_sized(storage_.sso_data_, other.storage_.sso_data_,
                                          static_cast<uint8_t>((vst & size_mask) >> size_shift));
                }
                else
                {
                    const vtable* vt = reinterpret_cast<const vtable*>(vst & vtable_ptr_mask);
                    if (vt->move_to)
                    {
                        vt->move_to(storage_.sso_data_, other.storage_.sso_data_);
                    }
                    else
                    {
                        // 不可移动类型拒绝移动: 目标保持空状态, 源保持不变
                        vtable_sso_type_ = 0;
                        return *this;
                    }
                }
            }
            else
            {
                storage_.ptr_ = other.storage_.ptr_;
            }

            other.vtable_sso_type_ = 0;
#else
            vtable_ = other.vtable_;
            is_sso_ = other.is_sso_;

            if (!other.has_value_fast()) { return *this; }

            if (other.is_sso()) [[likely]]
            {
                if (other.is_trivially_copyable()) [[likely]]
                {
                    sso_buffer_copy(storage_.sso_data_, other.storage_.sso_data_);
                }
                else
                {
                    const vtable* vt = other.get_vtable();
                    if (vt->move_to)
                    {
                        vt->move_to(storage_.sso_data_, other.storage_.sso_data_);
                    }
                    else
                    {
                        vtable_ = nullptr;
                        is_sso_ = false;
                        return *this;
                    }
                }
            }
            else
            {
                storage_.ptr_ = other.storage_.ptr_;
            }

            other.vtable_ = nullptr;
#endif
        }
        return *this;
    }

    [[nodiscard]] LCF_FORCE_INLINE int type_id() const noexcept
    {
        if (!has_value_fast()) [[unlikely]] { return -1; }
#if INTPTR_MAX == INT64_MAX
        if (is_inline_type_id()) [[unlikely]]
        {
            return get_inline_type_id();
        }
#endif
        return get_vtable()->type_id;
    }

    template<typename T>
    [[nodiscard]] LCF_FORCE_INLINE T* get_ptr() noexcept
    {
        if (!has_value_fast()) [[unlikely]] { return nullptr; }
#if INTPTR_MAX == INT64_MAX
        if (is_inline_type_id()) [[unlikely]]
        {
            if (get_inline_type_id() != type_id::get_type_id<T>()) [[unlikely]] { return nullptr; }
            return static_cast<T*>(get_void_ptr());
        }
#endif
        if (get_vtable()->type_id != type_id::get_type_id<T>()) [[unlikely]] { return nullptr; }
        return static_cast<T*>(get_void_ptr());
    }

    template<typename T>
    [[nodiscard]] LCF_FORCE_INLINE const T* get_ptr() const noexcept
    {
        if (!has_value_fast()) [[unlikely]] { return nullptr; }
#if INTPTR_MAX == INT64_MAX
        if (is_inline_type_id()) [[unlikely]]
        {
            if (get_inline_type_id() != type_id::get_type_id<T>()) [[unlikely]] { return nullptr; }
            return static_cast<const T*>(get_void_ptr());
        }
#endif
        if (get_vtable()->type_id != type_id::get_type_id<T>()) [[unlikely]] { return nullptr; }
        return static_cast<const T*>(get_void_ptr());
    }

    template<typename T>
    [[nodiscard]] LCF_FORCE_INLINE T* fast_get_ptr() noexcept
    {
        return static_cast<T*>(get_void_ptr());
    }

    template<typename T>
    [[nodiscard]] LCF_FORCE_INLINE const T* fast_get_ptr() const noexcept
    {
        return static_cast<const T*>(get_void_ptr());
    }

    template<typename T>
    [[nodiscard]] LCF_FORCE_INLINE T* get_ptr_unchecked() noexcept
    {
        return static_cast<T*>(get_void_ptr());
    }

    template<typename T>
    [[nodiscard]] LCF_FORCE_INLINE const T* get_ptr_unchecked() const noexcept
    {
        return static_cast<const T*>(get_void_ptr());
    }

    template<typename T>
    [[nodiscard]] LCF_FORCE_INLINE T get() noexcept
    {
        T* p = get_ptr<T>();
        if (!p) [[unlikely]] { return T{}; }
        return *p;
    }

    [[nodiscard]] LCF_FORCE_INLINE bool has_value() const noexcept
    {
        return has_value_fast();
    }

    LCF_FORCE_INLINE void reset() noexcept
    {
        destroy_data();
#if INTPTR_MAX == INT64_MAX
        vtable_sso_type_ = 0;
#else
        vtable_ = nullptr;
#endif
    }

    // 跨布局交换: 与不同 SsoSize/SsoAlign 实例化的 void_any 交换内容
    // 双方任一为空时, 空方接管对方的值
    template<size_t SsoSize2, size_t SsoAlign2>
    LCF_FORCE_INLINE void cross_layout_swap(define_void_any<SsoSize2, SsoAlign2>& other) noexcept
    {
#if defined(VOID_ANY_ENABLE_SSO)
        cross_layout_swap_impl(other);
#else
        cross_layout_swap_heap_only(other);
#endif
    }

    // 同布局交换: 与同类型 void_any 交换
    // 四态组合 (empty/sso/heap x empty/sso/heap) 受控转移:
    //   sso↔sso 借临时区三方交换; sso↔heap 经临时区搬运对象; 其余交换编码与指针
    LCF_FORCE_INLINE void swap(define_void_any& other) noexcept
    {
#if defined(VOID_ANY_ENABLE_SSO)
        const bool this_sso = is_sso();
        const bool other_sso = other.is_sso();

#if INTPTR_MAX == INT64_MAX
        const vtable* this_vt = (this_sso && !is_inline_type_id()) ? get_vtable() : nullptr;
        const vtable* other_vt = (other_sso && !other.is_inline_type_id()) ? other.get_vtable() : nullptr;
        const bool this_inline = this_sso && is_inline_type_id();
        const bool other_inline = other_sso && other.is_inline_type_id();
        const bool this_trivial = is_trivially_copyable();
        const bool other_trivial = other.is_trivially_copyable();
        const uint8_t this_sz = get_encoded_size();
        const uint8_t other_sz = other.get_encoded_size();

        uintptr_t tmp_enc = vtable_sso_type_;
        vtable_sso_type_ = other.vtable_sso_type_;
        other.vtable_sso_type_ = tmp_enc;
#else
        const vtable* this_vt = this_sso ? get_vtable() : nullptr;
        const vtable* other_vt = other_sso ? other.get_vtable() : nullptr;
        const bool this_inline = false;
        const bool other_inline = false;
        const bool this_trivial = is_trivially_copyable();
        const bool other_trivial = other.is_trivially_copyable();
        const uint8_t this_sz = this_sso ? get_encoded_size() : uint8_t{0};
        const uint8_t other_sz = other_sso ? other.get_encoded_size() : uint8_t{0};

        const vtable* tmp_vt = vtable_;
        vtable_ = other.vtable_;
        other.vtable_ = tmp_vt;
        bool tmp_sso = is_sso_;
        is_sso_ = other.is_sso_;
        other.is_sso_ = tmp_sso;
#endif

        if (this_sso && other_sso)
        {
            if (this_trivial && other_trivial)
            {
                // 双方 trivially copyable: memcpy 三方交换
                alignas(SsoAlign) uint8_t tmp_buf[SsoSize];
                std::memcpy(tmp_buf, storage_.sso_data_, SsoSize);
                std::memcpy(storage_.sso_data_, other.storage_.sso_data_, SsoSize);
                std::memcpy(other.storage_.sso_data_, tmp_buf, SsoSize);
            }
            else
            {
                // 至少一方 non-trivially copyable: 用 move_to 三方交换
                // 本方 vtable 描述本方原数据, 对方 vtable 描述对方原数据
                // 内联类型走 memcpy (trivially copyable), 避免解引用 type_tag 伪指针
                alignas(SsoAlign) uint8_t tmp_buf[SsoSize];

                // 本方原数据 -> tmp
                if (this_inline)
                {
                    std::memcpy(tmp_buf, storage_.sso_data_, this_sz);
                }
                else if (this_vt && this_vt->move_to)
                {
                    this_vt->move_to(tmp_buf, storage_.sso_data_);
                }
                else
                {
                    std::memcpy(tmp_buf, storage_.sso_data_, this_sz);
                }

                // 对方原数据 -> 本方
                if (other_inline)
                {
                    std::memcpy(storage_.sso_data_, other.storage_.sso_data_, other_sz);
                }
                else if (other_vt && other_vt->move_to)
                {
                    other_vt->move_to(storage_.sso_data_, other.storage_.sso_data_);
                }
                else
                {
                    std::memcpy(storage_.sso_data_, other.storage_.sso_data_, other_sz);
                }

                // 临时区 (本方原数据) -> 对方
                if (this_inline)
                {
                    std::memcpy(other.storage_.sso_data_, tmp_buf, this_sz);
                }
                else if (this_vt && this_vt->move_to)
                {
                    this_vt->move_to(other.storage_.sso_data_, tmp_buf);
                }
                else
                {
                    std::memcpy(other.storage_.sso_data_, tmp_buf, this_sz);
                }
            }
        }
        else if (this_sso && !other_sso)
        {
            // 本方 SSO -> 对方 (原堆或空), 对方堆值 -> 本方
            if (!this_inline && this_vt && !this_vt->move_to && !this_trivial) [[unlikely]]
            {
                return;
            }
            alignas(SsoAlign) uint8_t tmp_buf[SsoSize];
            if (this_inline)
            {
                std::memcpy(tmp_buf, storage_.sso_data_, this_sz);
            }
            else if (this_vt && this_vt->move_to)
            {
                this_vt->move_to(tmp_buf, storage_.sso_data_);
            }
            else
            {
                std::memcpy(tmp_buf, storage_.sso_data_, this_sz);
            }

            void* other_ptr = other.storage_.ptr_;
            storage_.ptr_ = other_ptr;

            if (this_inline)
            {
                std::memcpy(other.storage_.sso_data_, tmp_buf, this_sz);
            }
            else if (this_vt && this_vt->move_to)
            {
                this_vt->move_to(other.storage_.sso_data_, tmp_buf);
            }
            else
            {
                std::memcpy(other.storage_.sso_data_, tmp_buf, this_sz);
            }
        }
        else if (!this_sso && other_sso)
        {
            // 对方 SSO -> 本方 (原堆或空), 本方堆值 -> 对方
            if (!other_inline && other_vt && !other_vt->move_to && !other_trivial) [[unlikely]]
            {
                return;
            }
            alignas(SsoAlign) uint8_t tmp_buf[SsoSize];
            if (other_inline)
            {
                std::memcpy(tmp_buf, other.storage_.sso_data_, other_sz);
            }
            else if (other_vt && other_vt->move_to)
            {
                other_vt->move_to(tmp_buf, other.storage_.sso_data_);
            }
            else
            {
                std::memcpy(tmp_buf, other.storage_.sso_data_, other_sz);
            }

            void* this_ptr = storage_.ptr_;
            other.storage_.ptr_ = this_ptr;

            if (other_inline)
            {
                std::memcpy(storage_.sso_data_, tmp_buf, other_sz);
            }
            else if (other_vt && other_vt->move_to)
            {
                other_vt->move_to(storage_.sso_data_, tmp_buf);
            }
            else
            {
                std::memcpy(storage_.sso_data_, tmp_buf, other_sz);
            }
        }
        else
        {
            // heap↔heap (含空): 编码与指针已交换, 完成
        }
#else
#if INTPTR_MAX == INT64_MAX
        uintptr_t tmp_enc = vtable_sso_type_;
        vtable_sso_type_ = other.vtable_sso_type_;
        other.vtable_sso_type_ = tmp_enc;
#else
        const vtable* tmp_vt = vtable_;
        vtable_ = other.vtable_;
        other.vtable_ = tmp_vt;
        bool tmp_sso = is_sso_;
        is_sso_ = other.is_sso_;
        other.is_sso_ = tmp_sso;
#endif
        void* tmp_p = ptr_;
        ptr_ = other.ptr_;
        other.ptr_ = tmp_p;
#endif
    }

    template<typename T>
        requires (!std::is_same_v<std::decay_t<T>, define_void_any>)
    LCF_FORCE_INLINE void copy_from(const T& object) noexcept
    {
        using DecayedT = std::decay_t<T>;
        static_assert(std::is_trivially_copyable_v<DecayedT>
                          || std::is_nothrow_copy_constructible_v<DecayedT>,
                      "define_void_any::copy_from requires nothrow copy constructible (or trivially copyable)");
        if (has_value_fast() && get_void_ptr() == static_cast<const void*>(std::addressof(object))) [[unlikely]]
        {
            DecayedT tmp{object};
            destroy_data();
            clear_metadata();
            construct_from(std::move(tmp));
            return;
        }
        destroy_data();
        [[maybe_unused]] constexpr bool trivial_dtor = std::is_trivially_destructible_v<DecayedT>;
        [[maybe_unused]] constexpr bool trivial_copy = std::is_trivially_copyable_v<DecayedT>;

#if defined(VOID_ANY_ENABLE_SSO)
        constexpr bool use_sso = sizeof(DecayedT) <= sso_buffer_size
                              && alignof(DecayedT) <= sso_alignment;
        if constexpr (use_sso)
        {
#if INTPTR_MAX == INT64_MAX
            if constexpr (use_inline_encoded_v<DecayedT>)
            {
                vtable_sso_type_ = get_inline_encoded<DecayedT>();
            }
            else
            {
                vtable_sso_type_ = get_sso_vtable_encoded<DecayedT>();
            }
#else
            set_encoded(&get_sso_vtable<DecayedT>(), true, trivial_dtor, trivial_copy,
                        static_cast<uint8_t>(sizeof(DecayedT)));
#endif
            if constexpr (std::is_trivially_copyable_v<DecayedT>)
            {
                std::memcpy(storage_.sso_data_, &object, sizeof(DecayedT));
            }
            else
            {
                new (storage_.sso_data_) DecayedT(object);
            }
            return;
        }
#endif
#if INTPTR_MAX == INT64_MAX
        vtable_sso_type_ = get_heap_vtable_encoded<DecayedT>();
#else
        set_encoded(&get_heap_vtable<DecayedT>(), false, trivial_dtor, trivial_copy, 0);
#endif
        void* new_ptr = void_any_allocate_aligned(sizeof(DecayedT), alignof(DecayedT));
        if (!new_ptr) [[unlikely]]
        {
#if INTPTR_MAX == INT64_MAX
            vtable_sso_type_ = 0;
#else
            vtable_ = nullptr;
#endif
            return;
        }
        if constexpr (std::is_trivially_copyable_v<DecayedT>)
        {
            std::memcpy(new_ptr, &object, sizeof(DecayedT));
        }
        else
        {
            new (new_ptr) DecayedT(object);
        }
#if defined(VOID_ANY_ENABLE_SSO)
        storage_.ptr_ = new_ptr;
#else
        ptr_ = new_ptr;
#endif
    }

    template<typename T>
        requires (!std::is_same_v<std::decay_t<T>, define_void_any>)
    LCF_FORCE_INLINE void move_from(T&& object) noexcept
    {
        using DecayedT = std::decay_t<T>;
        static_assert(std::is_trivially_copyable_v<DecayedT>
                          || std::is_nothrow_move_constructible_v<DecayedT>,
                      "define_void_any::move_from requires nothrow move constructible (or trivially copyable)");
        if (has_value_fast() && get_void_ptr() == static_cast<const void*>(std::addressof(object))) [[unlikely]]
        {
            DecayedT tmp{std::forward<T>(object)};
            destroy_data();
            clear_metadata();
            construct_from(std::move(tmp));
            return;
        }
        destroy_data();
        [[maybe_unused]] constexpr bool trivial_dtor = std::is_trivially_destructible_v<DecayedT>;
        [[maybe_unused]] constexpr bool trivial_copy = std::is_trivially_copyable_v<DecayedT>;

#if defined(VOID_ANY_ENABLE_SSO)
        constexpr bool use_sso = sizeof(DecayedT) <= sso_buffer_size
                              && alignof(DecayedT) <= sso_alignment;
        if constexpr (use_sso)
        {
#if INTPTR_MAX == INT64_MAX
            if constexpr (use_inline_encoded_v<DecayedT>)
            {
                vtable_sso_type_ = get_inline_encoded<DecayedT>();
            }
            else
            {
                vtable_sso_type_ = get_sso_vtable_encoded<DecayedT>();
            }
#else
            set_encoded(&get_sso_vtable<DecayedT>(), true, trivial_dtor, trivial_copy,
                        static_cast<uint8_t>(sizeof(DecayedT)));
#endif
            if constexpr (std::is_trivially_copyable_v<DecayedT>)
            {
                std::memcpy(storage_.sso_data_, &object, sizeof(DecayedT));
            }
            else
            {
                new (storage_.sso_data_) DecayedT(std::forward<T>(object));
            }
            return;
        }
#endif
#if INTPTR_MAX == INT64_MAX
        vtable_sso_type_ = get_heap_vtable_encoded<DecayedT>();
#else
        set_encoded(&get_heap_vtable<DecayedT>(), false, trivial_dtor, trivial_copy, 0);
#endif
        void* new_ptr = void_any_allocate_aligned(sizeof(DecayedT), alignof(DecayedT));
        if (!new_ptr) [[unlikely]]
        {
#if INTPTR_MAX == INT64_MAX
            vtable_sso_type_ = 0;
#else
            vtable_ = nullptr;
#endif
            return;
        }
        new (new_ptr) DecayedT(std::forward<T>(object));
#if defined(VOID_ANY_ENABLE_SSO)
        storage_.ptr_ = new_ptr;
#else
        ptr_ = new_ptr;
#endif
    }

    [[nodiscard]] LCF_FORCE_INLINE void* get_void() noexcept
    {
        return has_value_fast() ? get_void_ptr() : nullptr;
    }

    [[nodiscard]] LCF_FORCE_INLINE const void* get_void() const noexcept
    {
        return has_value_fast() ? get_void_ptr() : nullptr;
    }
};

// void_any: 唯一对外别名, 通用类型擦除容器
using void_any = define_void_any<56, 8>;
