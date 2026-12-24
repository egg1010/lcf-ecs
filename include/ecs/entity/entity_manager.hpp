#pragma once
#include "config/ecs_config.hpp"

#include "ecs/entity/entity.hpp"
#include "part/id_.hpp"
#include "part/dense.hpp"
#include "part/signal_queue.hpp"
#include "part/multi_block_bitmask.hpp"

namespace ecs
{

// 实体状态标志（位掩码）
enum class entity_flag : uint32_t
{
    active          = 1 << 0,
    disabled        = 1 << 1,
    pending_destroy = 1 << 2,
    static_entity   = 1 << 3,
};

// 实体状态池条目（16 bytes）
struct entity_state
{
    uint32_t flags;
    uint32_t tag;
    uint32_t layer;
    uint32_t group_id;
};

class entity_manager
{
public:
    void (*on_entity_created_)(entity, void* user_data) noexcept = nullptr;
    void* on_entity_created_data_{nullptr};
    void (*on_entity_destroyed_)(entity, void* user_data) noexcept = nullptr;
    void* on_entity_destroyed_data_{nullptr};

private:
    id_allocation<uint32_t> id_manager_;
    dense<uint32_t> version_v_;
    multi_block_bitmask masks_;
    dense<entity_state> entity_states_;
    dense<uint8_t> alive_;
    size_t alive_count_{0};

    dense<entity> preallocated_entities_;
    size_t current_preallocated_index_ = 0;

    struct signal_event
    {
        uint32_t type;        // 0=entity_created, 1=entity_destroyed
        uint32_t entity_idx;
    };
    static constexpr size_t signal_buffer_size = 1024;
    signal_queue<signal_event, signal_buffer_size> signals_;
    uint32_t entity_reentrancy_depth_{0};

    void push_signal(uint32_t type, uint32_t entity_idx) noexcept
    {
        signals_.push(signal_event{type, entity_idx});
    }

    // 即时回调与延迟队列互斥:注册了即时回调且非重入时同步调用,否则入队
    void notify_created(entity e) noexcept
    {
        if (entity_reentrancy_depth_ == 0 && on_entity_created_) [[unlikely]]
        {
            ++entity_reentrancy_depth_;
            on_entity_created_(e, on_entity_created_data_);
            --entity_reentrancy_depth_;
        }
        else
        {
            push_signal(0, e.index());
        }
    }

    void notify_destroyed(entity e) noexcept
    {
        if (entity_reentrancy_depth_ == 0 && on_entity_destroyed_) [[unlikely]]
        {
            ++entity_reentrancy_depth_;
            on_entity_destroyed_(e, on_entity_destroyed_data_);
            --entity_reentrancy_depth_;
        }
        else
        {
            push_signal(1, e.index());
        }
    }

    void ensure_version_capacity(uint32_t idx) noexcept
    {
        if (idx >= version_v_.size()) [[unlikely]]
        {
            version_v_.resize_fill(idx + 1, 1);
        }
        if (idx >= alive_.size()) [[unlikely]]
        {
            alive_.resize_fill(idx + 1, static_cast<uint8_t>(0));
        }
        masks_.ensure_entity(idx);
        if (idx >= entity_states_.size()) [[unlikely]]
        {
            entity_states_.resize_fill(idx + 1, entity_state{static_cast<uint32_t>(entity_flag::active), 0, 0, 0});
        }
    }

    [[nodiscard]] entity allocate_entity() noexcept
    {
        uint32_t idx = id_manager_.get_id();
        ensure_version_capacity(idx);
        alive_[idx] = 1;
        ++alive_count_;
        return entity(idx, version_v_[idx]);
    }

public:
    entity_manager() noexcept = default;

    explicit entity_manager(size_t prealloc_count) noexcept
    {
        preallocate_entities(prealloc_count);
    }

