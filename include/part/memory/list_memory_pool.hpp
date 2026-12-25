#pragma once

// =============================================================================
// list_memory_pool_new.hpp —— 可变大小块分配器（重写草稿，仅 临时/ 目录）

// =============================================================================

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <source_location>
#include <utility>

#include "../dense.hpp"
#include "../force_inline.hpp"
#include "../operating_message.hpp"
#include "memory_common.hpp"
#include "oom_handler.hpp"

template <typename Config>
class bitmap_view;

template <typename Config>
class const_bitmap_view;

namespace memory
{

struct list_pool_bitmap_config
{
    using word_type = std::uint64_t;
    static constexpr std::size_t inline_words = 1;
    static constexpr bool bounds_check = false;
    [[maybe_unused]] static constexpr bool use_avx2_scan = false;
};

class list_memory_pool
{
public:
    using size_type = std::size_t;

private:
    friend class layered_allocator;

    // ---------------------------------------------------------------------
    // 常量
    // ---------------------------------------------------------------------
    static constexpr std::size_t ALIGNMENT = base_alignment; // 16
    static constexpr std::size_t BLOCK_HEADER_SIZE = 16;
    static constexpr std::size_t MIN_BLOCK_SIZE = 32;       // 16 头 + 16 最小负载
    static constexpr std::size_t SEGMENT_ALIGN = 4096;
    static constexpr std::size_t SEGMENT_SIZE = 1u << 20;   // 基本段 1 MiB
    static constexpr std::size_t BIG_THRESHOLD = SEGMENT_SIZE / 2;
    static constexpr std::size_t SIZE_CLASS_COUNT = 32;
    static constexpr std::uint32_t SEGMENT_MAGIC = 0x5E6D5E67u;
    static constexpr std::uint32_t SEGMENT_KIND_NORMAL = 0;
    static constexpr std::uint32_t SEGMENT_KIND_DEDICATED = 1;
    static constexpr std::uint32_t BLOCK_INDEX_NONE = 0xFFFFFFFFu;
    static constexpr std::size_t BOOKKEEP_CAPACITY = 4096;
    static constexpr std::uint64_t DEBUG_CANARY = 0xDEADBEEFCAFEBABEull;

    // block_header::size_and_flags 的低 4 位借作 flags（size 按 16 对齐，
    // 低 4 位空闲）：bit0 used，bit1 last，bit2 对齐分配的 raw block（其
    // 用户地址不是块头+16，肉眼看不出归属，owns 必须拒绝）。
    static constexpr std::uint32_t BLOCK_USED = 1u << 0;
    static constexpr std::uint32_t BLOCK_LAST = 1u << 1;
    static constexpr std::uint32_t BLOCK_ALIGNED_RAW = 1u << 2;
    static constexpr std::uint32_t BLOCK_QUARANTINED = 1u << 3;
    static constexpr std::uint32_t BLOCK_FLAG_MASK =
        BLOCK_USED | BLOCK_LAST | BLOCK_ALIGNED_RAW | BLOCK_QUARANTINED;
    static constexpr std::size_t DEBUG_QUARANTINE_CAPACITY = 32;
    static constexpr std::size_t DEBUG_TAG_CAPACITY = 256;

    // ---------------------------------------------------------------------
    // block_header：16 字节，头部不存有效负载；size 含块头与负载（总长）
    // ---------------------------------------------------------------------
    struct alignas(16) block_header
    {
        std::uint32_t size_and_flags; // 高位=块总长（16 倍数），低 3 位 flags
        std::uint32_t prev_size;      // 前一个物理块的总长（0=段首块）
        std::uint32_t free_prev;      // 同段同大小类空闲链前驱的块索引（非指针）
        std::uint32_t free_next;      // 同段同大小类空闲链后继的块索引
    };
    static_assert(sizeof(block_header) == 16, "block_header must be 16 bytes");

    // ---------------------------------------------------------------------
    // segment_header：段首（16 对齐），其后是连续的 block 区。
    // free_head 只存块索引（相对段 base 的 offset >> 4），索引 0 不会落在
    // 块区（块区从 DATA_OFFSET 开始），NONE 用 0xFFFFFFFF。
    // ---------------------------------------------------------------------
    struct alignas(16) segment_header
    {
        char* base;
        std::size_t total_size;      // 整段字节数（含段头）
        std::size_t used_offset;     // 块区已格式化的终点（本实现始终 == total_size）
        std::size_t free_bytes;      // 段内空闲块总字节（含其块头）
        block_header* first_block;
        segment_header* next;        // 所有段的一条单链表（与目录并行保）
        std::size_t block_count;
        std::uint32_t magic;
        std::uint32_t kind;          // SEGMENT_KIND_NORMAL / SEGMENT_KIND_DEDICATED
        std::uint32_t free_head[SIZE_CLASS_COUNT];
        std::uint64_t free_nonempty; // 本段哪些大小类的桶非空（bitmap）
    };
    static_assert(sizeof(segment_header) % 16 == 0, "segment_header must be 16 aligned");

    static constexpr std::size_t DATA_OFFSET =
        (sizeof(segment_header) + ALIGNMENT - 1) & ~(ALIGNMENT - 1);

    struct aligned_record
    {
        void* user;
        block_header* block;
        std::size_t size;      // 调用方请求的字节数（不是块容量）
        std::size_t alignment;
    };

    // ---------------------------------------------------------------------
    // 数据成员
    // ---------------------------------------------------------------------
    dense<segment_header*> segments_; // 按 base 地址升序的段目录（二分用）
    segment_header* segment_head_{nullptr};
    mutable std::uint64_t nonempty_classes_word_{0}; // 全局：哪些大小类至少有一个段非空
    dense<aligned_record> aligned_allocations_;
    std::size_t reserved_bytes_{0};
    std::size_t live_bytes_{0};
    std::size_t peak_live_bytes_{0};
    std::size_t acquire_count_{0};
    std::size_t release_count_{0};
    std::size_t soft_delete_count_{0};
    std::size_t hard_delete_count_{0};
    bool debug_enabled_{false};
    std::size_t debug_bad_canary_{0};
    std::size_t debug_invalid_free_{0};
    block_header* debug_quarantine_[DEBUG_QUARANTINE_CAPACITY] = {};
    std::size_t debug_quarantine_count_{0};
    struct debug_tag_entry
    {
        void* ptr;
        const char* tag;
    };
    debug_tag_entry debug_tags_[DEBUG_TAG_CAPACITY] = {};
    std::size_t debug_tag_count_{0};

