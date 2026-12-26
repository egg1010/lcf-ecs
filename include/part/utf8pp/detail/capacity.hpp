#pragma once
// 容量/访问/迭代器接口

    // === 容量 ===
    // 码点计数在所有构造/修改后始终有效
    [[nodiscard]] LCF_FORCE_INLINE size_t size() const noexcept { return cp_count_; }
    [[nodiscard]] LCF_FORCE_INLINE size_t length() const noexcept { return cp_count_; }
    [[nodiscard]] size_t byte_size() const noexcept { return byte_size_; }
    [[nodiscard]] size_t capacity() const noexcept { return byte_capacity_; }
    [[nodiscard]] bool empty() const noexcept { return byte_size_ == 0; }
    [[nodiscard]] constexpr bool is_sso() const noexcept { return data_ == sso_buffer_; }
    [[nodiscard]] constexpr size_t sso_capacity() const noexcept { return SSO_CAPACITY; }

    // === 字节级访问 ===
    // 越界返回 '\0'
    [[nodiscard]] char byte_at(size_t byte_idx) const noexcept
    {
        if (byte_idx >= byte_size_ || !data_) return '\0';
        return data_[byte_idx];
    }
    // 字节访问 (带边界检查, 越界上报 om_err_out_of_range 并返回 '\0')
    [[nodiscard]] char at_byte(size_t byte_idx) const
    {
        if (byte_idx >= byte_size_ || !data_)
        {
            (void)::report_error(om_err_out_of_range, ::om_error_site{"utf8pp::at_byte", nullptr, byte_idx, std::source_location::current()});
            return '\0';
        }
        return data_[byte_idx];
    }
    // 字节级子串 (不验证 UTF-8 边界)
    [[nodiscard]] utf8pp byte_substr(size_t byte_pos, size_t byte_len = npos) const
    {
        if (byte_pos >= byte_size_ || !data_) return utf8pp();
        if (byte_len > byte_size_ - byte_pos) byte_len = byte_size_ - byte_pos;
        return utf8pp(data_ + byte_pos, byte_len);
    }
    // 字节偏移 → 码点索引 (越界或非码点起点返回 npos)
    [[nodiscard]] size_t byte_to_cp_idx(size_t byte_idx) const noexcept
    {
        return byte_idx_to_cp_idx(byte_idx);
    }
    // 码点索引 → 字节偏移 (越界返回 byte_size_)
    [[nodiscard]] size_t cp_to_byte_idx(size_t cp_idx) const noexcept
    {
        ensure_cp_info();
        if (cp_idx >= cp_count_) return byte_size_;
        return cp_byte_offset(cp_idx);
    }

    void reserve(size_t byte_cap)
    {
        if (byte_cap > byte_capacity_) grow_byte_capacity(byte_cap);
    }

    // 内部字节/码点字段为 uint32_t, 实际可持有上限与之对齐
    [[nodiscard]] size_t max_size() const noexcept { return 0xFFFFFFFFu; }

    void reserve_exact(size_t byte_cap)
    {
        if (byte_cap > byte_capacity_) grow_byte_capacity(byte_cap);
    }

    // 码点偏移容量预留
    void reserve_cp(size_t cp_cap)
    {
        if (cp_cap > cp_offsets_capacity_) grow_cp_capacity(cp_cap);
    }

    [[nodiscard]] size_t cp_capacity() const noexcept { return cp_offsets_capacity_; }

    void increase_capacity(size_t new_cap)
    {
        if (new_cap > byte_capacity_) grow_byte_capacity(new_cap);
        if (new_cap > cp_offsets_capacity_) grow_cp_capacity(new_cap);
    }

    void clear() noexcept
    {
        invalidate_cp_info();
        byte_size_ = 0;
        if (data_) data_[0] = '\0';
    }

    void shrink_to_fit()
    {
        // 内联模式: 无堆分配可缩减
        if (is_sso()) return;
        // 堆模式: 内容可放入 SSO 时回退到内联
        if (byte_size_ <= SSO_CAPACITY)
        {
            char tmp_bytes[SSO_CAPACITY + 1];
            std::memcpy(tmp_bytes, data_, byte_size_ + 1);
            utf8pp_free(data_, static_cast<size_t>(byte_capacity_) + 1);
            // 保留 cp_count_, 释放 cp_offsets_/cp_cache_
            invalidate_cp_layout();
            data_ = sso_buffer_;
            byte_capacity_ = SSO_CAPACITY;
            std::memcpy(sso_buffer_, tmp_bytes, byte_size_ + 1);
            return;
        }
        // 堆模式: 缩减字节缓冲区到实际大小
        if (byte_capacity_ > byte_size_)
        {
            size_t cap = byte_size_ > 0 ? static_cast<size_t>(byte_size_) : 1;
            char* new_data = static_cast<char*>(utf8pp_alloc(cap + 1));
            if (!new_data) { memory::handle_oom(cap + 1, "utf8pp::shrink_to_fit"); return; }
            if (byte_size_ > 0) std::memcpy(new_data, data_, byte_size_);
            new_data[byte_size_] = '\0';
            utf8pp_free(data_, static_cast<size_t>(byte_capacity_) + 1);
            data_ = new_data;
            byte_capacity_ = static_cast<uint32_t>(cap);
        }
        // 堆模式: 缩减码点偏移缓冲区到实际大小 (仅已构建时)
        if (cp_info_state_ == 2 && cp_offsets_capacity_ > cp_count_)
        {
            size_t cap = cp_count_ > 0 ? static_cast<size_t>(cp_count_) : 1;
            uint32_t* new_cp = static_cast<uint32_t*>(utf8pp_alloc(cap * sizeof(uint32_t)));
            if (!new_cp) { memory::handle_oom(cap * sizeof(uint32_t), "utf8pp::shrink_to_fit_cp"); return; }
            if (cp_count_ > 0) std::memcpy(new_cp, cp_offsets_, cp_count_ * sizeof(uint32_t));
            utf8pp_free(cp_offsets_, static_cast<size_t>(cp_offsets_capacity_) * sizeof(uint32_t));
            cp_offsets_ = new_cp;
            cp_offsets_capacity_ = static_cast<uint32_t>(cap);
        }
    }

    // === 码点访问 ===
    // 越界返回 U+FFFD
    // 注: 不能标 LCF_FORCE_INLINE —— 函数尾递归调用自身, always_inline 递归
    // 在 -O1 下触发 "max-inline-insns-single limit reached" 编译错误
    [[nodiscard]] inline char32_t get(size_t cp_idx) const noexcept
    {
        if (cp_cache_) [[likely]]
        {
            if (cp_idx >= cp_count_) return U'\uFFFD';
            return cp_cache_[cp_idx];
        }
        if (cp_info_state_ != 0) [[likely]]
        {
            if (cp_idx >= cp_count_) return U'\uFFFD';
            if (uniform_byte_len_ != 0)
            {
                return char32_t(cp_at_byte_unchecked(cp_idx * uniform_byte_len_));
            }
            ensure_cp_info();
            return char32_t(cp_at_byte_unchecked(cp_byte_offset_checked(cp_idx)));
        }
        ensure_cp_count();
        return get(cp_idx);
    }

    // 无边界检查 (越界 UB, 与 std::string::operator[] 语义一致)
    // 注: 同 get(), 尾递归不可标 LCF_FORCE_INLINE
    [[nodiscard]] inline char32_t operator[](size_t cp_idx) const noexcept
    {
        if (cp_cache_) [[likely]] return cp_cache_[cp_idx];
        if (cp_info_state_ != 0) [[likely]]
        {
            if (uniform_byte_len_ != 0)
            {
                return char32_t(cp_at_byte_unchecked(cp_idx * uniform_byte_len_));
            }
            ensure_cp_info();
            return char32_t(cp_at_byte_unchecked(cp_byte_offset_checked(cp_idx)));
        }
        ensure_cp_count();
        return operator[](cp_idx);
    }

    [[nodiscard]] char32_t front() const noexcept { return get(0); }
    [[nodiscard]] char32_t back() const noexcept
    {
        ensure_cp_count();
        return get(cp_count_ > 0 ? cp_count_ - 1 : 0);
    }

    // === 字节指针访问 ===
    [[nodiscard]] const char* c_str() const noexcept { return data_ ? data_ : ""; }
    [[nodiscard]] const char* data() const noexcept { return data_ ? data_ : ""; }
    // 非 const 版本允许直接修改字节缓冲区
    // 注: 修改后必须调用 rebuild_cp_offsets(), 否则码点级接口行为未定义
    [[nodiscard]] char* data() noexcept { return data_; }
    // 修改 data() 后重建码点偏移缓存 (byte_size_ 变化需先更新)
    void rebuild_cp_offsets() noexcept
    {
        invalidate_cp_info();
        ensure_cp_info();
    }
    // 重建并设置新的字节大小
    void rebuild(size_t new_byte_size) noexcept
    {
        // 容量守卫: 超出容量写终止符会越界, 上报错误并保持原字节大小不变
        if (new_byte_size > byte_capacity_)
        {
            report_error(om_err_out_of_range, {"utf8pp::rebuild", nullptr, new_byte_size});
            return;
        }
        byte_size_ = static_cast<uint32_t>(new_byte_size);
        if (data_) data_[byte_size_] = '\0';
        invalidate_cp_info();
    }
    [[nodiscard]] std::string_view view() const noexcept { return std::string_view(data_ ? data_ : "", byte_size_); }
    [[nodiscard]] std::string_view binary_view() const noexcept { return std::string_view(data_ ? data_ : "", byte_size_); }
    [[nodiscard]] std::u8string_view u8view() const noexcept { return std::u8string_view(reinterpret_cast<const char8_t*>(data_ ? data_ : ""), byte_size_); }

    // === 迭代器 ===
    [[nodiscard]] LCF_FORCE_INLINE const_iterator begin() const noexcept
    {
        if (cp_cache_) [[likely]] return const_iterator(cp_cache_);
        ensure_cp_count();
        if (cp_count_ > 0) build_cp_cache();
        if (cp_cache_) return const_iterator(cp_cache_);
        return const_iterator(static_cast<const char32_t*>(nullptr));
    }
    [[nodiscard]] LCF_FORCE_INLINE const_iterator end() const noexcept
    {
        if (cp_cache_) [[likely]] return const_iterator(cp_cache_ + cp_count_);
        ensure_cp_count();
        if (cp_count_ > 0) build_cp_cache();
        if (cp_cache_) return const_iterator(cp_cache_ + cp_count_);
        return const_iterator(static_cast<const char32_t*>(nullptr));
    }
    [[nodiscard]] const_iterator cbegin() const noexcept { return begin(); }
    [[nodiscard]] const_iterator cend() const noexcept { return end(); }

    // 重建 cp_cache_ 并返回指向码点 idx 的迭代器 (insert/erase 后用)
    [[nodiscard]] const_iterator make_iterator(size_t idx) const noexcept
    {
        if (!cp_cache_)
        {
            ensure_cp_count();
            if (cp_count_ > 0) build_cp_cache();
        }
        if (!cp_cache_) return const_iterator(static_cast<const char32_t*>(nullptr));
        if (idx >= cp_count_) return const_iterator(cp_cache_ + cp_count_);
        return const_iterator(cp_cache_ + idx);
    }

    // === 字节迭代器接口 ===
    [[nodiscard]] const_byte_iterator byte_begin() const noexcept { return const_byte_iterator(data_ ? data_ : ""); }
    [[nodiscard]] const_byte_iterator byte_end() const noexcept { return const_byte_iterator((data_ ? data_ : "") + byte_size_); }
    [[nodiscard]] const_byte_iterator byte_cbegin() const noexcept { return byte_begin(); }
    [[nodiscard]] const_byte_iterator byte_cend() const noexcept { return byte_end(); }
    [[nodiscard]] const_byte_iterator rbyte_begin() const noexcept { return const_byte_iterator((data_ ? data_ : "") + byte_size_); }
    [[nodiscard]] const_byte_iterator rbyte_end() const noexcept { return const_byte_iterator(data_ ? data_ : ""); }
    [[nodiscard]] const_byte_iterator byte_crbegin() const noexcept { return rbyte_begin(); }
    [[nodiscard]] const_byte_iterator byte_crend() const noexcept { return rbyte_end(); }

    [[nodiscard]] const_reverse_iterator rbegin() const noexcept
    {
        ensure_cp_count();
        return const_reverse_iterator(data_ + byte_size_, data_, data_ + byte_size_, uniform_byte_len_);
    }
    [[nodiscard]] const_reverse_iterator rend() const noexcept
    {
        ensure_cp_count();
        return const_reverse_iterator(data_, data_, data_ + byte_size_, uniform_byte_len_);
    }
    [[nodiscard]] const_reverse_iterator crbegin() const noexcept { return rbegin(); }
    [[nodiscard]] const_reverse_iterator crend() const noexcept { return rend(); }
