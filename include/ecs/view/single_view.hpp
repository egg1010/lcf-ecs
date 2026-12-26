// single_view.hpp —— manager 类内片段,由 ecs/manager.hpp 在 manager 类内部 include
// 不要单独 include 此文件
    template <typename T>
    class single_view
    {
    private:
        single_class_set* set_;
        manager* mgr_;

        [[nodiscard]] static T& fallback_component() noexcept
        {
            if constexpr (std::is_default_constructible_v<T>)
            {
                static T dummy{};
                return dummy;
            }
            else
            {
                alignas(T) static unsigned char buf[sizeof(T)]{};
                return *reinterpret_cast<T*>(&buf);
            }
        }

        void resolve_set() noexcept
        {
            if (mgr_) set_ = mgr_->template get_single_class_set<T>();
        }

    public:
        single_view(single_class_set* set, manager* mgr = nullptr) noexcept : set_(set), mgr_(mgr) {}

        class iterator
        {
        private:
            single_view view_;
            size_t index_;
            bool tomb_;
            bool counted_; // 是否参与迭代深度计数 (end 哨兵不计)

            void advance_past_tombstones() noexcept
            {
                if (!tomb_ || !view_.set_) [[likely]] return;
                auto& indices = view_.set_->get_entity_indices();
                const size_t n = indices.size();
                while (index_ < n && !view_.set_->is_dense_slot_live(index_))
                {
                    ++index_;
                }
            }
        public:
            iterator(single_view view, size_t index) noexcept
                : view_(view), index_(index)
                , tomb_(view.set_ && view.set_->has_tombstones())
                , counted_(true)
            {
                if (view_.set_) view_.set_->enter_iteration_();
                advance_past_tombstones();
            }

            // counted=false 用于 end 哨兵: 不进入迭代, 不触发 flush
            iterator(single_view view, size_t index, bool counted) noexcept
                : view_(view), index_(index)
                , tomb_(view.set_ && view.set_->has_tombstones())
                , counted_(counted)
            {
                if (counted_ && view_.set_) view_.set_->enter_iteration_();
                advance_past_tombstones();
            }

            iterator(const iterator& other) noexcept
                : view_(other.view_), index_(other.index_), tomb_(other.tomb_), counted_(other.counted_)
            {
                if (counted_ && view_.set_) view_.set_->enter_iteration_();
            }

            iterator(iterator&& other) noexcept
                : view_(other.view_), index_(other.index_), tomb_(other.tomb_), counted_(other.counted_)
            {
                other.counted_ = false;
            }

            iterator& operator=(const iterator& other) noexcept
            {
                if (this != &other)
                {
                    if (counted_ && view_.set_) view_.set_->leave_iteration_();
                    view_ = other.view_; index_ = other.index_; tomb_ = other.tomb_; counted_ = other.counted_;
                    if (counted_ && view_.set_) view_.set_->enter_iteration_();
                }
                return *this;
            }

            iterator& operator=(iterator&& other) noexcept
            {
                if (this != &other)
                {
                    if (counted_ && view_.set_) view_.set_->leave_iteration_();
                    view_ = other.view_; index_ = other.index_; tomb_ = other.tomb_; counted_ = other.counted_;
                    other.counted_ = false;
                }
                return *this;
            }

            ~iterator() noexcept
            {
                if (counted_ && view_.set_) view_.set_->leave_iteration_();
            }

            [[nodiscard]] entity operator*() const noexcept
            {
                auto& indices = view_.set_->get_entity_indices();
                return entity(indices[index_], view_.set_->get_version_unchecked(indices[index_]));
            }

            iterator& operator++() noexcept
            {
                ++index_;
                advance_past_tombstones();
                return *this;
            }
            [[nodiscard]] bool operator!=(const iterator& other) const noexcept { return index_ != other.index_; }
        };

        using component_iterator = T*;

        [[nodiscard]] component_iterator component_begin() noexcept
        {
            if (!set_) [[unlikely]] return nullptr;
            auto* pool = set_->template get_typed_pool_ptr<T>();
            return pool ? pool->data() : nullptr;
        }
        [[nodiscard]] component_iterator component_end() noexcept
        {
            if (!set_) [[unlikely]] return nullptr;
            auto* pool = set_->template get_typed_pool_ptr<T>();
            return pool ? pool->data() + pool->size() : nullptr;
        }

        [[nodiscard]] iterator begin() noexcept { return iterator(*this, 0); }
        [[nodiscard]] iterator end() noexcept { return iterator(*this, set_ ? set_->size() : 0, false); }

        [[nodiscard]] size_t size() const noexcept { return set_ ? set_->size() : 0; }
        [[nodiscard]] bool empty() const noexcept { return set_ ? set_->empty() : true; }

        [[nodiscard]] bool contains(entity e) const noexcept
        {
            // 合并 dense+version 查找: 单次 sparse_entry 加载,
            //   替代原 sparse_dense_at + sparse_version_at 两次独立查找
            if (!set_ || !e.is_valid()) [[unlikely]] return false;
            uint32_t ver = 0;
            uint32_t dense = set_->sparse_find(e.index(), ver);
            if (dense == single_class_set::dense_invalid) [[unlikely]] return false;
            return ver == e.version();
        }

        [[nodiscard]] T* get_component_for_entity(entity e) noexcept
        {
            return set_ ? set_->template get_ptr_fast<T>(e) : nullptr;
        }

        [[nodiscard]] entity get_first_entity() const noexcept
        {
            if (!set_ || set_->size() == 0) [[unlikely]] return entity{};
            auto& indices = set_->get_entity_indices();
            if (!set_->has_tombstones()) [[likely]]
            {
                return entity(indices[0], set_->get_version_unchecked(indices[0]));
            }
            for (size_t i = 0; i < indices.size(); ++i)
            {
                if (set_->is_dense_slot_live(i))
                {
                    return entity(indices[i], set_->get_version_unchecked(indices[i]));
                }
            }
            return entity{};
        }

        [[nodiscard]] entity get_last_entity() const noexcept
        {
            if (!set_ || set_->size() == 0) [[unlikely]] return entity{};
            auto& indices = set_->get_entity_indices();
            if (!set_->has_tombstones()) [[likely]]
            {
                const size_t last = indices.size() - 1;
                return entity(indices[last], set_->get_version_unchecked(indices[last]));
            }
            for (size_t i = indices.size(); i > 0; --i)
            {
                const size_t k = i - 1;
                if (set_->is_dense_slot_live(k))
                {
                    return entity(indices[k], set_->get_version_unchecked(indices[k]));
                }
            }
            return entity{};
        }

        [[nodiscard]] entity get_entity_at_index(size_t index) const noexcept
        {
            if (!set_ || set_->size() == 0) [[unlikely]] return entity{};
            auto& indices = set_->get_entity_indices();
            if (!set_->has_tombstones()) [[likely]]
            {
                if (index >= set_->size()) [[unlikely]] return entity{};
                return entity(indices[index], set_->get_version_unchecked(indices[index]));
            }
            size_t live_seen = 0;
            for (size_t i = 0; i < indices.size(); ++i)
            {
                if (!set_->is_dense_slot_live(i)) [[unlikely]] continue;
                if (live_seen == index)
                {
                    return entity(indices[i], set_->get_version_unchecked(indices[i]));
                }
                ++live_seen;
            }
            return entity{};
        }

        [[nodiscard]] T* get_component_at_index(size_t index) noexcept
        {
            if (!set_ || index >= set_->size()) [[unlikely]] return nullptr;
            // 用缓存的 typed_pool_data_ 直接寻址, 跳过 dense<T>::data() 间接读
            T* data = set_->template get_typed_pool_data_ptr<T>();
            return data ? data + index : nullptr;
        }

        template <typename Func>
        void for_each(Func&& func) noexcept
        {
            resolve_set();
            if (!set_) [[unlikely]] return;
            auto* pool = set_->template get_typed_pool_ptr<T>();
            if (!pool) [[unlikely]] return;

            // 迭代守卫: 期间结构变更延迟到遍历结束, n/data/indices 稳定, 快速路径零额外开销
            iteration_guard guard(set_);

            // 有墓碑时改走过滤遍历
            if (set_->has_tombstones()) [[unlikely]]
            {
                for_each_filtered_(std::forward<Func>(func), pool);
                return;
            }

            if constexpr (std::is_invocable_v<Func, entity, T&>)
            {
                auto& indices = set_->get_entity_indices();
                auto& versions = set_->get_entity_versions();
                const size_t n = indices.size();
                // 若 versions_ 已同步, 走连续读快速路径, 避免 sparse_entry 间接查找
                if (versions.size() >= n) [[likely]]
                {
                    const uint32_t* idx_data = indices.data();
                    const uint32_t* ver_data = versions.data();
                    T* data = pool->data();
                    // 朴素循环: 手动展开会抑制编译器对归约型 func 的 SLP 向量化, 交由编译器展开
                    for (size_t i = 0; i < n; ++i)
                    {
                        entity e(idx_data[i], ver_data[i]);
                        func(e, data[i]);
                    }
                }
                else
                {
                    // 回退路径: versions_ 未同步 (旧数据), 走 sparse_entry 查找
                    for (size_t i = 0; i < n; ++i)
                    {
                        uint32_t eid = indices[i];
                        uint32_t ver = set_->sparse_version_at(eid);
                        entity e(eid, ver);
                        func(e, (*pool)[i]);
                    }
                }
            }
            else
            {
                T* data = pool->data();
                const size_t n = pool->size();
                // 8x 循环展开 (无 entity 版本)
                const size_t n8 = n & ~size_t{7};
                size_t i = 0;
                for (; i < n8; i += 8)
                {
                    func(data[i]);
                    func(data[i + 1]);
                    func(data[i + 2]);
                    func(data[i + 3]);
                    func(data[i + 4]);
                    func(data[i + 5]);
                    func(data[i + 6]);
                    func(data[i + 7]);
                }
                for (; i < n; ++i)
            {
                func(data[i]);
            }
        }
    }

        // 逐槽判活的过滤遍历: versions_ 全量同步且无 version 0 活槽时,
        // 按槽直读 versions_[i] 判活 (entity 分支一次加载兼取 version),
        // 消除 dense_[i]→sparse_[eid] 依赖 load 链; 否则回退 sparse 权威查找
        template <typename Func>
        void for_each_filtered_(Func&& func, dense<T>* pool) noexcept
        {
            auto& indices = set_->get_entity_indices();
            const size_t n = indices.size();
            const bool ver_filter = set_->can_filter_by_version();
            if constexpr (std::is_invocable_v<Func, entity, T&>)
            {
                if (ver_filter) [[likely]]
                {
                    const uint32_t* idx_data = indices.data();
                    const uint32_t* ver_data = set_->get_entity_versions().data();
                    T* data = pool->data();
                    // 朴素循环: 手动展开会抑制编译器对归约型 func 的 SLP 向量化
                    for (size_t i = 0; i < n; ++i)
                    {
                        const uint32_t ver = ver_data[i];
                        if (ver == 0) [[unlikely]] continue;
                        func(entity(idx_data[i], ver), data[i]);
                    }
                }
                else
                {
                    for (size_t i = 0; i < n; ++i)
                    {
                        const auto& se = set_->dense_slot_entry(i);
                        if (se.dense != i) [[unlikely]] continue;
                        func(entity(indices[i], se.version), (*pool)[i]);
                    }
                }
            }
            else
            {
                if (ver_filter) [[likely]]
                {
                    const uint32_t* ver_data = set_->get_entity_versions().data();
                    T* data = pool->data();
                    for (size_t i = 0; i < n; ++i)
                    {
                        if (ver_data[i] == 0) [[unlikely]] continue;
                        func(data[i]);
                    }
                }
                else
                {
                    for (size_t i = 0; i < n; ++i)
                    {
                        if (!set_->is_dense_slot_live(i)) [[unlikely]] continue;
                        func((*pool)[i]);
                    }
                }
            }
        }

        // ======================== single_view::paged_view ========================
        class paged_view
        {
        private:
            single_view base_;
            size_t offset_;
            size_t limit_;

        public:
            paged_view(single_view base, size_t offset, size_t limit) noexcept
                : base_(base), offset_(offset), limit_(limit) {}

            [[nodiscard]] size_t size() const noexcept
            {
                size_t base_sz = base_.size();
                if (offset_ >= base_sz) return 0;
                size_t rem = base_sz - offset_;
                return rem < limit_ ? rem : limit_;
            }

            [[nodiscard]] bool empty() const noexcept { return size() == 0; }

            template <typename Func>
            void for_each(Func&& func) noexcept
            {
                size_t skipped = 0;
                size_t processed = 0;
                if constexpr (std::is_invocable_v<Func, entity, T&>)
                {
                    base_.for_each([&](entity e, T& comp) {
                        if (skipped < offset_)
                        {
                            ++skipped;
                            return;
                        }
                        if (processed >= limit_) return;
                        ++processed;
                        func(e, comp);
                    });
                }
                else
                {
                    base_.for_each([&](T& comp) {
                        if (skipped < offset_)
                        {
                            ++skipped;
                            return;
                        }
                        if (processed >= limit_) return;
                        ++processed;
                        func(comp);
                    });
                }
            }
        };

        auto page(size_t offset, size_t limit) noexcept
        {
            return paged_view(*this, offset, limit);
        }

        // ======================== single_view::sorted_component_view ========================
        template <typename Compare>
        class sorted_component_view
        {
        private:
            static constexpr size_t prefetch_distance_ = sizeof(T) <= 16 ? 32 : (sizeof(T) <= 64 ? 16 : 8);

            single_view base_;
            Compare cmp_;
            dense<size_t> sorted_indices_;
            dense<size_t> radix_temp_buf_;
            dense<T> sorted_pool_copy_;
            dense<entity> sorted_entities_;
            uint64_t last_version_{0};
            bool needs_rebuild_{true};

            void rebuild() noexcept
            {
                sorted_indices_.clear();
                sorted_pool_copy_.clear();
                sorted_entities_.clear();
                if (!base_.set_) [[unlikely]] return;
                auto* pool = base_.set_->template get_typed_pool_ptr<T>();
                if (!pool) [[unlikely]] return;

                const size_t n = pool->size();
                if (n == 0) [[unlikely]]
                {
                    last_version_ = base_.set_->get_pool_version();
                    needs_rebuild_ = false;
                    return;
                }

                T* pool_data = pool->data();
                const bool tomb = base_.set_->has_tombstones();

                sorted_indices_.increase_capacity(n);
                for (size_t i = 0; i < n; ++i)
                {
                    if (tomb && !base_.set_->is_dense_slot_live(i)) [[unlikely]] continue;
                    sorted_indices_.emplace_back(i);
                }
                const size_t m = sorted_indices_.size();

                size_t* idx_data = sorted_indices_.data();

                if constexpr (std::is_same_v<std::decay_t<Compare>, std::less<T>>)
                {
                    tiered_sort_indices<T>(idx_data, pool_data, m);
                }
                else
                {
                    // MinGW+AVX2 下 std::sort+lambda 会崩溃, 使用 pdqsort 替代
                    pdqsort<size_t>(idx_data, m,
                        [pool_data, this](size_t a, size_t b) {
                            return cmp_(pool_data[a], pool_data[b]);
                        });
                }

                auto& indices = base_.set_->get_entity_indices();
                auto& versions = base_.set_->get_entity_versions();
                sorted_pool_copy_.increase_capacity(m);
                sorted_entities_.increase_capacity(m);
                // versions_ 已同步时走顺序读快速路径, 避免 sparse_entry 随机访问
                if (versions.size() >= n) [[likely]]
                {
                    const uint32_t* idx_src = indices.data();
                    const uint32_t* ver_data = versions.data();
                    for (size_t i = 0; i < m; ++i)
                    {
                        size_t idx = sorted_indices_[i];
                        sorted_pool_copy_.emplace_back(pool_data[idx]);
                        sorted_entities_.emplace_back(entity(idx_src[idx], ver_data[idx]));
                    }
                }
                else
                {
                    for (size_t i = 0; i < m; ++i)
                    {
                        size_t idx = sorted_indices_[i];
                        sorted_pool_copy_.emplace_back(pool_data[idx]);
                        uint32_t eid = indices[idx];
                        uint32_t ver = base_.set_->sparse_version_at(eid);
                        sorted_entities_.emplace_back(entity(eid, ver));
                    }
                }

                last_version_ = base_.set_->get_pool_version();
                needs_rebuild_ = false;
            }

            void ensure_fresh() noexcept
            {
                if (base_.set_ && base_.set_->get_pool_version() != last_version_)
                    rebuild();
            }

        public:
            sorted_component_view(single_view base, Compare cmp) noexcept
                : base_(base), cmp_(std::move(cmp))
            {
                rebuild();
            }

            [[nodiscard]] size_t size() const noexcept { return sorted_pool_copy_.size(); }
            [[nodiscard]] bool empty() const noexcept { return sorted_pool_copy_.empty(); }

            template <typename Func>
            void for_each(Func&& func) noexcept
            {
                ensure_fresh();
                const size_t n = sorted_pool_copy_.size();
                if (n == 0) return;
                iteration_guard guard(base_.set_);

                T* data = sorted_pool_copy_.data();
                entity* ents = sorted_entities_.data();

                if constexpr (std::is_invocable_v<Func, entity, T&>)
                {
                    for (size_t i = 0; i < n; ++i)
                    {
                        if (i + prefetch_distance_ < n) [[likely]]
                        {
                            LCF_PREFETCH_R(&data[i + prefetch_distance_]);
                            LCF_PREFETCH_R(&ents[i + prefetch_distance_]);
                        }
                        func(ents[i], data[i]);
                    }
                }
                else
                {
                    for (size_t i = 0; i < n; ++i)
                    {
                        if (i + prefetch_distance_ < n) [[likely]]
                            LCF_PREFETCH_R(&data[i + prefetch_distance_]);
                        func(data[i]);
                    }
                }
            }
        };

        template <typename Compare>
        auto sorted_by_component(Compare&& cmp) noexcept
        {
            return sorted_component_view<Compare>(*this, std::forward<Compare>(cmp));
        }

        // ======================== single_view::grouped_component_view ========================
        template <typename KeyType, typename KeyFunc>
        class grouped_component_view
        {
        private:
            single_view base_;
            KeyFunc key_func_;
            dense<size_t> sorted_indices_;
            dense<KeyType> group_keys_;
            dense<size_t> group_starts_;
            uint64_t last_version_{0};
            bool needs_rebuild_{true};

            void rebuild() noexcept
            {
                sorted_indices_.clear();
                group_keys_.clear();
                group_starts_.clear();
                if (!base_.set_) [[unlikely]] return;
                auto* pool = base_.set_->template get_typed_pool_ptr<T>();
                if (!pool) [[unlikely]] return;

                const size_t n = pool->size();
                T* pool_data = pool->data();
                const bool tomb = base_.set_->has_tombstones();

                struct sort_entry { KeyType key; size_t index; };
                dense<sort_entry> entries;
                entries.increase_capacity(n);

                for (size_t i = 0; i < n; ++i)
                {
                    if (tomb && !base_.set_->is_dense_slot_live(i)) [[unlikely]] continue;
                    entries.emplace_back(sort_entry{key_func_(pool_data[i]), i});
                }
                const size_t m = entries.size();
                if (m == 0) [[unlikely]]
                {
                    last_version_ = base_.set_->get_pool_version();
                    needs_rebuild_ = false;
                    return;
                }

                if constexpr (is_radix_sortable_v<KeyType>)
                {
                    radix_sort_entries<KeyType>(entries.data(), m);
                }
                else
                {
                    // MinGW+AVX2 下 std::sort+lambda 会崩溃, 使用 tiered_sort 替代
                    tiered_sort(entries.data(), m, [](const sort_entry& a, const sort_entry& b) {
                        return a.key < b.key;
                    });
                }

                sorted_indices_.resize_fill(m, size_t{0});
                group_keys_.resize_fill(m, KeyType{});
                for (size_t i = 0; i < m; ++i)
                {
                    sorted_indices_[i] = entries[i].index;
                    group_keys_[i] = entries[i].key;
                }

                group_starts_.emplace_back(0);
                for (size_t i = 1; i < m; ++i)
                {
                    if (group_keys_[i] != group_keys_[i - 1])
                        group_starts_.emplace_back(i);
                }

                last_version_ = base_.set_->get_pool_version();
                needs_rebuild_ = false;
            }

            void ensure_fresh() noexcept
            {
                if (base_.set_ && base_.set_->get_pool_version() != last_version_)
                    rebuild();
            }

        public:
            grouped_component_view(single_view base, KeyFunc key_func) noexcept
                : base_(base), key_func_(std::move(key_func))
            {
                rebuild();
            }

            [[nodiscard]] size_t size() const noexcept { return sorted_indices_.size(); }
            [[nodiscard]] bool empty() const noexcept { return sorted_indices_.empty(); }
            [[nodiscard]] size_t group_count() const noexcept { return group_starts_.size(); }

            template <typename Func>
            void for_each(Func&& func) noexcept
            {
                ensure_fresh();
                if (sorted_indices_.empty()) return;

                iteration_guard guard(base_.set_);
                T* data = base_.set_->template get_typed_pool_data_ptr<T>();
                if (!data) [[unlikely]] return;
                auto& indices = base_.set_->get_entity_indices();
                auto& versions = base_.set_->get_entity_versions();
                const size_t n = sorted_indices_.size();

                if constexpr (std::is_invocable_v<Func, entity, T&>)
                {
                    // versions_ 已同步时走顺序读, 避免 sparse_entry 随机访问
                    if (versions.size() >= indices.size()) [[likely]]
                    {
                        const uint32_t* idx_data = indices.data();
                        const uint32_t* ver_data = versions.data();
                        const size_t* sorted = sorted_indices_.data();
                        for (size_t i = 0; i < n; ++i)
                        {
                            if (i + 32 < n) [[likely]]
                                LCF_PREFETCH_R(&data[sorted[i + 32]]);
                            size_t idx = sorted[i];
                            entity e(idx_data[idx], ver_data[idx]);
                            func(e, data[idx]);
                        }
                    }
                    else
                    {
                        for (size_t i = 0; i < n; ++i)
                        {
                            if (i + 32 < n) [[likely]]
                                LCF_PREFETCH_R(&data[sorted_indices_[i + 32]]);
                            size_t idx = sorted_indices_[i];
                            uint32_t eid = indices[idx];
                            uint32_t ver = base_.set_->sparse_version_at(eid);
                            entity e(eid, ver);
                            func(e, data[idx]);
                        }
                    }
                }
                else
                {
                    const size_t* sorted = sorted_indices_.data();
                    for (size_t i = 0; i < n; ++i)
                    {
                        if (i + 32 < n) [[likely]]
                            LCF_PREFETCH_R(&data[sorted[i + 32]]);
                        func(data[sorted[i]]);
                    }
                }
            }

            template <typename Func>
            void for_each_group(Func&& func) noexcept
            {
                ensure_fresh();
                if (sorted_indices_.empty()) return;

                iteration_guard guard(base_.set_);
                for (size_t g = 0; g < group_starts_.size(); ++g)
                {
                    size_t start = group_starts_[g];
                    size_t end = (g + 1 < group_starts_.size()) ? group_starts_[g + 1] : sorted_indices_.size();
                    KeyType key = group_keys_[start];
                    func(key, start, end);
                }
            }
        };

        template <typename KeyFunc>
        auto sorted_by_component_value(KeyFunc&& key_func) noexcept
        {
            using KeyType = std::invoke_result_t<KeyFunc, T&>;
            return grouped_component_view<KeyType, KeyFunc>(*this, std::forward<KeyFunc>(key_func));
        }

        // ======================== single_view::changed_view ========================
        class changed_view
        {
        private:
            single_view base_;
            uint64_t last_version_{0};
            size_t changed_count_{0};
            bool tomb_{false};
            bool needs_rebuild_{true};

            void rebuild() noexcept
            {
                base_.resolve_set();
                if (!base_.set_) [[unlikely]]
                {
                    changed_count_ = 0;
                    needs_rebuild_ = false;
                    return;
                }

                uint64_t cur = base_.set_->get_pool_version();
                if (cur == last_version_)
                {
                    changed_count_ = 0;
                    needs_rebuild_ = false;
                    return;
                }
                last_version_ = cur;

                // pool_version 变化: 全部实体均为 changed, 无需存储 indices
                // for_each 直接顺序遍历 [0, n)
                auto* pool = base_.set_->template get_typed_pool_ptr<T>();
                tomb_ = base_.set_->has_tombstones();
                changed_count_ = pool ? (tomb_ ? base_.set_->live_count() : pool->size()) : 0;
                needs_rebuild_ = false;
            }

            void ensure_fresh() noexcept
            {
                if (!needs_rebuild_) return;
                rebuild();
            }

        public:
            changed_view(single_view base) noexcept : base_(base)
            {
                rebuild();
            }

            [[nodiscard]] size_t size() const noexcept { return changed_count_; }
            [[nodiscard]] bool empty() const noexcept { return changed_count_ == 0; }

            void reset_tracking() noexcept
            {
                last_version_ = 0;
                changed_count_ = 0;
                needs_rebuild_ = true;
            }

            template <typename Func>
            void for_each(Func&& func) noexcept
            {
                ensure_fresh();
                needs_rebuild_ = true;
                if (changed_count_ == 0) return;

                iteration_guard guard(base_.set_);
                T* data = base_.set_->template get_typed_pool_data_ptr<T>();
                if (!data) [[unlikely]] return;

                if (tomb_) [[unlikely]]
                {
                    auto* pool = base_.set_->template get_typed_pool_ptr<T>();
                    if (!pool) [[unlikely]] return;
                    auto& indices = base_.set_->get_entity_indices();
                    for (size_t i = 0; i < indices.size(); ++i)
                    {
                        if (!base_.set_->is_dense_slot_live(i)) [[unlikely]] continue;
                        uint32_t eid = indices[i];
                        entity e(eid, base_.set_->sparse_version_at(eid));
                        if constexpr (std::is_invocable_v<Func, entity, T&>)
                            func(e, (*pool)[i]);
                        else
                            func((*pool)[i]);
                    }
                    return;
                }

                auto& indices = base_.set_->get_entity_indices();
                auto& versions = base_.set_->get_entity_versions();
                const size_t n = changed_count_;

                if constexpr (std::is_invocable_v<Func, entity, T&>)
                {
                    // versions_ 已同步时走顺序读, 避免 sparse_entry 随机访问
                    if (versions.size() >= indices.size()) [[likely]]
                    {
                        const uint32_t* idx_data = indices.data();
                        const uint32_t* ver_data = versions.data();
                        // 朴素循环: 手动展开会抑制编译器对归约型 func 的 SLP 向量化
                        for (size_t i = 0; i < n; ++i)
                        {
                            entity e(idx_data[i], ver_data[i]);
                            func(e, data[i]);
                        }
                    }
                    else
                    {
                        for (size_t i = 0; i < n; ++i)
                        {
                            uint32_t eid = indices[i];
                            uint32_t ver = base_.set_->sparse_version_at(eid);
                            entity e(eid, ver);
                            func(e, data[i]);
                        }
                    }
                }
                else
                {
                    // 8x 循环展开 (无 entity 版本)
                    const size_t n8 = n & ~size_t{7};
                    size_t i = 0;
                    for (; i < n8; i += 8)
                    {
                        func(data[i]);
                        func(data[i + 1]);
                        func(data[i + 2]);
                        func(data[i + 3]);
                        func(data[i + 4]);
                        func(data[i + 5]);
                        func(data[i + 6]);
                        func(data[i + 7]);
                    }
                    for (; i < n; ++i)
                    {
                        func(data[i]);
                    }
                }
            }
        };

        auto track_changes() noexcept
        {
            return changed_view(*this);
        }

        // ======================== single_view::filter_changed ========================
        class filter_changed_view
        {
        private:
            single_view base_;
            // 观测值按实体身份(index+version)键控, 非 dense 槽位 → compaction 搬移后不误报
            struct obs_entry { uint64_t handle{0}; uint64_t observed{0}; };
            dense<obs_entry> obs_by_entity_;
            dense<size_t> changed_indices_;
            bool needs_rebuild_{true};
            uint64_t last_pool_version_{0};
            size_t tracked_live_count_{0};

            void rebuild() noexcept
            {
                changed_indices_.clear();
                base_.resolve_set();
                if (!base_.set_) [[unlikely]] { needs_rebuild_ = false; return; }
                auto* pool = base_.set_->template get_typed_pool_ptr<T>();
                if (!pool) [[unlikely]] { needs_rebuild_ = false; return; }

                const size_t n = pool->size();
                const uint64_t pv = base_.set_->get_pool_version();
                const size_t live = base_.set_->live_count();
                // 快速路径: 无结构变更(pool_version+live 数不变) → 槽位稳定, 免重扫
                if (pv == last_pool_version_ && tracked_live_count_ == live) [[likely]]
                {
                    needs_rebuild_ = false;
                    return;
                }

                auto& indices = base_.set_->get_entity_indices();
                auto& versions = base_.set_->get_entity_versions();
                const bool ver_sync = versions.size() >= indices.size();
                const auto* trk = base_.set_->get_entity_change_tracking_data();
                const bool tomb = base_.set_->has_tombstones();
                changed_indices_.increase_capacity(n);
                for (size_t ii = 0; ii < n; ++ii)
                {
                    if (tomb && !base_.set_->is_dense_slot_live(ii)) [[unlikely]] continue;
                    const uint32_t eid = indices[ii];
                    const uint32_t ver = ver_sync ? versions[ii] : base_.set_->sparse_version_at(eid);
                    const uint64_t handle = (static_cast<uint64_t>(eid) << 32) | ver;
                    while (obs_by_entity_.size() <= eid)
                    {
                        obs_by_entity_.emplace_back(obs_entry{});
                    }
                    obs_entry& oe = obs_by_entity_[eid];
                    // 身份匹配用旧观测; 新身份(新增/索引复用) prev=0 → 视为 changed
                    const uint64_t prev = (oe.handle == handle) ? oe.observed : 0;
                    const uint64_t cur = trk[ii].change_version;
                    if (cur != prev)
                    {
                        changed_indices_.emplace_back(ii);
                    }
                    oe.handle = handle;
                    oe.observed = cur;
                }
                tracked_live_count_ = live;
                last_pool_version_ = pv;
                needs_rebuild_ = false;
            }

        public:
            filter_changed_view(single_view base) noexcept : base_(base) { rebuild(); }

            [[nodiscard]] size_t size() const noexcept { return changed_indices_.size(); }
            [[nodiscard]] bool empty() const noexcept { return changed_indices_.empty(); }

            void reset_tracking() noexcept
            {
                obs_by_entity_.clear();
                tracked_live_count_ = 0;
                changed_indices_.clear();
                needs_rebuild_ = true;
            }

            template <typename Func>
            void for_each(Func&& func) noexcept
            {
                base_.resolve_set();
                if (base_.set_ && base_.set_->get_pool_version() != last_pool_version_)
                    needs_rebuild_ = true;
                if (needs_rebuild_) rebuild();
                needs_rebuild_ = true;
                if (changed_indices_.empty()) return;
                iteration_guard guard(base_.set_);

                T* data = base_.set_->template get_typed_pool_data_ptr<T>();
                if (!data) [[unlikely]] return;
                auto& indices = base_.set_->get_entity_indices();
                auto& versions = base_.set_->get_entity_versions();
                const size_t n = changed_indices_.size();

                if constexpr (std::is_invocable_v<Func, entity, T&>)
                {
                    // versions_ 已同步时走顺序读, 避免 sparse_entry 随机访问
                    if (versions.size() >= indices.size()) [[likely]]
                    {
                        const uint32_t* idx_data = indices.data();
                        const uint32_t* ver_data = versions.data();
                        const size_t* changed = changed_indices_.data();
                        for (size_t i = 0; i < n; ++i)
                        {
                            size_t idx = changed[i];
                            entity e(idx_data[idx], ver_data[idx]);
                            func(e, data[idx]);
                        }
                    }
                    else
                    {
                        for (size_t i = 0; i < n; ++i)
                        {
                            size_t idx = changed_indices_[i];
                            uint32_t eid = indices[idx];
                            uint32_t ver = base_.set_->sparse_version_at(eid);
                            entity e(eid, ver);
                            func(e, data[idx]);
                        }
                    }
                }
                else
                {
                    const size_t* changed = changed_indices_.data();
                    for (size_t i = 0; i < n; ++i)
                    {
                        func(data[changed[i]]);
                    }
                }
            }
        };

        auto filter_changed() noexcept
        {
            return filter_changed_view(*this);
        }

        // ======================== single_view::filter_added ========================
        class filter_added_view
        {
        private:
            single_view base_;
            // 观测值按实体身份(index+version)键控, 非 dense 槽位 → compaction 搬移后不误报
            struct obs_entry { uint64_t handle{0}; uint64_t observed{0}; };
            dense<obs_entry> obs_by_entity_;
            dense<size_t> added_indices_;
            bool needs_rebuild_{true};
            uint64_t last_pool_version_{0};
            uint64_t baseline_added_counter_{0};
            size_t tracked_live_count_{0};

            void rebuild() noexcept
            {
                added_indices_.clear();
                base_.resolve_set();
                if (!base_.set_) [[unlikely]] { needs_rebuild_ = false; return; }
                auto* pool = base_.set_->template get_typed_pool_ptr<T>();
                if (!pool) [[unlikely]] { needs_rebuild_ = false; return; }

                const size_t n = pool->size();
                const uint64_t pv = base_.set_->get_pool_version();
                const size_t live = base_.set_->live_count();
                // 快速路径: 无结构变更(pool_version+live 数不变) → 槽位稳定, 免重扫
                if (pv == last_pool_version_ && tracked_live_count_ == live) [[likely]]
                {
                    needs_rebuild_ = false;
                    return;
                }

                auto& indices = base_.set_->get_entity_indices();
                auto& versions = base_.set_->get_entity_versions();
                const bool ver_sync = versions.size() >= indices.size();
                const auto* trk = base_.set_->get_entity_change_tracking_data();
                const bool tomb = base_.set_->has_tombstones();
                added_indices_.increase_capacity(n);
                // 环回安全序数比较: added_version 为 32 位截断, 跨度 < 2^31 时判定正确
                const uint32_t base32 = static_cast<uint32_t>(baseline_added_counter_);
                for (size_t ii = 0; ii < n; ++ii)
                {
                    if (tomb && !base_.set_->is_dense_slot_live(ii)) [[unlikely]] continue;
                    const uint32_t eid = indices[ii];
                    const uint32_t ver = ver_sync ? versions[ii] : base_.set_->sparse_version_at(eid);
                    const uint64_t handle = (static_cast<uint64_t>(eid) << 32) | ver;
                    while (obs_by_entity_.size() <= eid)
                    {
                        obs_by_entity_.emplace_back(obs_entry{});
                    }
                    obs_entry& oe = obs_by_entity_[eid];
                    const uint64_t prev = (oe.handle == handle) ? oe.observed : 0;
                    const uint64_t cur = trk[ii].added_version;
                    const bool added_after_base =
                        static_cast<int32_t>(static_cast<uint32_t>(cur) - base32) > 0;
                    if (added_after_base && cur != prev)
                    {
                        added_indices_.emplace_back(ii);
                    }
                    oe.handle = handle;
                    oe.observed = cur;
                }
                tracked_live_count_ = live;
                last_pool_version_ = pv;
                needs_rebuild_ = false;
            }

        public:
            filter_added_view(single_view base) noexcept : base_(base)
            {
                base_.resolve_set();
                if (base_.set_)
                    baseline_added_counter_ = base_.set_->get_global_added_counter();
                rebuild();
            }

            [[nodiscard]] size_t size() const noexcept { return added_indices_.size(); }
            [[nodiscard]] bool empty() const noexcept { return added_indices_.empty(); }

            void reset_tracking() noexcept
            {
                obs_by_entity_.clear();
                tracked_live_count_ = 0;
                added_indices_.clear();
                needs_rebuild_ = true;
                baseline_added_counter_ = 0;
            }

            template <typename Func>
            void for_each(Func&& func) noexcept
            {
                base_.resolve_set();
                if (base_.set_ && base_.set_->get_pool_version() != last_pool_version_)
                    needs_rebuild_ = true;
                if (needs_rebuild_) rebuild();
                needs_rebuild_ = true;
                if (added_indices_.empty()) return;
                iteration_guard guard(base_.set_);

                T* data = base_.set_->template get_typed_pool_data_ptr<T>();
                if (!data) [[unlikely]] return;
                auto& indices = base_.set_->get_entity_indices();
                auto& versions = base_.set_->get_entity_versions();
                const size_t n = added_indices_.size();

                if constexpr (std::is_invocable_v<Func, entity, T&>)
                {
                    if (versions.size() >= indices.size()) [[likely]]
                    {
                        const uint32_t* idx_data = indices.data();
                        const uint32_t* ver_data = versions.data();
                        const size_t* added = added_indices_.data();
                        for (size_t i = 0; i < n; ++i)
                        {
                            size_t idx = added[i];
                            entity e(idx_data[idx], ver_data[idx]);
                            func(e, data[idx]);
                        }
                    }
                    else
                    {
                        for (size_t i = 0; i < n; ++i)
                        {
                            size_t idx = added_indices_[i];
                            uint32_t eid = indices[idx];
                            uint32_t ver = base_.set_->sparse_version_at(eid);
                            entity e(eid, ver);
                            func(e, data[idx]);
                        }
                    }
                }
                else
                {
                    const size_t* added = added_indices_.data();
                    for (size_t i = 0; i < n; ++i)
                    {
                        func(data[added[i]]);
                    }
                }
            }
        };

        auto filter_added() noexcept
        {
            return filter_added_view(*this);
        }

        // ======================== single_view::exactly_one ========================
        [[nodiscard]] T& exactly_one() noexcept
        {
            resolve_set();
            const size_t live = set_ ? set_->live_count() : 0;
            if (live != 1) [[unlikely]]
            {
                (void)::report_error(om_err_invalid_entity, ::om_error_site{"single_view::exactly_one", nullptr, live, std::source_location::current()});
                return fallback_component();
            }
            auto* pool = set_->template get_typed_pool_ptr<T>();
            if (pool == nullptr || pool->size() == 0) [[unlikely]]
            {
                (void)::report_error(om_err_invalid_entity, ::om_error_site{"single_view::exactly_one", "pool", live, std::source_location::current()});
                return fallback_component();
            }
            size_t slot = 0;
            if (set_->has_tombstones()) [[unlikely]]
            {
                while (slot < pool->size() && !set_->is_dense_slot_live(slot)) { ++slot; }
            }
            if (slot >= pool->size()) [[unlikely]]
            {
                (void)::report_error(om_err_invalid_entity, ::om_error_site{"single_view::exactly_one", "slot", live, std::source_location::current()});
                return fallback_component();
            }
            return (*pool)[slot];
        }

        [[nodiscard]] const T& exactly_one() const noexcept
        {
            const size_t live = set_ ? set_->live_count() : 0;
            if (live != 1) [[unlikely]]
            {
                (void)::report_error(om_err_invalid_entity, ::om_error_site{"single_view::exactly_one", nullptr, live, std::source_location::current()});
                return fallback_component();
            }
            const auto* pool = set_->template get_typed_pool_ptr<T>();
            if (pool == nullptr || pool->size() == 0) [[unlikely]]
            {
                (void)::report_error(om_err_invalid_entity, ::om_error_site{"single_view::exactly_one", "pool", live, std::source_location::current()});
                return fallback_component();
            }
            size_t slot = 0;
            if (set_->has_tombstones()) [[unlikely]]
            {
                while (slot < pool->size() && !set_->is_dense_slot_live(slot)) { ++slot; }
            }
            if (slot >= pool->size()) [[unlikely]]
            {
                (void)::report_error(om_err_invalid_entity, ::om_error_site{"single_view::exactly_one", "slot", live, std::source_location::current()});
                return fallback_component();
            }
            return (*pool)[slot];
        }
    };