    // ---------------------------------------------------------------------
    // 小块辅助
    // ---------------------------------------------------------------------
    [[nodiscard]] static constexpr std::size_t block_size(const block_header* b) noexcept
    {
        return static_cast<std::size_t>(b->size_and_flags & ~BLOCK_FLAG_MASK);
    }

    [[nodiscard]] static constexpr bool block_is_used(const block_header* b) noexcept
    {
        return (b->size_and_flags & BLOCK_USED) != 0;
    }

    [[nodiscard]] static constexpr bool block_is_last(const block_header* b) noexcept
    {
        return (b->size_and_flags & BLOCK_LAST) != 0;
    }

    [[nodiscard]] static constexpr bool block_is_aligned_raw(const block_header* b) noexcept
    {
        return (b->size_and_flags & BLOCK_ALIGNED_RAW) != 0;
    }

    [[nodiscard]] static constexpr bool block_is_quarantined(const block_header* b) noexcept
    {
        return (b->size_and_flags & BLOCK_QUARANTINED) != 0;
    }

    [[nodiscard]] static constexpr std::size_t block_usable(const block_header* b) noexcept
    {
        return block_size(b) - BLOCK_HEADER_SIZE;
    }

    void debug_arm_canary(block_header* b) noexcept
    {
        if (!debug_enabled_ || block_usable(b) < sizeof(std::uint64_t))
            return;
        auto* const p = reinterpret_cast<std::uint64_t*>(
            reinterpret_cast<char*>(b) + BLOCK_HEADER_SIZE + block_usable(b) - sizeof(std::uint64_t));
        *p = DEBUG_CANARY;
    }

    [[nodiscard]] bool debug_canary_ok(const block_header* b) const noexcept
    {
        if (block_usable(b) < sizeof(std::uint64_t))
            return true;
        std::uint64_t value = 0;
        std::memcpy(&value, reinterpret_cast<const char*>(b) + BLOCK_HEADER_SIZE + block_usable(b) -
                               sizeof(std::uint64_t), sizeof(value));
        return value == DEBUG_CANARY;
    }

    void debug_tag_add(void* ptr, const char* tag) noexcept
    {
        if (!debug_enabled_ || ptr == nullptr || tag == nullptr || debug_tag_count_ >= DEBUG_TAG_CAPACITY)
            return;
        debug_tags_[debug_tag_count_++] = debug_tag_entry{ptr, tag};
    }

    void debug_tag_remove(void* ptr) noexcept
    {
        for (std::size_t i = 0; i < debug_tag_count_; ++i)
        {
            if (debug_tags_[i].ptr == ptr)
            {
                debug_tags_[i] = debug_tags_[--debug_tag_count_];
                return;
            }
        }
    }

    void debug_quarantine_push(block_header* b) noexcept
    {
        debug_quarantine_[debug_quarantine_count_++] = b;
        b->size_and_flags |= BLOCK_QUARANTINED;
    }

    void debug_quarantine_flush_all() noexcept
    {
        for (std::size_t i = 0; i < debug_quarantine_count_; ++i)
        {
            block_header* b = debug_quarantine_[i];
            b->size_and_flags &= ~BLOCK_QUARANTINED;
            if (segment_header* seg = find_segment_by_addr(b))
                bucket_push(seg, b);
        }
        debug_quarantine_count_ = 0;
    }

    [[nodiscard]] static block_header* block_after(block_header* b) noexcept
    {
        if (block_is_last(b))
            return nullptr;
        return reinterpret_cast<block_header*>(reinterpret_cast<char*>(b) + block_size(b));
    }

    [[nodiscard]] static block_header* block_before(block_header* b) noexcept
    {
        if (b->prev_size == 0)
            return nullptr;
        return reinterpret_cast<block_header*>(reinterpret_cast<char*>(b) - b->prev_size);
    }

    // 块总长 -> 大小类。class c 覆盖 [32<<c, 64<<c)。
    [[nodiscard]] static std::size_t size_class_for_block_size(std::size_t block_bytes) noexcept
    {
        if (block_bytes <= MIN_BLOCK_SIZE)
            return 0;
        const unsigned w = static_cast<unsigned>(std::bit_width(block_bytes - 1));
        if (w < 5)
            return 0;
        const std::size_t cls = static_cast<std::size_t>(w - 5);
        return cls < SIZE_CLASS_COUNT ? cls : SIZE_CLASS_COUNT - 1;
    }

    [[nodiscard]] static std::uint32_t block_index_of(const segment_header* seg,
                                                      const block_header* b) noexcept
    {
        return static_cast<std::uint32_t>(
            (reinterpret_cast<const char*>(b) - seg->base) >> 4);
    }

    [[nodiscard]] static block_header* block_at_index(const segment_header* seg,
                                                      std::uint32_t index) noexcept
    {
        return reinterpret_cast<block_header*>(seg->base + (static_cast<std::size_t>(index) << 4));
    }

    // ---------------------------------------------------------------------
    // 段目录：按 base 排序的 dense<segment*>，owns/contains 二分
    // ---------------------------------------------------------------------
    [[nodiscard]] segment_header* find_segment_by_addr(const void* ptr) const noexcept
    {
        if (ptr == nullptr)
            return nullptr;
        const auto addr = reinterpret_cast<std::uintptr_t>(ptr);
        std::size_t lo = 0;
        std::size_t hi = segments_.size();
        while (lo < hi)
        {
            const std::size_t mid = lo + (hi - lo) / 2;
            const auto base = reinterpret_cast<std::uintptr_t>(segments_[mid]->base);
            if (base <= addr)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo == 0)
            return nullptr;
        segment_header* seg = segments_[lo - 1];
        const auto base = reinterpret_cast<std::uintptr_t>(seg->base);
        if (addr < base || addr >= base + seg->total_size)
            return nullptr;
        return seg;
    }

    [[nodiscard]] std::size_t segment_index_of(const segment_header* seg) const noexcept
    {
        const auto target = reinterpret_cast<std::uintptr_t>(seg->base);
        std::size_t lo = 0;
        std::size_t hi = segments_.size();
        while (lo < hi)
        {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (reinterpret_cast<std::uintptr_t>(segments_[mid]->base) < target)
                lo = mid + 1;
            else
                hi = mid;
        }
        return lo;
    }

    void insert_segment_dir(segment_header* seg) noexcept
    {
        const std::size_t idx = segment_index_of(seg);
        segments_.emplace(segments_.begin() + idx, seg);
    }

    void erase_segment_dir(segment_header* seg) noexcept
    {
        const std::size_t idx = segment_index_of(seg);
        if (idx < segments_.size() && segments_[idx] == seg)
            segments_.erase(segments_.begin() + idx, segments_.begin() + idx + 1);
    }