    void preallocate_entities(size_t count) noexcept
    {
        size_t initial_size = preallocated_entities_.size();
        preallocated_entities_.increase_capacity(initial_size + count);

        // 上界含既有最大已分配 id: 支持多次调用 (仅按 count 计算会越界读 version_v_)
        size_t max_idx = static_cast<size_t>(id_manager_.maximum_id()) + count + 1;
        if (max_idx > version_v_.size())
        {
            version_v_.resize_fill(max_idx, 1);
        }
        if (max_idx > entity_states_.size())
        {
            entity_states_.resize_fill(max_idx, entity_state{static_cast<uint32_t>(entity_flag::active), 0, 0, 0});
        }
        if (max_idx > alive_.size())
        {
            alive_.resize_fill(max_idx, static_cast<uint8_t>(0));
        }
        masks_.resize_entities(static_cast<uint32_t>(max_idx));

        for (size_t i = 0; i < count; ++i)
        {
            uint32_t idx = id_manager_.get_id();
            preallocated_entities_.emplace_back_unchecked(entity(idx, version_v_[idx]));
        }
    }

    [[nodiscard]] bool is_version_valid(entity entitys) const noexcept
    {
        return entitys.index() < version_v_.size() && entitys.version() == version_v_[entitys.index()];
    }

    [[nodiscard]] bool is_alive(uint32_t idx) const noexcept
    {
        return idx < alive_.size() && alive_[idx] != 0;
    }

    [[nodiscard]] bool is_entity_alive(entity entitys) const noexcept
    {
        return entitys.index() < alive_.size() && alive_[entitys.index()] != 0
            && is_version_valid(entitys);
    }

    [[nodiscard]] size_t maximum_entity_index() const noexcept { return version_v_.size(); }

    [[nodiscard]] size_t alive_count() const noexcept { return alive_count_; }

    [[nodiscard]] size_t reserved_entity_count() const noexcept
    {
        return preallocated_entities_.size() - current_preallocated_index_;
    }

    [[nodiscard]] uint32_t get_version(uint32_t idx) const noexcept
    {
        return idx < version_v_.size() ? version_v_[idx] : 0;
    }

    void destroy_entity(entity &entitys) noexcept
    {
        if(!is_entity_alive(entitys)) [[unlikely]] return;
        alive_[entitys.index()] = 0;
        --alive_count_;
        // 版本递增; 回绕跳过 0 (0 不作为有效版本发放, 与 resource_cache 一致)
        uint32_t next_version = version_v_[entitys.index()] + 1u;
        if (next_version == 0u) [[unlikely]]
        {
            next_version = 1u;
        }
        version_v_[entitys.index()] = next_version;
        notify_destroyed(entitys);
        id_manager_.free_id(entitys.index());
        masks_.clear_entity(entitys.index());
        if (entitys.index() < entity_states_.size())
        {
            entity_states_[entitys.index()] = entity_state{};
        }
    }

    void set_mask_bit(uint32_t entity_index, uint32_t block_idx, uint32_t bit_offset) noexcept
    {
        masks_.set_bit(entity_index, block_idx, bit_offset);
    }

    void set_mask_bit_no_bounds_check(uint32_t entity_index, uint32_t block_idx, uint32_t bit_offset) noexcept
    {
        masks_.set_bit_no_check(entity_index, block_idx, bit_offset);
    }

    void clear_mask_bit(uint32_t entity_index, uint32_t block_idx, uint32_t bit_offset) noexcept
    {
        masks_.clear_bit(entity_index, block_idx, bit_offset);
    }

    void clear_mask_bit_no_bounds_check(uint32_t entity_index, uint32_t block_idx, uint32_t bit_offset) noexcept
    {
        masks_.clear_bit_no_check(entity_index, block_idx, bit_offset);
    }

    // 预分配掩码块数 — 注册组件前调用避免 reshape
    void preallocate_mask_blocks(uint32_t num_blocks) noexcept
    {
        masks_.reserve_blocks(num_blocks);
    }

    [[nodiscard]] uint32_t num_mask_blocks() const noexcept
    {
        return masks_.num_blocks();
    }

    // 已分配的实体索引上限 (用于遍历)
    [[nodiscard]] uint32_t entity_index_count() const noexcept
    {
        return static_cast<uint32_t>(version_v_.size());
    }

