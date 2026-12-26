// runtime_view_impl.hpp —— runtime_query / runtime_view / filter_view 的 out-of-line 定义
// 依赖 manager 完整定义,由 ecs/manager.hpp 在 manager 类定义之后 include
#pragma once
#include "config/ecs_config.hpp"
#include "ecs/view/runtime_view.hpp"
#include "ecs/storage/single_class_set.hpp"

#include <algorithm>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <tuple>

namespace ecs
{

namespace detail
{
template <typename T>
inline T* get_component_ptr_from_set(single_class_set* set,
                                     uint32_t idx, uint32_t ver) noexcept
{
    if (!set) return nullptr;
    // 合并 dense+version 查找: 单次 sparse_entry 加载,
    //   替代原 sparse_dense_at + sparse_version_at 两次独立查找
    uint32_t entry_ver = 0;
    const uint32_t dense = set->sparse_find(idx, entry_ver);
    if (dense == single_class_set::dense_invalid) return nullptr;
    if (entry_ver != ver) return nullptr;
    auto* pool = set->template get_typed_pool_ptr<T>();
    if (!pool || dense >= pool->size()) return nullptr;
    return &(*pool)[dense];
}

// 使用缓存的 dense 索引直接访问组件, 跳过稀疏表查找
// 调用方保证 dense_idx 来自 build_cached_hits 时缓存的 primary_dense
// #4 状态统一: 迭代期结构变更经 iteration_guard 延迟 → primary_dense 稳定;
//   迭代外变更由 ensure_hits_fresh/versions_changed 在查询边界按 pool_version 重建缓存覆盖,
//   故无需逐元素版本重验(保快路径零开销)。
template <typename T>
inline T* get_component_ptr_cached(single_class_set* set,
                                    uint32_t dense_idx) noexcept
{
    if (!set) return nullptr;
    auto* pool = set->template get_typed_pool_ptr<T>();
    if (!pool || dense_idx >= pool->size()) return nullptr;
    return &(*pool)[dense_idx];
}

// 把查询涉及的所有集加入迭代守卫 → 迭代期结构变更延迟, indices/sparse/mask/pool 稳定
inline void guard_query_sets(iteration_guard& g, const runtime_query& q) noexcept
{
    for (auto* s : q.req_sets_)
    {
        g.add(s);
    }
    for (auto* s : q.exc_sets_)
    {
        g.add(s);
    }
    for (auto* s : q.or_sets_)
    {
        g.add(s);
    }
    for (auto* s : q.opt_sets_)
    {
        g.add(s);
    }
}
} // namespace detail

inline runtime_query::runtime_query(manager* mgr, std::span<const int> required_ids,
                                     std::span<const int> excluded_ids) noexcept
{
    required_ids_.increase_capacity(required_ids.size());
    for (int tid : required_ids)
    {
        if (tid <= 0) continue;  // 非法 type_id 过滤 (mask_block_of 对 <=0 算出超大块号)
        required_ids_.emplace_back(tid);
    }

    for (int tid : excluded_ids)
    {
        if (tid <= 0) continue;
        uint32_t b = type_id::mask_block_of(tid);
        if (b > max_block_) max_block_ = b;
        exc_sets_.emplace_back(mgr->get_single_class_set_by_id(tid));
        exc_ids_.emplace_back(tid);
    }

    for (int tid : required_ids_)
    {
        uint32_t b = type_id::mask_block_of(tid);
        if (b > max_block_) max_block_ = b;
        auto* set = mgr->get_single_class_set_by_id(tid);
        req_sets_.emplace_back(set);
    }
    primary_set_ = single_class_set::select_primary_set(req_sets_.data(), req_sets_.size());

    req_masks_.clear();
    req_masks_.resize(static_cast<size_t>(max_block_ + 1) * 64);
    exc_masks_.clear();
    exc_masks_.resize(static_cast<size_t>(max_block_ + 1) * 64);
    for (int tid : required_ids_)
    {
        req_masks_.set(static_cast<size_t>(type_id::mask_block_of(tid)) * 64 +
                       type_id::mask_offset_of(tid));
    }
    for (int tid : exc_ids_)
    {
        exc_masks_.set(static_cast<size_t>(type_id::mask_block_of(tid)) * 64 +
                       type_id::mask_offset_of(tid));
    }

    use_mask_path_ = !required_ids_.empty() && ((req_sets_.size() >= 3) || ((max_block_ + 1) <= 5));
}

inline runtime_query::runtime_query(manager* mgr, std::span<const runtime_term> terms) noexcept
{
    if (terms.empty()) [[unlikely]] return;

    // 第一遍: 收集所有类型, 计算 max_block
    for (const auto& term : terms)
    {
        if (term.type_id <= 0) continue;  // 非法 type_id 过滤
        uint32_t b = type_id::mask_block_of(term.type_id);
        if (b > max_block_) max_block_ = b;
    }

    req_masks_.clear();
    req_masks_.resize(static_cast<size_t>(max_block_ + 1) * 64);
    exc_masks_.clear();
    exc_masks_.resize(static_cast<size_t>(max_block_ + 1) * 64);

    // term 分发上下文
    struct term_ctx
    {
        runtime_query* self;
    } ctx{this};

    using term_handler = void(*)(term_ctx&, const runtime_term&, single_class_set*) noexcept;

    static constexpr term_handler dispatch[4] = {
        // op=0 AND
        [](term_ctx& c, const runtime_term& t, single_class_set* set) noexcept
        {
            c.self->required_ids_.emplace_back(t.type_id);
            c.self->req_sets_.emplace_back(set);
            c.self->req_access_.emplace_back(t.access);
            c.self->req_masks_.set(static_cast<size_t>(type_id::mask_block_of(t.type_id)) * 64 +
                                   type_id::mask_offset_of(t.type_id));
        },
        // op=1 OR
        [](term_ctx& c, const runtime_term& t, single_class_set* set) noexcept
        {
            c.self->has_or_ = true;
            c.self->or_sets_.emplace_back(set);
            c.self->or_ids_.emplace_back(t.type_id);
        },
        // op=2 NOT
        [](term_ctx& c, const runtime_term& t, single_class_set* set) noexcept
        {
            c.self->exc_sets_.emplace_back(set);
            c.self->exc_ids_.emplace_back(t.type_id);
            c.self->exc_masks_.set(static_cast<size_t>(type_id::mask_block_of(t.type_id)) * 64 +
                                   type_id::mask_offset_of(t.type_id));
        },
        // op=3 OPTIONAL
        [](term_ctx& c, const runtime_term& t, single_class_set* set) noexcept
        {
            c.self->has_optional_ = true;
            c.self->opt_sets_.emplace_back(set);
            c.self->opt_ids_.emplace_back(t.type_id);
        }
    };

    for (const auto& term : terms)
    {
        if (term.type_id <= 0) continue;  // 非法 type_id 过滤
        terms_.emplace_back(term);
        auto* set = mgr->get_single_class_set_by_id(term.type_id);

        if (term.op < 4) [[likely]]
        {
            dispatch[term.op](ctx, term, set);
        }
    }

    primary_set_ = single_class_set::select_primary_set(req_sets_.data(), req_sets_.size());
    use_mask_path_ = !has_or_ && ((req_sets_.size() >= 3) || ((max_block_ + 1) <= 5));
}

inline bool runtime_view::all_sets_valid() const noexcept
{
    for (int tid : query_.required_ids_)
    {
        if (!mgr_->get_single_class_set_by_id(tid)) return false;
    }
    return true;
}

inline bool runtime_view::is_entity_hit(uint32_t idx, uint32_t ver) noexcept
{
    for (size_t k = 0; k < query_.req_sets_.size(); ++k)
    {
        if (!single_class_set::sparse_contains_version(query_.req_sets_[k], idx, ver))
            return false;
    }
    for (size_t k = 0; k < query_.exc_sets_.size(); ++k)
    {
        if (single_class_set::sparse_contains_version(query_.exc_sets_[k], idx, ver))
            return false;
    }
    if (query_.has_or_)
    {
        bool or_hit = false;
        for (size_t k = 0; k < query_.or_sets_.size(); ++k)
        {
            if (single_class_set::sparse_contains_version(query_.or_sets_[k], idx, ver))
            {
                or_hit = true;
                break;
            }
        }
        if (!or_hit) return false;
    }
    return true;
}

inline bool runtime_view::contains(entity e) noexcept
{
    ensure_fresh();
    if (!all_sets_valid()) [[unlikely]] return false;
    if (query_.primary_set_ == nullptr)
    {
        if (!query_.has_or_) [[unlikely]] return false;
        return is_entity_hit(e.index(), e.version());
    }
    if (query_.use_mask_path_)
    {
        if (!query_.check_blocks(e.index(), mgr_)) return false;
        uint32_t primary_ver = 0;
        if (query_.primary_set_->sparse_find(e.index(), primary_ver)
            == single_class_set::dense_invalid)
        {
            return false;
        }
        return primary_ver == e.version();
    }
    return is_entity_hit(e.index(), e.version());
}

inline entity runtime_view::get_first_entity() noexcept
{
    ensure_hits_fresh();
    if (query_.primary_set_ == nullptr || !all_sets_valid()) [[unlikely]]
    {
        return cached_hits_.empty() ? entity{} : cached_hits_[0].e;
    }

    auto* primary = query_.primary_set_;
    auto& indices = primary->get_entity_indices();

    if (query_.use_mask_path_ && !query_.has_or_)
    {
        for (size_t i = 0; i < indices.size(); ++i)
        {
            uint32_t idx = indices[i];
            if (!query_.check_blocks(idx, mgr_)) continue;
            uint32_t entry = primary->sparse_version_at(idx);
            return entity(idx, entry);
        }
        return entity{};
    }

    for (size_t i = 0; i < indices.size(); ++i)
    {
        uint32_t idx = indices[i];
        uint32_t ver = primary->get_version_unchecked(idx);
        if (is_entity_hit(idx, ver))
        {
            return entity(idx, ver);
        }
    }
    return entity{};
}

inline void runtime_view::rebuild() noexcept
{
    query_.primary_set_ = nullptr;
    query_.req_sets_.clear();
    query_.exc_sets_.clear();
    query_.or_sets_.clear();
    query_.opt_sets_.clear();
    if (!query_.terms_.empty())
    {
        for (const runtime_term& term : query_.terms_)
        {
            single_class_set* set = mgr_->get_single_class_set_by_id(term.type_id);
            switch (term.op)
            {
            case 0:
                query_.req_sets_.emplace_back(set);
                break;
            case 1:
                query_.or_sets_.emplace_back(set);
                break;
            case 2:
                query_.exc_sets_.emplace_back(set);
                break;
            case 3:
                query_.opt_sets_.emplace_back(set);
                break;
            default:
                break;
            }
        }
    }
    else
    {
        query_.req_sets_.increase_capacity(query_.required_ids_.size());
        for (int tid : query_.required_ids_)
        {
            query_.req_sets_.emplace_back(mgr_->get_single_class_set_by_id(tid));
        }
        query_.exc_sets_.increase_capacity(query_.exc_ids_.size());
        for (int tid : query_.exc_ids_)
        {
            query_.exc_sets_.emplace_back(mgr_->get_single_class_set_by_id(tid));
        }
    }
    query_.primary_set_ = single_class_set::select_primary_set(query_.req_sets_.data(),
                                                              query_.req_sets_.size());
    snapshot_versions();
    sorted_valid_ = false;
    cached_hits_valid_ = false;
}

inline bool runtime_view::versions_changed() const noexcept
{
    if (track_overflow_) [[unlikely]]
    {
        return true;
    }
    for (uint8_t i = 0; i < missing_count_; ++i)
    {
        if (mgr_->get_single_class_set_by_id(missing_ids_[i]) != nullptr)
        {
            return true;
        }
    }
    for (uint8_t i = 0; i < tracked_count_; ++i)
    {
        if (tracked_sets_[i]->get_pool_version() != tracked_versions_[i])
        {
            return true;
        }
    }
    return false;
}

inline void runtime_view::snapshot_versions() noexcept
{
    tracked_count_ = 0;
    missing_count_ = 0;
    track_overflow_ = false;

    const auto push = [&](const single_class_set* set, int tid) {
        if (set != nullptr && set == query_.primary_set_)
        {
            return;
        }
        if (set == nullptr)
        {
            if (missing_count_ < max_tracked_sets) [[likely]]
            {
                missing_ids_[missing_count_] = tid;
                ++missing_count_;
            }
            else
            {
                track_overflow_ = true;
            }
            return;
        }
        if (tracked_count_ >= max_tracked_sets) [[unlikely]]
        {
            track_overflow_ = true;
            return;
        }
        tracked_sets_[tracked_count_] = set;
        tracked_versions_[tracked_count_] = set->get_pool_version();
        ++tracked_count_;
    };

    if (query_.primary_set_ != nullptr)
    {
        tracked_sets_[0] = query_.primary_set_;
        tracked_versions_[0] = query_.primary_set_->get_pool_version();
        tracked_count_ = 1;
    }
    for (size_t i = 0; i < query_.req_sets_.size(); ++i)
    {
        const int tid = i < query_.required_ids_.size() ? query_.required_ids_[i] : 0;
        push(query_.req_sets_[i], tid);
    }
    for (size_t i = 0; i < query_.exc_sets_.size(); ++i)
    {
        const int tid = i < query_.exc_ids_.size() ? query_.exc_ids_[i] : 0;
        push(query_.exc_sets_[i], tid);
    }
    if (query_.has_or_)
    {
        for (size_t i = 0; i < query_.or_sets_.size(); ++i)
        {
            const int tid = i < query_.or_ids_.size() ? query_.or_ids_[i] : 0;
            push(query_.or_sets_[i], tid);
        }
    }
    if (query_.has_optional_)
    {
        for (size_t i = 0; i < query_.opt_sets_.size(); ++i)
        {
            const int tid = i < query_.opt_ids_.size() ? query_.opt_ids_[i] : 0;
            push(query_.opt_sets_[i], tid);
        }
    }
}

// 构建命中实体缓存 (rebuild 时构建, for_each/count 复用)
inline void runtime_view::build_cached_hits() noexcept
{
    cached_hits_.clear();
    if (!all_sets_valid()) [[unlikely]]
    {
        cached_hits_valid_ = true;
        return;
    }
    if (query_.primary_set_ == nullptr) [[unlikely]]
    {
        if (query_.has_or_)
        {
            for_each_hit_impl([&](entity e, size_t) {
                cached_hits_.emplace_back(e, uint32_t{0});
            });
        }
        cached_hits_valid_ = true;
        return;
    }

    auto* primary = query_.primary_set_;
    auto& indices = primary->get_entity_indices();
    const size_t n = indices.size();
    cached_hits_.increase_capacity(n);

    if (query_.use_mask_path_ && !query_.has_or_)
    {
        for (size_t i = 0; i < n; ++i)
        {
            uint32_t idx = indices[i];
            if (query_.check_blocks(idx, mgr_))
            {
                uint32_t ver = primary->sparse_version_at(idx);
                // i 是 primary set 的 dense 索引 (indices 是 primary 的 dense_ 数组)
                cached_hits_.emplace_back(entity{idx, ver}, static_cast<uint32_t>(i));
            }
        }
    }
    else
    {
        for (size_t i = 0; i < n; ++i)
        {
            uint32_t idx = indices[i];
            uint32_t ver = primary->get_version_unchecked(idx);
            if (is_entity_hit(idx, ver))
            {
                cached_hits_.emplace_back(entity{idx, ver}, static_cast<uint32_t>(i));
            }
        }
    }
    cached_hits_valid_ = true;
}

inline void runtime_view::ensure_hits_fresh() noexcept
{
    ensure_fresh();
    if (!cached_hits_valid_) build_cached_hits();
}

template <typename T>
inline T* runtime_view::get_ptr(entity e) noexcept
{
    ensure_fresh();
    return mgr_->template get_ptr_fast<T>(e);
}

template <typename Func>
inline void runtime_view::for_each_hit_impl(Func&& func) noexcept
{
    if (!all_sets_valid()) [[unlikely]] return;

    // 纯OR查询(无AND项):遍历 or_sets 并集去重
    if (query_.primary_set_ == nullptr)
    {
        if (!query_.has_or_ || query_.or_sets_.empty()) [[unlikely]] return;

        size_t max_sparse = 0;
        for (size_t k = 0; k < query_.or_sets_.size(); ++k)
        {
            if (query_.or_sets_[k])
            {
                size_t sz = query_.or_sets_[k]->get_sparse_size();
                if (sz > max_sparse) max_sparse = sz;
            }
        }
        if (max_sparse == 0) return;

        dense<bool> visited;
        visited.resize_fill(max_sparse, false);

        for (size_t k = 0; k < query_.or_sets_.size(); ++k)
        {
            auto* set = query_.or_sets_[k];
            if (!set) continue;
            auto& indices = set->get_entity_indices();
            const size_t n = indices.size();
            for (size_t i = 0; i < n; ++i)
            {
                uint32_t idx = indices[i];
                if (idx >= max_sparse) [[unlikely]] continue;
                if (visited[idx]) continue;
                uint32_t ver = set->sparse_version_at(idx);
                bool excluded = false;
                for (size_t j = 0; j < query_.exc_sets_.size(); ++j)
                {
                    if (single_class_set::sparse_contains_version(
                            query_.exc_sets_[j], idx, ver))
                    {
                        excluded = true;
                        break;
                    }
                }
                if (excluded) continue;
                visited[idx] = true;
                entity e(idx, ver);
                func(e, i);
            }
        }
        return;
    }

    auto* primary = query_.primary_set_;
    auto& indices = primary->get_entity_indices();
    const size_t n = indices.size();

    if (query_.use_mask_path_ && !query_.has_or_)
    {
        // 4x 循环展开, 最大化 ILP
        // check_blocks 是纯位运算, 4 次独立调用可并行发射
        // sparse_version_at 是随机访问, 4 次并行发射隐藏 load latency
        // 软件预取: 提前加载下一批 sparse_entry, 隐藏 sparse_table 随机访问延迟
        const size_t n4 = n & ~size_t{3};
        size_t i = 0;
        for (; i < n4; i += 4)
        {
            if (i + 16 < n) [[likely]]
            {
                primary->prefetch_sparse_entry(indices[i + 16]);
                primary->prefetch_sparse_entry(indices[i + 17]);
                primary->prefetch_sparse_entry(indices[i + 18]);
                primary->prefetch_sparse_entry(indices[i + 19]);
            }
            uint32_t idx0 = indices[i];
            uint32_t idx1 = indices[i + 1];
            uint32_t idx2 = indices[i + 2];
            uint32_t idx3 = indices[i + 3];
            bool hit0 = query_.check_blocks(idx0, mgr_);
            bool hit1 = query_.check_blocks(idx1, mgr_);
            bool hit2 = query_.check_blocks(idx2, mgr_);
            bool hit3 = query_.check_blocks(idx3, mgr_);
            if (hit0)
            {
                entity e(idx0, primary->sparse_version_at(idx0));
                func(e, i);
            }
            if (hit1)
            {
                entity e(idx1, primary->sparse_version_at(idx1));
                func(e, i + 1);
            }
            if (hit2)
            {
                entity e(idx2, primary->sparse_version_at(idx2));
                func(e, i + 2);
            }
            if (hit3)
            {
                entity e(idx3, primary->sparse_version_at(idx3));
                func(e, i + 3);
            }
        }
        for (; i < n; ++i)
        {
            uint32_t idx = indices[i];
            if (!query_.check_blocks(idx, mgr_)) continue;
            uint32_t entry = primary->sparse_version_at(idx);
            entity e(idx, entry);
            func(e, i);
        }
        return;
    }

    for (size_t i = 0; i < n; ++i)
    {
        uint32_t idx = indices[i];
        uint32_t ver = primary->get_version_unchecked(idx);
        if (!is_entity_hit(idx, ver)) continue;
        entity e(idx, ver);
        func(e, i);
    }
}

template <typename Func>
inline void runtime_view::for_each_hit_range(size_t start, size_t end, Func&& func) noexcept
{
    if (query_.primary_set_ == nullptr || !all_sets_valid()) [[unlikely]] return;

    auto* primary = query_.primary_set_;
    auto& indices = primary->get_entity_indices();
    const size_t n = indices.size();
    if (start >= n) return;
    if (end > n) end = n;

    if (query_.use_mask_path_ && !query_.has_or_)
    {
        for (size_t i = start; i < end; ++i)
        {
            uint32_t idx = indices[i];
            if (!query_.check_blocks(idx, mgr_)) continue;
            uint32_t entry = primary->sparse_version_at(idx);
            entity e(idx, entry);
            func(e);
        }
        return;
    }

    for (size_t i = start; i < end; ++i)
    {
        uint32_t idx = indices[i];
        uint32_t ver = primary->get_version_unchecked(idx);
        if (!is_entity_hit(idx, ver)) continue;
        entity e(idx, ver);
        func(e);
    }
}

template <typename Func>
inline void runtime_view::for_each(Func&& func) noexcept
{
    ensure_fresh();
    iteration_guard guard;
    detail::guard_query_sets(guard, query_);
    for_each_hit_impl([&](entity e, size_t) {
        if constexpr (std::is_invocable_v<Func, entity>)
        {
            func(e);
        }
        else
        {
            func();
        }
    });
}

template <typename... Ts, typename Func>
inline void runtime_view::for_each_typed(Func&& func) noexcept
{
    ensure_hits_fresh();
    if (query_.primary_set_ == nullptr || cached_hits_.empty()) [[unlikely]] return;

    iteration_guard guard;
    detail::guard_query_sets(guard, query_);
    for_each_typed_impl<Ts...>(std::forward<Func>(func), std::index_sequence_for<Ts...>{});
}

template <typename... Ts, typename Func, size_t... Is>
inline void runtime_view::for_each_typed_impl(Func&& func, std::index_sequence<Is...>) noexcept
{
    static_assert(sizeof...(Ts) > 0, "for_each_typed requires at least one type");
#if LCF_MINIMAL_STACK
    // 类型数定长数组走堆, 不入栈
    std::unique_ptr<single_class_set*[]> sets_arr_owner(new (std::nothrow) single_class_set*[sizeof...(Ts)]);
    std::unique_ptr<void*[]> ptrs_owner(new (std::nothrow) void*[sizeof...(Ts)]);
    if (!sets_arr_owner || !ptrs_owner) [[unlikely]] return;
    single_class_set** sets_arr = sets_arr_owner.get();
    void** ptrs = ptrs_owner.get();
    {
        size_t slot = 0;
        ((sets_arr[slot++] = mgr_->get_single_class_set<Ts>()), ...);
    }
#else
    // C 数组替代 std::make_tuple, 避免 tuple 开销
    single_class_set* sets_arr[] = { mgr_->get_single_class_set<Ts>()... };
    void* ptrs[sizeof...(Ts)];
#endif
    single_class_set* primary = query_.primary_set_;

    // 用 cached_hits_ 遍历命中实体, 避免重复 check_blocks/is_entity_hit
    const size_t n = cached_hits_.size();
    auto* hits = cached_hits_.data();

    // primary 组件用缓存的 dense 索引直接访问 (跳过稀疏表查找)
    // 非 primary 组件走稀疏表查找 (已优化为单次 sparse_entry 加载)
    auto call_one = [&](entity e, uint32_t primary_dense) {
        ((ptrs[Is] = ((sets_arr[Is] == primary)
                ? static_cast<void*>(detail::get_component_ptr_cached<Ts>(
                    sets_arr[Is], primary_dense))
                : static_cast<void*>(detail::get_component_ptr_from_set<Ts>(
                    sets_arr[Is], e.index(), e.version())))), ...);
        // 折叠表达式替代运行时循环, 编译期展开 null 检查
        bool ok = (... && (ptrs[Is] != nullptr));
        if (!ok) return;
        if constexpr (std::is_invocable_v<Func, entity, Ts&...>)
            func(e, *static_cast<Ts*>(ptrs[Is])...);
        else
            func(*static_cast<Ts*>(ptrs[Is])...);
    };

    // 4x 循环展开, 最大化 ILP
    const size_t n4 = n & ~size_t{3};
    size_t i = 0;
    for (; i < n4; i += 4)
    {
        call_one(hits[i].e, hits[i].primary_dense);
        call_one(hits[i + 1].e, hits[i + 1].primary_dense);
        call_one(hits[i + 2].e, hits[i + 2].primary_dense);
        call_one(hits[i + 3].e, hits[i + 3].primary_dense);
    }
    for (; i < n; ++i)
        call_one(hits[i].e, hits[i].primary_dense);
}

template <typename Func>
inline void runtime_view::for_each_paged(size_t offset, size_t limit, Func&& func) noexcept
{
    ensure_hits_fresh();
    iteration_guard guard;
    detail::guard_query_sets(guard, query_);
    if (query_.primary_set_ == nullptr)
    {
        const size_t total = cached_hits_.size();
        if (offset >= total) return;
        const size_t stop = (offset + limit < total) ? (offset + limit) : total;
        for (size_t i = offset; i < stop; ++i)
        {
            if constexpr (std::is_invocable_v<Func, entity>)
            {
                func(cached_hits_[i].e);
            }
            else
            {
                func();
            }
        }
        return;
    }

    size_t n = query_.primary_set_->get_entity_indices().size();
    if (offset >= n) return;
    size_t end = (offset + limit < n) ? (offset + limit) : n;

    for_each_hit_range(offset, end, [&](entity e) {
        if constexpr (std::is_invocable_v<Func, entity>)
        {
            func(e);
        }
        else
        {
            func();
        }
    });
}

inline bool runtime_view::changed() noexcept
{
    ensure_fresh();
    if (query_.primary_set_ == nullptr) return false;
    if (!tracking_changes_) return true;

    for (size_t k = 0; k < query_.req_sets_.size(); ++k)
    {
        auto* set = query_.req_sets_[k];
        if (set && k < baseline_versions_.size())
        {
            if (set->get_pool_version() != baseline_versions_[k])
            {
                return true;
            }
        }
    }
    return false;
}

inline void runtime_view::reset_change_tracking() noexcept
{
    tracking_changes_ = true;
    baseline_versions_.clear();
    for (size_t k = 0; k < query_.req_sets_.size(); ++k)
    {
        auto* set = query_.req_sets_[k];
        baseline_versions_.emplace_back(set ? set->get_pool_version() : 0);
    }
}

template <typename Func>
inline void runtime_view::for_each_changed(Func&& func) noexcept
{
    if (!changed()) return;
    for_each(std::forward<Func>(func));
    reset_change_tracking();
}

template <typename T, typename Compare>
inline void runtime_view::sort_by_component(Compare&& cmp) noexcept
{
    ensure_hits_fresh();
    sorted_entities_.clear();
    sorted_valid_ = false;

    if (query_.primary_set_ == nullptr) return;

    auto* sort_set = mgr_->get_single_class_set<T>();
    if (!sort_set) return;

    auto* sort_pool = sort_set->template get_typed_pool_ptr<T>();

    dense<T> components;

    // 快速路径: sort_set == primary_set 时, 用 cached_hits_ 的 primary_dense
    //   跳过 sparse_dense_at + sparse_version_at 两次稀疏表查找
    if (sort_set == query_.primary_set_ && sort_pool) [[likely]]
    {
        const size_t n = cached_hits_.size();
        components.increase_capacity(n);
        sorted_entities_.increase_capacity(n);
        const cached_hit* hits = cached_hits_.data();
        for (size_t i = 0; i < n; ++i)
        {
            sorted_entities_.emplace_back(hits[i].e);
            components.emplace_back((*sort_pool)[hits[i].primary_dense]);
        }
    }
    else
    {
        // 回退: sort_set != primary, 走稀疏表查找
        const size_t sort_sparse_sz = sort_set->get_sparse_size();
        for_each_hit_impl([&](entity e, size_t) {
            uint32_t idx = e.index();
            if (idx >= sort_sparse_sz) return;
            uint32_t dense = sort_set->sparse_dense_at(idx);
            uint32_t ver = sort_set->sparse_version_at(idx);
            if (dense == 0xFFFFFFFFu || ver != e.version()) return;
            if (!sort_pool || dense >= sort_pool->size()) return;
            sorted_entities_.emplace_back(e);
            components.emplace_back((*sort_pool)[dense]);
        });
    }

    const size_t n = sorted_entities_.size();
    if (n <= 1)
    {
        sorted_valid_ = true;
        return;
    }

    dense<size_t> indices;
    indices.increase_capacity(n);
    for (size_t i = 0; i < n; ++i)
    {
        indices.emplace_back(i);
    }

    // MinGW+AVX2 下 std::sort+lambda 会崩溃, 使用 pdqsort 替代
    pdqsort<size_t>(indices.data(), n,
        [&components, &cmp](size_t a, size_t b) {
            return cmp(components[a], components[b]);
        });

    dense<entity> temp;
    temp.increase_capacity(n);
    for (size_t i = 0; i < n; ++i)
    {
        temp.emplace_back(sorted_entities_[indices[i]]);
    }
    sorted_entities_ = std::move(temp);
    sorted_valid_ = true;
}

inline size_t runtime_view::count() noexcept
{
    ensure_hits_fresh();
    return cached_hits_.size();
}

inline void runtime_view::iterator::enter_guard_() noexcept
{
    if (!query_)
    {
        return;
    }
    for (auto* s : query_->req_sets_)
    {
        if (s)
        {
            s->enter_iteration_();
        }
    }
    for (auto* s : query_->exc_sets_)
    {
        if (s)
        {
            s->enter_iteration_();
        }
    }
    for (auto* s : query_->or_sets_)
    {
        if (s)
        {
            s->enter_iteration_();
        }
    }
    for (auto* s : query_->opt_sets_)
    {
        if (s)
        {
            s->enter_iteration_();
        }
    }
}

inline void runtime_view::iterator::leave_guard_() noexcept
{
    if (!query_)
    {
        return;
    }
    for (auto* s : query_->req_sets_)
    {
        if (s)
        {
            s->leave_iteration_();
        }
    }
    for (auto* s : query_->exc_sets_)
    {
        if (s)
        {
            s->leave_iteration_();
        }
    }
    for (auto* s : query_->or_sets_)
    {
        if (s)
        {
            s->leave_iteration_();
        }
    }
    for (auto* s : query_->opt_sets_)
    {
        if (s)
        {
            s->leave_iteration_();
        }
    }
}

inline void runtime_view::iterator::advance_to_valid() noexcept
{
    // cached_hits_ 快速路径: 已预过滤, 直接索引 O(1)
    //   跳过 check_blocks + sparse_version_at 的逐实体计算
    if (hits_) [[likely]]
    {
        if (index_ < hits_size_) [[likely]]
        {
            current_ = hits_[index_].e;
            return;
        }
        current_ = entity{};
        return;
    }

    if (!mgr_ || !query_) return;

    auto* primary = query_->primary_set_;
    if (!primary) return;

    auto& indices = primary->get_entity_indices();
    const size_t n = indices.size();

    // mask_path 快速路径: 纯位运算 check_blocks + sparse_entry 预取
    if (query_->use_mask_path_ && !query_->has_or_) [[likely]]
    {
        while (index_ < n)
        {
            // 预取后续实体的 sparse_entry, 隐藏稀疏数组随机访问延迟
            if (index_ + 8 < n) [[likely]]
                primary->prefetch_sparse_entry(indices[index_ + 8]);
            uint32_t idx = indices[index_];
            if (query_->check_blocks(idx, mgr_))
            {
                uint32_t ver = primary->sparse_version_at(idx);
                current_ = entity(idx, ver);
                return;
            }
            ++index_;
        }
        current_ = entity{};
        return;
    }

    // 回退路径: OR/OPTIONAL term 查询走 sparse_contains_version
    while (index_ < n)
    {
        uint32_t idx = indices[index_];
        uint32_t ver = primary->get_version_unchecked(idx);
        bool hit = true;
        for (size_t k = 0; k < query_->req_sets_.size(); ++k)
        {
            if (!single_class_set::sparse_contains_version(query_->req_sets_[k], idx, ver))
            {
                hit = false;
                break;
            }
        }
        if (hit)
        {
            for (size_t k = 0; k < query_->exc_sets_.size(); ++k)
            {
                if (single_class_set::sparse_contains_version(query_->exc_sets_[k], idx, ver))
                {
                    hit = false;
                    break;
                }
            }
        }
        if (hit && query_->has_or_)
        {
            bool or_hit = false;
            for (size_t k = 0; k < query_->or_sets_.size(); ++k)
            {
                if (single_class_set::sparse_contains_version(query_->or_sets_[k], idx, ver))
                {
                    or_hit = true;
                    break;
                }
            }
            if (!or_hit) hit = false;
        }
        if (hit)
        {
            current_ = entity(idx, ver);
            return;
        }
        ++index_;
    }
    current_ = entity{};
}

inline runtime_view::iterator runtime_view::begin() noexcept
{
    // 优先用 cached_hits_ 快速路径 (O(1) per entity)
    //   仅当未构建缓存或缓存为空时回退到 advance_to_valid 路径
    ensure_hits_fresh();
    if (!cached_hits_.empty()) [[likely]]
    {
        return iterator(cached_hits_, query_, mgr_, 0);
    }
    return iterator(query_, mgr_, 0);
}

inline runtime_view::iterator runtime_view::end() noexcept
{
    ensure_hits_fresh();
    if (!cached_hits_.empty()) [[likely]]
    {
        return iterator(cached_hits_, query_, mgr_, cached_hits_.size(), iterator::end_tag{});
    }
    size_t n = query_.primary_set_ ? query_.primary_set_->get_entity_indices().size() : 0;
    // end 哨兵: 不持有迭代深度
    return iterator(query_, nullptr, n, iterator::end_tag{});
}

inline size_t runtime_view::size() noexcept
{
    ensure_hits_fresh();
    return cached_hits_.size();
}

inline bool runtime_view::empty() noexcept
{
    ensure_hits_fresh();
    return cached_hits_.empty();
}

template <typename T, typename Pred>
template <typename B>
auto manager::filter_view<T, Pred>::and_() noexcept
{
    return filter_and_view<T, B, Pred>(mgr_, std::move(pred_));
}

template <typename T, typename Pred>
template <typename B>
auto manager::filter_view<T, Pred>::or_() noexcept
{
    return filter_or_view<T, B, Pred>(mgr_, std::move(pred_));
}

[[nodiscard]] inline bool runtime_query::check_blocks(uint32_t entity_index, const manager* mgr) const noexcept
{
    return mgr->get_entity_manager().slot_satisfies_mask(entity_index,
                                                        req_masks_.data(),
                                                        exc_masks_.data(),
                                                        max_block_ + 1);
}

} // namespace ecs