    void link_segment_list(segment_header* seg) noexcept
    {
        seg->next = segment_head_;
        segment_head_ = seg;
    }

    void unlink_segment_list(segment_header* seg) noexcept
    {
        if (segment_head_ == seg)
        {
            segment_head_ = seg->next;
            return;
        }
        for (segment_header* p = segment_head_; p != nullptr; p = p->next)
        {
            if (p->next == seg)
            {
                p->next = seg->next;
                return;
            }
        }
    }

    // ---------------------------------------------------------------------
    // 空闲桶：每段按大小类一条块索引链 + free_nonempty bitmap
    // ---------------------------------------------------------------------
    void refresh_global_class_bit(std::size_t cls) noexcept
    {
        bool any = false;
        for (std::size_t i = 0; i < segments_.size(); ++i)
        {
            if ((segments_[i]->free_nonempty >> cls) & 1u)
            {
                any = true;
                break;
            }
        }
        if (any)
            nonempty_classes_word_ |= (std::uint64_t{1} << cls);
        else
            nonempty_classes_word_ &= ~(std::uint64_t{1} << cls);
    }

    void bucket_push(segment_header* seg, block_header* b) noexcept
    {
        const std::size_t cls = size_class_for_block_size(block_size(b));
        const std::uint32_t idx = block_index_of(seg, b);
        const std::uint32_t old = seg->free_head[cls];
        b->free_prev = BLOCK_INDEX_NONE;
        b->free_next = old;
        if (old != BLOCK_INDEX_NONE)
            block_at_index(seg, old)->free_prev = idx;
        seg->free_head[cls] = idx;
        seg->free_nonempty |= (std::uint64_t{1} << cls);
        nonempty_classes_word_ |= (std::uint64_t{1} << cls);
        seg->free_bytes += block_size(b);
    }

    void bucket_remove(segment_header* seg, block_header* b) noexcept
    {
        const std::size_t cls = size_class_for_block_size(block_size(b));
        const std::uint32_t prev = b->free_prev;
        const std::uint32_t next = b->free_next;
        if (prev != BLOCK_INDEX_NONE)
            block_at_index(seg, prev)->free_next = next;
        else
            seg->free_head[cls] = next;
        if (next != BLOCK_INDEX_NONE)
            block_at_index(seg, next)->free_prev = prev;
        b->free_prev = BLOCK_INDEX_NONE;
        b->free_next = BLOCK_INDEX_NONE;
        if (seg->free_head[cls] == BLOCK_INDEX_NONE)
        {
            seg->free_nonempty &= ~(std::uint64_t{1} << cls);
            refresh_global_class_bit(cls);
        }
        seg->free_bytes -= block_size(b);
    }

    [[nodiscard]] static bool segment_class_nonempty(const segment_header* seg,
                                                    std::size_t cls) noexcept
    {
        return ((seg->free_nonempty >> cls) & 1u) != 0;
    }

    // 从大小类 cls 起找全局下一个非空类；用 bitmap_view::find_next。
    [[nodiscard]] std::size_t next_nonempty_class(std::size_t from) const noexcept;
    [[nodiscard]] bitmap_view<list_pool_bitmap_config> nonempty_view() const noexcept;

    [[nodiscard]] block_header* find_fit(std::size_t need,
                                         segment_header** out_seg) const noexcept
    {
        std::size_t cls = size_class_for_block_size(need);
        cls = next_nonempty_class(cls);
        while (cls < SIZE_CLASS_COUNT)
        {
            for (std::size_t i = 0; i < segments_.size(); ++i)
            {
                segment_header* seg = segments_[i];
                if (!segment_class_nonempty(seg, cls))
                    continue;
                std::uint32_t idx = seg->free_head[cls];
                while (idx != BLOCK_INDEX_NONE)
                {
                    block_header* b = block_at_index(seg, idx);
                    if (block_size(b) >= need)
                    {
                        *out_seg = seg;
                        return b;
                    }
                    idx = b->free_next;
                }
            }
            cls = next_nonempty_class(cls + 1);
        }
        return nullptr;
    }

    // 从桶里拿出的块 b（已 bucket_remove）：按 need 切分，余块放回桶，
    // b 标记 used 并返回。
    block_header* carve_used(segment_header* seg, block_header* b,
                             std::size_t need) noexcept
    {
        const std::size_t old = block_size(b);
        const bool was_last = block_is_last(b);
        bucket_remove(seg, b);
        if (old >= need + MIN_BLOCK_SIZE)
        {
            block_header* rem = reinterpret_cast<block_header*>(
                reinterpret_cast<char*>(b) + need);
            rem->size_and_flags = static_cast<std::uint32_t>(old - need) |
                                  (was_last ? BLOCK_LAST : 0u);
            rem->prev_size = static_cast<std::uint32_t>(need);
            rem->free_prev = BLOCK_INDEX_NONE;
            rem->free_next = BLOCK_INDEX_NONE;
            if (!was_last)
            {
                block_header* after = reinterpret_cast<block_header*>(
                    reinterpret_cast<char*>(b) + old);
                after->prev_size = static_cast<std::uint32_t>(old - need);
            }
            b->size_and_flags = static_cast<std::uint32_t>(need) | BLOCK_USED;
            ++seg->block_count;
            bucket_push(seg, rem);
        }
        else
        {
            b->size_and_flags = static_cast<std::uint32_t>(old) | BLOCK_USED |
                                (was_last ? BLOCK_LAST : 0u);
        }
        return b;
    }

    // ---------------------------------------------------------------------
    // 段创建/销毁
    // ---------------------------------------------------------------------
    segment_header* new_os_segment(std::size_t total, std::uint32_t kind) noexcept
    {
        void* raw = ::operator new(total, std::align_val_t{SEGMENT_ALIGN}, std::nothrow);
        if (raw == nullptr)
        {
            (void)handle_oom_recoverable(total, "list_memory_pool::new_os_segment");
            return nullptr;
        }
        auto* seg = static_cast<segment_header*>(raw);
        std::memset(seg, 0, sizeof(segment_header));
        for (std::size_t c = 0; c < SIZE_CLASS_COUNT; ++c)
            seg->free_head[c] = BLOCK_INDEX_NONE;
        seg->base = static_cast<char*>(raw);
        seg->total_size = total;
        seg->used_offset = total;
        seg->block_count = 1;
        seg->magic = SEGMENT_MAGIC;
        seg->kind = kind;
        seg->first_block = reinterpret_cast<block_header*>(seg->base + DATA_OFFSET);
        const std::size_t block_bytes = total - DATA_OFFSET;
        block_header* b = seg->first_block;
        b->size_and_flags = static_cast<std::uint32_t>(block_bytes) | BLOCK_LAST;
        b->prev_size = 0;
        b->free_prev = BLOCK_INDEX_NONE;
        b->free_next = BLOCK_INDEX_NONE;
        seg->free_bytes = 0;
        link_segment_list(seg);
        insert_segment_dir(seg);
        reserved_bytes_ += total;
        bucket_push(seg, b);
        return seg;
    }