    template <typename Func>
    void for_each_alive_entity(Func&& func) noexcept
    {
        const size_t n = version_v_.size() < alive_.size() ? version_v_.size() : alive_.size();
        for (size_t i = 0; i < n; ++i)
        {
            if (alive_[i])
            {
                func(entity(static_cast<uint32_t>(i), version_v_[i]));
            }
        }
    }

    // 取指定索引的当前版本号
    [[nodiscard]] uint32_t get_version_at(uint32_t idx) const noexcept
    {
        return idx < version_v_.size() ? version_v_[idx] : 0;
    }

    // 遍历实体所有置位 bit — O(实体实际组件数) 而非 O(类型总数)
    template <typename Func>
    void for_each_set_bit(uint32_t entity_index, Func&& func) const noexcept
    {
        masks_.for_each_set_bit(entity_index, std::forward<Func>(func));
    }

    [[nodiscard]] uint64_t get_mask(uint32_t entity_index) const noexcept
    {
        return masks_.get_block(entity_index, 0);
    }

    [[nodiscard]] uint64_t get_block(uint32_t entity_index, uint32_t block_idx) const noexcept
    {
        return masks_.get_block(entity_index, block_idx);
    }

    [[nodiscard]] bool slot_satisfies_mask(uint32_t entity_index,
                                           const uint64_t* req,
                                           const uint64_t* exc,
                                           uint32_t block_count) const noexcept
    {
        return masks_.slot_satisfies(entity_index, req, exc, block_count);
    }

    [[nodiscard]] entity get_entity() noexcept
    {
        const bool from_preallocated =
            current_preallocated_index_ < preallocated_entities_.size();
        entity e = from_preallocated
            ? preallocated_entities_[current_preallocated_index_++]
            : allocate_entity();
        ensure_version_capacity(e.index());
        alive_[e.index()] = 1;
        if (from_preallocated)
        {
            ++alive_count_;
        }
        notify_created(e);
        return e;
    }

    // 清空分配状态，供存档重建
    void reset() noexcept
    {
        id_manager_.clear();
        version_v_.clear();
        masks_.clear();
        entity_states_.clear();
        alive_.clear();
        alive_count_ = 0;
        preallocated_entities_.clear();
        current_preallocated_index_ = 0;
        signals_.clear();
        entity_reentrancy_depth_ = 0;
    }

    void set_version_at(uint32_t entity_index, uint32_t version) noexcept
    {
        ensure_version_capacity(entity_index);
        // 0 保留给「从未分配/无效」语义, 归一化为 1: 存储版本永不为 0
        version_v_[entity_index] = version == 0u ? 1u : version;
    }

    template <typename Func>
    void flush_signals(Func&& handler) noexcept
    {
        signals_.flush([&](const signal_event& ev) noexcept { handler(ev.type, ev.entity_idx); });
    }

    [[nodiscard]] bool has_pending_signals() const noexcept
    {
        return signals_.has_pending();
    }

    void enable_entity_signals() noexcept { signals_.set_enabled(true); }
    void disable_entity_signals() noexcept { signals_.set_enabled(false); }

    [[nodiscard]] entity_state& get_entity_state(uint32_t entity_index) noexcept
    {
        return entity_states_[entity_index];
    }

    [[nodiscard]] const entity_state& get_entity_state(uint32_t entity_index) const noexcept
    {
        return entity_states_[entity_index];
    }

    void set_entity_flag(uint32_t entity_index, entity_flag f) noexcept
    {
        if (entity_index < entity_states_.size()) [[likely]]
        {
            entity_states_[entity_index].flags |= static_cast<uint32_t>(f);
        }
    }

    void clear_entity_flag(uint32_t entity_index, entity_flag f) noexcept
    {
        if (entity_index < entity_states_.size()) [[likely]]
        {
            entity_states_[entity_index].flags &= ~static_cast<uint32_t>(f);
        }
    }

    [[nodiscard]] bool has_entity_flag(uint32_t entity_index, entity_flag f) const noexcept
    {
        if (entity_index >= entity_states_.size()) [[unlikely]] return false;
        return (entity_states_[entity_index].flags & static_cast<uint32_t>(f)) != 0;
    }
};

} // namespace ecs