    void destroy_segment(segment_header* seg) noexcept
    {
        erase_segment_dir(seg);
        unlink_segment_list(seg);
        reserved_bytes_ -= seg->total_size;
        ::operator delete(seg->base, std::align_val_t{SEGMENT_ALIGN});
    }

    // 新建 normal 段后从中分块
    block_header* allocate_block_from_new_segment(std::size_t need,
                                                   segment_header** out_seg) noexcept
    {
        segment_header* seg = new_os_segment(SEGMENT_SIZE, SEGMENT_KIND_NORMAL);
        if (seg == nullptr)
            return nullptr;
        block_header* b = seg->first_block;
        if (block_size(b) < need)
            return nullptr; // 理论不可能：need<=BIG_THRESHOLD
        *out_seg = seg;
        return b;
    }

    block_header* allocate_block(std::size_t need, segment_header** out_seg) noexcept
    {
        for (;;)
        {
            block_header* hit = find_fit(need, out_seg);
            if (hit != nullptr)
                return hit;
            segment_header* seg = nullptr;
            block_header* b = allocate_block_from_new_segment(need, &seg);
            if (b == nullptr)
                return nullptr;
            if (block_size(b) >= need)
            {
                // 新段的整块就在桶里，按常规 find_fit 走 carve（会先从桶摘）
                *out_seg = seg;
                return b;
            }
        }
    }

    block_header* allocate_dedicated(std::size_t need, segment_header** out_seg) noexcept
    {
        const std::size_t total = DATA_OFFSET + need;
        segment_header* seg = new_os_segment(total, SEGMENT_KIND_DEDICATED);
        if (seg == nullptr)
            return nullptr;
        *out_seg = seg;
        return seg->first_block;
    }

    // ---------------------------------------------------------------------
    // 申请/归还核心
    // ---------------------------------------------------------------------
    void account_acquire(std::size_t usable) noexcept
    {
        live_bytes_ += usable;
        if (live_bytes_ > peak_live_bytes_)
            peak_live_bytes_ = live_bytes_;
        ++acquire_count_;
    }

    [[nodiscard]] void* acquire_block_bytes(std::size_t bytes) noexcept
    {
        if (bytes == 0)
            return nullptr;
        // 算术溢出守卫: 请求连同块头与对齐都无法用 size_t 表示 → 防御性返回空 (非 OOM, 不通知)
        if (bytes > std::numeric_limits<std::size_t>::max() - BLOCK_HEADER_SIZE - ALIGNMENT)
            return nullptr;
        if (bytes > static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max()) -
                        BLOCK_HEADER_SIZE - ALIGNMENT)
        {
            // 超出 32 位块头可表示范围: 统一 OOM 漏斗 (有钩子通知后返回空, 无钩子致命)
            (void)handle_oom_recoverable(bytes, "list_memory_pool::acquire");
            return nullptr;
        }
        const std::size_t rounded = (bytes + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
        std::size_t need = rounded + BLOCK_HEADER_SIZE;
        if (need < MIN_BLOCK_SIZE)
            need = MIN_BLOCK_SIZE;

        segment_header* seg = nullptr;
        block_header* b = nullptr;
        if (need > BIG_THRESHOLD)
            b = allocate_dedicated(need, &seg);
        else
            b = allocate_block(need, &seg);

        if (b == nullptr)
            return nullptr;

        // allocate_block 从 find_fit 返回的块还在桶里；carve_used 负责摘链。
        if (block_is_used(b) == false && (need <= BIG_THRESHOLD))
        {
            // find_fit 命中已入桶的块（新段块也已 bucket_push）。
            b = carve_used(seg, b, need);
        }
        else if (need > BIG_THRESHOLD)
        {
            // dedicated 新段里整块：先从桶摘，再直接标 used。
            bucket_remove(seg, b);
            b->size_and_flags = static_cast<std::uint32_t>(need) | BLOCK_USED | BLOCK_LAST;
        }

        // 已分配块借用 free_prev 存“请求字节数”：size_of 对普通块报请求值
        // （兼容旧 big_block_header::user_size 的语义），块容量用 usable_size。
        b->free_prev = static_cast<std::uint32_t>(bytes);
        account_acquire(block_usable(b));
        debug_arm_canary(b);
        return reinterpret_cast<char*>(b) + BLOCK_HEADER_SIZE;
    }

    // 释放块；调用方已把块标为 used，此处负责统计与合并/归段。
    void release_block(block_header* b, bool hard) noexcept
    {
        segment_header* seg = find_segment_by_addr(b);
        if (seg == nullptr)
            return;
        const std::size_t usable = block_usable(b);
        if (debug_enabled_)
        {
            if (!debug_canary_ok(b))
                ++debug_bad_canary_;
            std::memset(reinterpret_cast<char*>(b) + BLOCK_HEADER_SIZE, 0xDD, usable);
        }
        live_bytes_ -= usable;
        ++release_count_;
        if (hard)
            ++hard_delete_count_;
        else
            ++soft_delete_count_;

        if (hard && seg->kind == SEGMENT_KIND_DEDICATED)
        {
            destroy_segment(seg);
            return;
        }

        b->size_and_flags &= ~(BLOCK_USED | BLOCK_ALIGNED_RAW);

        // 与前一个空闲块合并
        block_header* cur = b;
        if (cur->prev_size != 0)
        {
            block_header* p = block_before(cur);
            if (!block_is_used(p) && !block_is_quarantined(p))
            {
                bucket_remove(seg, p);
                const std::size_t combined = block_size(p) + block_size(cur);
                const bool last = block_is_last(cur);
                p->size_and_flags = static_cast<std::uint32_t>(combined) |
                                    (last ? BLOCK_LAST : 0u);
                if (!last)
                    block_after(p)->prev_size = static_cast<std::uint32_t>(combined);
                --seg->block_count;
                cur = p;
            }
        }
        // 与后一个空闲块合并
        if (!block_is_last(cur))
        {
            block_header* n = block_after(cur);
            if (!block_is_used(n) && !block_is_quarantined(n))
            {
                bucket_remove(seg, n);
                const std::size_t combined = block_size(cur) + block_size(n);
                const bool last = block_is_last(n);
                cur->size_and_flags = static_cast<std::uint32_t>(combined) |
                                      (last ? BLOCK_LAST : 0u);
                if (!last)
                    block_after(cur)->prev_size = static_cast<std::uint32_t>(combined);
                --seg->block_count;
            }
        }
        if (debug_enabled_)
        {
            if (debug_quarantine_count_ >= DEBUG_QUARANTINE_CAPACITY)
                debug_quarantine_flush_all();
            debug_quarantine_push(cur);
            return;
        }
        bucket_push(seg, cur);
    }

    // 精确按用户地址找块（只认用户区起点）。把用户地址当作块头+16 比对。
    [[nodiscard]] block_header* find_block_by_user(const void* ptr) const noexcept
    {
        segment_header* seg = find_segment_by_addr(ptr);
        if (seg == nullptr)
            return nullptr;
        const char* const target = static_cast<const char*>(ptr);
        const char* p = seg->base + DATA_OFFSET;
        const char* const end = seg->base + seg->total_size;
        while (p < end)
        {
            block_header* b = reinterpret_cast<block_header*>(const_cast<char*>(p));
            const std::size_t sz = block_size(b);
            if (sz < MIN_BLOCK_SIZE || (sz & (ALIGNMENT - 1)) != 0 || p + sz > end)
                return nullptr;
            if (p + BLOCK_HEADER_SIZE == target)
                return b;
            p += sz;
        }
        return nullptr;
    }

    // ---------------------------------------------------------------------
    // aligned_allocations_（旧 aligned_record 的小型排序目录）
    // ---------------------------------------------------------------------
    [[nodiscard]] const aligned_record* find_aligned(const void* user) const noexcept
    {
        std::size_t lo = 0;
        std::size_t hi = aligned_allocations_.size();
        const auto key = reinterpret_cast<std::uintptr_t>(user);
        while (lo < hi)
        {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (reinterpret_cast<std::uintptr_t>(aligned_allocations_[mid].user) < key)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo < aligned_allocations_.size() && aligned_allocations_[lo].user == user)
            return &aligned_allocations_[lo];
        return nullptr;
    }

    void register_aligned(void* user, block_header* block, std::size_t bytes,
                          std::size_t alignment) noexcept
    {
        std::size_t lo = 0;
        std::size_t hi = aligned_allocations_.size();
        const auto key = reinterpret_cast<std::uintptr_t>(user);
        while (lo < hi)
        {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (reinterpret_cast<std::uintptr_t>(aligned_allocations_[mid].user) < key)
                lo = mid + 1;
            else
                hi = mid;
        }
        aligned_record rec{user, block, bytes, alignment};
        aligned_allocations_.emplace(aligned_allocations_.begin() + lo, rec);
    }

    bool unregister_aligned(void* user) noexcept
    {
        const aligned_record* rec = find_aligned(user);
        if (rec == nullptr)
            return false;
        const std::size_t idx = static_cast<std::size_t>(rec - &aligned_allocations_[0]);
        aligned_allocations_.erase(aligned_allocations_.begin() + idx,
                                   aligned_allocations_.begin() + idx + 1);
        return true;
    }

    // ---------------------------------------------------------------------
    // 按最小尺寸校验的释放（soft_delete_sized 等）
    // ---------------------------------------------------------------------
    template <std::size_t MinSize>
    bool release_validated(void* ptr, bool hard) noexcept
    {
        if (ptr == nullptr)
            return false;
        const aligned_record* rec = find_aligned(ptr);
        if (rec != nullptr)
        {
            if (rec->size < MinSize)
                return false;
            block_header* b = rec->block;
            if (!block_is_used(b) || !block_is_aligned_raw(b))
            {
                if (debug_enabled_)
                    ++debug_invalid_free_;
                return false;
            }
            unregister_aligned(ptr);
            release_block(b, hard);
            debug_tag_remove(ptr);
            return true;
        }
        block_header* b = find_block_by_user(ptr);
        if (b == nullptr || !block_is_used(b) || block_is_aligned_raw(b))
        {
            if (debug_enabled_)
                ++debug_invalid_free_;
            return false;
        }
        if (block_usable(b) < MinSize)
            return false;
        release_block(b, hard);
        debug_tag_remove(ptr);
        return true;
    }

public:
    // ---------------------------------------------------------------------
    // 生命周期：构造/析构/拷贝禁/移动/swap
    // ---------------------------------------------------------------------
    list_memory_pool() noexcept
        : segments_(BOOKKEEP_CAPACITY), aligned_allocations_(BOOKKEEP_CAPACITY)
    {
    }

    ~list_memory_pool() noexcept
    {
        release_all();
    }

    list_memory_pool(const list_memory_pool&) = delete;
    list_memory_pool& operator=(const list_memory_pool&) = delete;

    list_memory_pool(list_memory_pool&& other) noexcept
        : segments_(BOOKKEEP_CAPACITY), aligned_allocations_(BOOKKEEP_CAPACITY)
    {
        swap(other);
    }

    list_memory_pool& operator=(list_memory_pool&& other) noexcept
    {
        if (this != &other)
        {
            release_all();
            swap(other);
        }
        return *this;
    }

    void swap(list_memory_pool& other) noexcept
    {
        segments_.swap(other.segments_);
        std::swap(segment_head_, other.segment_head_);
        std::swap(nonempty_classes_word_, other.nonempty_classes_word_);
        aligned_allocations_.swap(other.aligned_allocations_);
        std::swap(reserved_bytes_, other.reserved_bytes_);
        std::swap(live_bytes_, other.live_bytes_);
        std::swap(peak_live_bytes_, other.peak_live_bytes_);
        std::swap(acquire_count_, other.acquire_count_);
        std::swap(release_count_, other.release_count_);
        std::swap(soft_delete_count_, other.soft_delete_count_);
        std::swap(hard_delete_count_, other.hard_delete_count_);
        std::swap(debug_enabled_, other.debug_enabled_);
        std::swap(debug_bad_canary_, other.debug_bad_canary_);
        std::swap(debug_invalid_free_, other.debug_invalid_free_);
        std::swap(debug_quarantine_count_, other.debug_quarantine_count_);
        for (std::size_t i = 0; i < DEBUG_QUARANTINE_CAPACITY; ++i)
            std::swap(debug_quarantine_[i], other.debug_quarantine_[i]);
        std::swap(debug_tag_count_, other.debug_tag_count_);
        for (std::size_t i = 0; i < DEBUG_TAG_CAPACITY; ++i)
            std::swap(debug_tags_[i], other.debug_tags_[i]);
    }

    // ---------------------------------------------------------------------
    // acquire 系列
    // ---------------------------------------------------------------------
    [[nodiscard]] void* acquire(std::size_t bytes) noexcept
    {
        return acquire_block_bytes(bytes);
    }

    [[nodiscard]] void* acquire(std::size_t bytes, operating_message& error,
                                std::source_location site = std::source_location::current())
    {
        void* p = acquire(bytes);
        if (p == nullptr)
            error.write_failure(om_err_out_of_memory.code, msg_level::error, site);
        return p;
    }

    template <std::size_t Size>
    [[nodiscard]] void* acquire_sized() noexcept
    {
        static_assert(Size > 0, "acquire_sized<Size> requires Size > 0");
        return acquire(Size);
    }

    template <std::size_t Size>
    [[nodiscard]] void* acquire_sized(operating_message& error,
                                      std::source_location site = std::source_location::current())
    {
        void* p = acquire_sized<Size>();
        if (p == nullptr)
            error.write_failure(om_err_out_of_memory.code, msg_level::error, site);
        return p;
    }

    [[nodiscard]] void* acquire_zeroed(std::size_t bytes) noexcept
    {
        void* p = acquire(bytes);
        if (p != nullptr)
            std::memset(p, 0, bytes);
        return p;
    }

    [[nodiscard]] void* acquire_aligned(std::size_t bytes, std::size_t alignment) noexcept
    {
        if (bytes == 0 || alignment == 0)
            return nullptr;
        if ((alignment & (alignment - 1)) != 0)
            return nullptr;
        if (alignment < ALIGNMENT)
            alignment = ALIGNMENT;
        if (bytes > std::numeric_limits<std::size_t>::max() - sizeof(void*) - alignment)
            return nullptr;
        const std::size_t raw_sum = bytes + alignment + sizeof(void*);
        if (raw_sum > std::numeric_limits<std::size_t>::max() - (ALIGNMENT - 1))
            return nullptr;
        const std::size_t raw_size = (raw_sum + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
        if (aligned_allocations_.size() >= BOOKKEEP_CAPACITY)
            return nullptr;

        void* raw_user = acquire_block_bytes(raw_size);
        if (raw_user == nullptr)
            return nullptr;
        block_header* raw_block = reinterpret_cast<block_header*>(
            static_cast<char*>(raw_user) - BLOCK_HEADER_SIZE);
        raw_block->size_and_flags |= BLOCK_ALIGNED_RAW;

        const auto raw_addr = reinterpret_cast<std::uintptr_t>(raw_user) + sizeof(void*);
        const auto user_addr = (raw_addr + alignment - 1) & ~(alignment - 1);
        void* user = reinterpret_cast<void*>(user_addr);
        *reinterpret_cast<void**>(static_cast<char*>(user) - sizeof(void*)) = raw_block;
        register_aligned(user, raw_block, bytes, alignment);
        return user;
    }

    [[nodiscard]] void* acquire(std::size_t bytes, std::size_t alignment) noexcept
    {
        return acquire_aligned(bytes, alignment);
    }

    template <typename T, typename... Args>
    [[nodiscard]] T* create(Args&&... args) noexcept
    {
        void* mem = nullptr;
        if constexpr (alignof(T) > ALIGNMENT)
            mem = acquire_aligned(sizeof(T), alignof(T));
        else
            mem = acquire_sized<sizeof(T)>();
        if (mem == nullptr)
            return nullptr;
        return new (mem) T(std::forward<Args>(args)...);
    }

    template <typename T>
    void dispose(T* ptr) noexcept
    {
        if (ptr != nullptr)
            ptr->~T();
    }

    // ---------------------------------------------------------------------
    // delete 系列
    // ---------------------------------------------------------------------
    bool soft_delete(void* ptr) noexcept
    {
        return release_validated<0>(ptr, false);
    }

    bool hard_delete(void* ptr) noexcept
    {
        return release_validated<0>(ptr, true);
    }

    bool soft_delete(void* ptr, operating_message& error,
                     std::source_location site = std::source_location::current())
    {
        const bool ok = soft_delete(ptr);
        if (!ok)
            error.write_failure(ptr == nullptr ? om_err_null_pointer.code
                                               : om_err_not_found.code,
                                msg_level::warn, site);
        return ok;
    }

    bool hard_delete(void* ptr, operating_message& error,
                     std::source_location site = std::source_location::current())
    {
        const bool ok = hard_delete(ptr);
        if (!ok)
            error.write_failure(ptr == nullptr ? om_err_null_pointer.code
                                               : om_err_not_found.code,
                                msg_level::warn, site);
        return ok;
    }

    template <std::size_t Size>
    bool soft_delete_sized(void* ptr) noexcept
    {
        return release_validated<Size>(ptr, false);
    }

    template <std::size_t Size>
    bool hard_delete_sized(void* ptr) noexcept
    {
        return release_validated<Size>(ptr, true);
    }

    // ---------------------------------------------------------------------
    // 查询
    // ---------------------------------------------------------------------
    [[nodiscard]] bool owns(const void* ptr) const noexcept
    {
        if (ptr == nullptr)
            return false;
        if (find_aligned(ptr) != nullptr)
            return true;
        block_header* b = find_block_by_user(ptr);
        if (b == nullptr || !block_is_used(b) || block_is_aligned_raw(b))
            return false;
        return true;
    }

    [[nodiscard]] std::size_t size_of(const void* ptr) const noexcept
    {
        if (ptr == nullptr)
            return 0;
        const aligned_record* rec = find_aligned(ptr);
        if (rec != nullptr)
            return rec->size;
        block_header* b = find_block_by_user(ptr);
        if (b == nullptr || !block_is_used(b) || block_is_aligned_raw(b))
            return 0;
        return static_cast<std::size_t>(b->free_prev);
    }

    [[nodiscard]] std::size_t usable_size(const void* ptr) const noexcept
    {
        if (ptr == nullptr)
            return 0;
        const aligned_record* rec = find_aligned(ptr);
        if (rec != nullptr)
            return rec->size;
        block_header* b = find_block_by_user(ptr);
        if (b == nullptr || !block_is_used(b) || block_is_aligned_raw(b))
            return 0;
        return block_usable(b);
    }

    [[nodiscard]] bool contains(const void* ptr) const noexcept
    {
        if (find_segment_by_addr(ptr) != nullptr)
            return true;
        return false;
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return live_bytes_ == 0;
    }

    [[nodiscard]] memory_stats stats() const noexcept
    {
        memory_stats s{};
        s.reserved_bytes = reserved_bytes_;
        s.live_bytes = live_bytes_;
        s.reusable_bytes = reusable_bytes();
        s.peak_live_bytes = peak_live_bytes_;
        s.acquire_count = acquire_count_;
        s.release_count = release_count_;
        s.soft_delete_count = soft_delete_count_;
        s.hard_delete_count = hard_delete_count_;
        return s;
    }

    [[nodiscard]] std::size_t reusable_bytes() const noexcept
    {
        std::size_t total = 0;
        for (std::size_t i = 0; i < segments_.size(); ++i)
        {
            const segment_header* seg = segments_[i];
            const char* p = seg->base + DATA_OFFSET;
            const char* const end = seg->base + seg->total_size;
            while (p < end)
            {
                const block_header* b = reinterpret_cast<const block_header*>(p);
                const std::size_t sz = block_size(b);
                if (sz < MIN_BLOCK_SIZE || (sz & (ALIGNMENT - 1)) != 0 || p + sz > end)
                    break;
                if (!block_is_used(b))
                    total += block_usable(b);
                p += sz;
            }
        }
        return total;
    }

    // ---------------------------------------------------------------------
    // 容量
    // ---------------------------------------------------------------------
    void increase_capacity(std::size_t bytes) noexcept
    {
        if (bytes == 0 || bytes <= reserved_bytes_)
            return;
        while (reserved_bytes_ < bytes)
        {
            if (new_os_segment(SEGMENT_SIZE, SEGMENT_KIND_NORMAL) == nullptr)
                break;
        }
    }

    void reduce_capacity(std::size_t target) noexcept
    {
        if (target >= reserved_bytes_)
            return;
        for (;;)
        {
            if (reserved_bytes_ <= target)
                break;
            bool removed = false;
            for (std::size_t i = 0; i < segments_.size(); ++i)
            {
                segment_header* seg = segments_[i];
                bool has_used = false;
                const char* p = seg->base + DATA_OFFSET;
                const char* const end = seg->base + seg->total_size;
                while (p < end)
                {
                    const block_header* b = reinterpret_cast<const block_header*>(p);
                    const std::size_t sz = block_size(b);
                    if (sz < MIN_BLOCK_SIZE || p + sz > end)
                        break;
                    if (block_is_used(b))
                    {
                        has_used = true;
                        break;
                    }
                    p += sz;
                }
                if (!has_used)
                {
                    destroy_segment(seg);
                    removed = true;
                    break; // 重新从头扫（目录已变）
                }
            }
            if (!removed)
                break;
        }
    }

    // ---------------------------------------------------------------------
    // resize
    // ---------------------------------------------------------------------
    bool resize_inplace(void* ptr, std::size_t old_bytes, std::size_t new_bytes) noexcept
    {
        if (ptr == nullptr || new_bytes == 0)
            return false;
        const std::size_t available = size_of(ptr);
        if (available == 0 || old_bytes > available)
            return false;
        if (find_aligned(ptr) != nullptr)
            return false;
        block_header* b = find_block_by_user(ptr);
        if (b == nullptr || !block_is_used(b))
            return false;
        if (new_bytes <= available)
            return true; // 收缩/原地：旧实现语义只改逻辑大小，不动块
        return false;
    }

    void* resize(void* ptr, std::size_t old_bytes, std::size_t new_bytes) noexcept
    {
        if (new_bytes == 0)
        {
            soft_delete(ptr);
            return nullptr;
        }
        if (ptr == nullptr)
            return acquire(new_bytes);
        if (resize_inplace(ptr, old_bytes, new_bytes))
            return ptr;
        std::size_t alignment = ALIGNMENT;
        const aligned_record* rec = find_aligned(ptr);
        if (rec != nullptr)
            alignment = rec->alignment;
        void* next = (alignment > ALIGNMENT) ? acquire_aligned(new_bytes, alignment)
                                              : acquire(new_bytes);
        if (next == nullptr)
            return nullptr;
        const std::size_t old_size = size_of(ptr);
        const std::size_t copy_size = old_size < new_bytes ? old_size : new_bytes;
        std::memcpy(next, ptr, copy_size);
        soft_delete(ptr);
        return next;
    }

    // ---------------------------------------------------------------------
    // 诊断/遍历/重置
    // ---------------------------------------------------------------------
    template <typename Fn>
    void iterate_free(Fn&& fn) const noexcept
    {
        for (std::size_t i = 0; i < segments_.size(); ++i)
        {
            const segment_header* seg = segments_[i];
            const char* p = seg->base + DATA_OFFSET;
            const char* const end = seg->base + seg->total_size;
            while (p < end)
            {
                const block_header* b = reinterpret_cast<const block_header*>(p);
                const std::size_t sz = block_size(b);
                if (sz < MIN_BLOCK_SIZE || p + sz > end)
                    break;
                if (!block_is_used(b))
                    fn(reinterpret_cast<void*>(const_cast<char*>(p) + BLOCK_HEADER_SIZE),
                       block_usable(b));
                p += sz;
            }
        }
    }

    void reset_stats() noexcept
    {
        acquire_count_ = 0;
        release_count_ = 0;
        soft_delete_count_ = 0;
        hard_delete_count_ = 0;
        debug_bad_canary_ = 0;
        debug_invalid_free_ = 0;
        debug_quarantine_count_ = 0;
        debug_tag_count_ = 0;
        peak_live_bytes_ = live_bytes_;
    }

    void reset() noexcept
    {
        for (std::size_t i = 0; i < segments_.size(); ++i)
        {
            segment_header* seg = segments_[i];
            for (std::size_t c = 0; c < SIZE_CLASS_COUNT; ++c)
                seg->free_head[c] = BLOCK_INDEX_NONE;
            seg->free_nonempty = 0;
            seg->free_bytes = 0;
            block_header* b = reinterpret_cast<block_header*>(seg->base + DATA_OFFSET);
            const std::size_t block_bytes = seg->total_size - DATA_OFFSET;
            std::memset(b, 0, sizeof(block_header));
            b->size_and_flags = static_cast<std::uint32_t>(block_bytes) | BLOCK_LAST;
            b->prev_size = 0;
            b->free_prev = BLOCK_INDEX_NONE;
            b->free_next = BLOCK_INDEX_NONE;
            seg->first_block = b;
            seg->block_count = 1;
            seg->used_offset = seg->total_size;
        }
        nonempty_classes_word_ = 0;
        for (std::size_t i = 0; i < segments_.size(); ++i)
        {
            block_header* b = segments_[i]->first_block;
            bucket_push(segments_[i], b);
        }
        aligned_allocations_.clear();
        live_bytes_ = 0;
    }

    void release_all() noexcept
    {
        for (std::size_t i = 0; i < segments_.size(); ++i)
        {
            segment_header* seg = segments_[i];
            ::operator delete(seg->base, std::align_val_t{SEGMENT_ALIGN});
        }
        segments_.clear();
        aligned_allocations_.clear();
        segment_head_ = nullptr;
        nonempty_classes_word_ = 0;
        reserved_bytes_ = 0;
        live_bytes_ = 0;
        peak_live_bytes_ = 0;
        acquire_count_ = 0;
        release_count_ = 0;
        soft_delete_count_ = 0;
        hard_delete_count_ = 0;
    }

    void set_debug_enabled(bool enabled) noexcept { debug_enabled_ = enabled; }
    [[nodiscard]] bool debug_enabled() const noexcept { return debug_enabled_; }
    [[nodiscard]] std::size_t debug_bad_canary_count() const noexcept { return debug_bad_canary_; }
    [[nodiscard]] std::size_t debug_invalid_free_count() const noexcept { return debug_invalid_free_; }
    [[nodiscard]] std::size_t debug_quarantine_size() const noexcept { return debug_quarantine_count_; }
    void debug_flush_quarantine() noexcept { debug_quarantine_flush_all(); }

    void* acquire_tagged(std::size_t bytes, const char* tag) noexcept
    {
        void* p = acquire(bytes);
        debug_tag_add(p, tag);
        return p;
    }

    [[nodiscard]] const char* debug_tag_of(const void* ptr) const noexcept
    {
        for (std::size_t i = 0; i < debug_tag_count_; ++i)
            if (debug_tags_[i].ptr == ptr)
                return debug_tags_[i].tag;
        return nullptr;
    }

    [[nodiscard]] std::size_t debug_leak_tag_count(const char* tag) const noexcept
    {
        std::size_t n = 0;
        for (std::size_t i = 0; i < debug_tag_count_; ++i)
            if (debug_tags_[i].tag == tag)
                ++n;
        return n;
    }

    [[nodiscard]] std::size_t debug_leak_count() const noexcept
    {
        std::size_t used = 0;
        for (std::size_t i = 0; i < segments_.size(); ++i)
        {
            const segment_header* seg = segments_[i];
            const char* p = seg->base + DATA_OFFSET;
            const char* const end = seg->base + seg->total_size;
            while (p < end)
            {
                const block_header* b = reinterpret_cast<const block_header*>(p);
                const std::size_t sz = block_size(b);
                if (sz < MIN_BLOCK_SIZE || (sz & (ALIGNMENT - 1)) != 0 || p + sz > end)
                    break;
                if (block_is_used(b))
                    ++used;
                p += sz;
            }
        }
        return used;
    }

    [[nodiscard]] bool debug_validate() const noexcept
    {
        // ---- 段目录排序 ----
        for (std::size_t i = 1; i < segments_.size(); ++i)
        {
            if (reinterpret_cast<std::uintptr_t>(segments_[i - 1]->base) >=
                reinterpret_cast<std::uintptr_t>(segments_[i]->base))
                return false;
        }
        // ---- 每段块链 & 边界标记 ----
        std::size_t sum_live = 0;
        for (std::size_t i = 0; i < segments_.size(); ++i)
        {
            const segment_header* seg = segments_[i];
            if (seg->magic != SEGMENT_MAGIC || seg->base != reinterpret_cast<const char*>(seg))
                return false;
            if (seg->total_size < DATA_OFFSET + MIN_BLOCK_SIZE)
                return false;
            if (seg->first_block != reinterpret_cast<const block_header*>(
                                        seg->base + DATA_OFFSET))
                return false;

            std::size_t pos = DATA_OFFSET;
            std::size_t prev = 0;
            std::size_t cnt = 0;
            while (pos < seg->total_size)
            {
                const block_header* b = reinterpret_cast<const block_header*>(
                    seg->base + pos);
                const std::size_t sz = block_size(b);
                if (sz < MIN_BLOCK_SIZE || (sz & (ALIGNMENT - 1)) != 0 ||
                    pos + sz > seg->total_size)
                    return false;
                if (b->prev_size != prev)
                    return false;
                if (block_is_last(b) != (pos + sz == seg->total_size))
                    return false;
                if (block_is_used(b))
                {
                    sum_live += block_usable(b);
                    if (debug_enabled_ && !debug_canary_ok(b))
                        return false;
                }
                prev = sz;
                pos += sz;
                ++cnt;
            }
            if (pos != seg->total_size || cnt != seg->block_count)
                return false;
        }
        if (sum_live != live_bytes_)
            return false;

        // ---- 桶完整性（链内块 free 且同 class；尾链不再达） ----
        for (std::size_t cls = 0; cls < SIZE_CLASS_COUNT; ++cls)
        {
            for (std::size_t i = 0; i < segments_.size(); ++i)
            {
                const segment_header* seg = segments_[i];
                if (seg->free_head[cls] == BLOCK_INDEX_NONE)
                    continue;
                if (!segment_class_nonempty(seg, cls))
                    return false;
                std::uint32_t idx = seg->free_head[cls];
                std::size_t guard = 0;
                std::uint32_t prev = BLOCK_INDEX_NONE;
                while (idx != BLOCK_INDEX_NONE && guard++ <= seg->block_count)
                {
                    const block_header* b = block_at_index(seg, idx);
                    if (block_is_used(b) ||
                        size_class_for_block_size(block_size(b)) != cls)
                        return false;
                    if (b->free_prev != prev)
                        return false;
                    prev = idx;
                    idx = b->free_next;
                }
                if (guard > seg->block_count)
                    return false;
            }
        }
        for (std::size_t i = 0; i < debug_quarantine_count_; ++i)
        {
            const block_header* q = debug_quarantine_[i];
            if (q == nullptr || !block_is_quarantined(q) || block_is_used(q))
                return false;
        }
        return true;
    }
};

inline void swap(list_memory_pool& a, list_memory_pool& b) noexcept
{
    a.swap(b);
}

using variable_block_allocator = list_memory_pool;

} // namespace memory

#include "../bitmap.hpp"

namespace memory
{

inline bitmap_view<list_pool_bitmap_config> list_memory_pool::nonempty_view() const noexcept
{
    return bitmap_view<list_pool_bitmap_config>(&nonempty_classes_word_, SIZE_CLASS_COUNT);
}

inline std::size_t list_memory_pool::next_nonempty_class(std::size_t from) const noexcept
{
    if (from >= SIZE_CLASS_COUNT)
        return SIZE_CLASS_COUNT;
    const auto view = nonempty_view();
    const std::size_t bit = view.find_next(from);
    return bit == bitmap_npos ? SIZE_CLASS_COUNT : bit;
}

} // namespace memory
