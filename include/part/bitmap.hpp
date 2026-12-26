#pragma once
// bitmap: 通用位图容器（动态位图、编译期固定位图、非拥有视图）
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <utility>

#include "force_inline.hpp"
#include "memory/oom_handler.hpp"

namespace memory
{
class list_memory_pool;
}

using bitmap_word = std::uint64_t;
inline constexpr std::size_t bitmap_npos = static_cast<std::size_t>(-1);

struct bitmap_default_config
{
    using word_type = std::uint64_t;
    static constexpr std::size_t inline_words = 1;
    static constexpr bool bounds_check = false;
    [[maybe_unused]] static constexpr bool use_avx2_scan = false;
};

namespace bitmap_detail
{
template <typename Word>
constexpr std::size_t bit_width() noexcept
{
    return sizeof(Word) * 8;
}

template <typename Word>
constexpr Word low_mask(std::size_t bits) noexcept
{
    if (bits == 0)
    {
        return 0;
    }
    if (bits >= bit_width<Word>())
    {
        return ~Word(0);
    }
    return static_cast<Word>((Word(1) << bits) - 1);
}

template <typename Word>
constexpr Word range_mask(std::size_t begin_bit, std::size_t end_bit) noexcept
{
    return low_mask<Word>(end_bit) & ~low_mask<Word>(begin_bit);
}

template <typename Word>
LCF_NOINLINE inline void set_range_words(Word* data, std::size_t begin, std::size_t end) noexcept
{
    if (begin >= end)
    {
        return;
    }
    constexpr std::size_t bw = bit_width<Word>();
    const std::size_t first = begin / bw;
    const std::size_t last = (end - 1) / bw;
    const std::size_t first_off = begin % bw;
    const std::size_t end_off = (end - 1) % bw + 1;
    if (first == last)
    {
        data[first] |= range_mask<Word>(first_off, end_off);
        return;
    }
    data[first] |= ~low_mask<Word>(first_off);
    for (std::size_t i = first + 1; i < last; ++i)
    {
        data[i] = ~Word(0);
    }
    data[last] |= low_mask<Word>(end_off);
}

template <typename Word>
LCF_NOINLINE inline void reset_range_words(Word* data, std::size_t begin, std::size_t end) noexcept
{
    if (begin >= end)
    {
        return;
    }
    constexpr std::size_t bw = bit_width<Word>();
    const std::size_t first = begin / bw;
    const std::size_t last = (end - 1) / bw;
    const std::size_t first_off = begin % bw;
    const std::size_t end_off = (end - 1) % bw + 1;
    if (first == last)
    {
        data[first] &= ~range_mask<Word>(first_off, end_off);
        return;
    }
    data[first] &= low_mask<Word>(first_off);
    for (std::size_t i = first + 1; i < last; ++i)
    {
        data[i] = 0;
    }
    data[last] &= ~low_mask<Word>(end_off);
}

template <typename Word>
LCF_NOINLINE inline void flip_range_words(Word* data, std::size_t begin, std::size_t end) noexcept
{
    if (begin >= end)
    {
        return;
    }
    constexpr std::size_t bw = bit_width<Word>();
    const std::size_t first = begin / bw;
    const std::size_t last = (end - 1) / bw;
    const std::size_t first_off = begin % bw;
    const std::size_t end_off = (end - 1) % bw + 1;
    if (first == last)
    {
        data[first] ^= range_mask<Word>(first_off, end_off);
        return;
    }
    data[first] ^= ~low_mask<Word>(first_off);
    for (std::size_t i = first + 1; i < last; ++i)
    {
        data[i] = ~data[i];
    }
    data[last] ^= low_mask<Word>(end_off);
}

template <typename Word>
LCF_NOINLINE inline std::size_t count_range_words(const Word* data, std::size_t begin, std::size_t end) noexcept
{
    if (begin >= end)
    {
        return 0;
    }
    constexpr std::size_t bw = bit_width<Word>();
    const std::size_t first = begin / bw;
    const std::size_t last = (end - 1) / bw;
    const std::size_t first_off = begin % bw;
    const std::size_t end_off = (end - 1) % bw + 1;
    if (first == last)
    {
        return static_cast<std::size_t>(std::popcount(data[first] & range_mask<Word>(first_off, end_off)));
    }
    std::size_t total = static_cast<std::size_t>(std::popcount(data[first] & ~low_mask<Word>(first_off)));
    for (std::size_t i = first + 1; i < last; ++i)
    {
        total += static_cast<std::size_t>(std::popcount(data[i]));
    }
    total += static_cast<std::size_t>(std::popcount(data[last] & low_mask<Word>(end_off)));
    return total;
}

template <typename Word>
inline void copy_words(Word* dst, const Word* src, std::size_t count) noexcept
{
    if (count != 0)
    {
        std::memcpy(dst, src, count * sizeof(Word));
    }
}

inline memory::list_memory_pool& bitmap_allocator() noexcept;

template <typename Word>
inline Word* allocate_words(std::size_t count) noexcept;

template <typename Word>
inline void free_words(Word* data) noexcept;

} // namespace bitmap_detail

template <typename Config = bitmap_default_config>
class bitmap_view;

template <typename Config = bitmap_default_config>
class const_bitmap_view;

template <typename Config = bitmap_default_config>
class basic_bitmap
{
public:
    using config_type = Config;
    using word_type = typename Config::word_type;
    static constexpr std::size_t bits_per_word = sizeof(word_type) * 8;
    static constexpr std::size_t inline_capacity = Config::inline_words;

private:
    static constexpr std::size_t inline_storage_words = inline_capacity == 0 ? 1 : inline_capacity;

    word_type* data_{nullptr};
    std::size_t bit_count_{0};
    std::size_t capacity_words_{inline_capacity};
    std::array<word_type, inline_storage_words> inline_words_{};

    [[nodiscard]] static constexpr std::size_t words_for_bits(std::size_t bits) noexcept
    {
        return bits == 0 ? 0 : (bits - 1) / bits_per_word + 1;
    }

    word_type* data_ptr() noexcept
    {
        return data_ != nullptr ? data_ : inline_words_.data();
    }

    const word_type* data_ptr() const noexcept
    {
        return data_ != nullptr ? data_ : inline_words_.data();
    }

    void release_storage() noexcept
    {
        if (data_ != nullptr)
        {
            bitmap_detail::free_words(data_);
            data_ = nullptr;
        }
        capacity_words_ = inline_capacity;
    }

    void copy_from(const basic_bitmap& other) noexcept
    {
        bit_count_ = other.bit_count_;
        if (other.data_ != nullptr)
        {
            word_type* fresh = bitmap_detail::allocate_words<word_type>(other.capacity_words_);
            if (fresh == nullptr)
            {
                data_ = nullptr;
                capacity_words_ = inline_capacity;
                bit_count_ = 0;
                inline_words_.fill(0);
                return;
            }
            data_ = fresh;
            capacity_words_ = other.capacity_words_;
            bitmap_detail::copy_words(data_, other.data_, other.word_count());
        }
        else
        {
            data_ = nullptr;
            capacity_words_ = inline_capacity;
            inline_words_ = other.inline_words_;
        }
    }

    void grow_to(std::size_t new_capacity_words) noexcept
    {
        if (new_capacity_words <= capacity_words_)
        {
            return;
        }
        const std::size_t old_words = word_count();
        word_type* fresh = bitmap_detail::allocate_words<word_type>(new_capacity_words);
        if (fresh == nullptr)
        {
            return;
        }
        bitmap_detail::copy_words(fresh, data_ptr(), old_words);
        if (data_ != nullptr)
        {
            bitmap_detail::free_words(data_);
        }
        data_ = fresh;
        capacity_words_ = new_capacity_words;
    }

public:
    basic_bitmap() noexcept = default;

    explicit basic_bitmap(std::size_t bit_count) noexcept
    {
        resize(bit_count);
    }

    ~basic_bitmap() noexcept
    {
        release_storage();
    }

    basic_bitmap(const basic_bitmap& other) noexcept
    {
        copy_from(other);
    }

    basic_bitmap& operator=(const basic_bitmap& other) noexcept
    {
        if (this != &other)
        {
            release_storage();
            copy_from(other);
        }
        return *this;
    }

    basic_bitmap(basic_bitmap&& other) noexcept
    {
        swap(other);
    }

    basic_bitmap& operator=(basic_bitmap&& other) noexcept
    {
        if (this != &other)
        {
            release_storage();
            swap(other);
        }
        return *this;
    }

    void swap(basic_bitmap& other) noexcept
    {
        std::swap(data_, other.data_);
        std::swap(bit_count_, other.bit_count_);
        std::swap(capacity_words_, other.capacity_words_);
        inline_words_.swap(other.inline_words_);
    }

    [[nodiscard]] std::size_t bit_count() const noexcept { return bit_count_; }
    [[nodiscard]] std::size_t word_count() const noexcept { return words_for_bits(bit_count_); }
    [[nodiscard]] std::size_t capacity_words() const noexcept { return capacity_words_; }
    [[nodiscard]] bool empty() const noexcept { return bit_count_ == 0; }
    [[nodiscard]] word_type* data() noexcept { return data_ptr(); }
    [[nodiscard]] const word_type* data() const noexcept { return data_ptr(); }
    [[nodiscard]] word_type word(std::size_t i) const noexcept { return data_ptr()[i]; }

    void clear() noexcept
    {
        if (word_count() != 0)
        {
            std::memset(data_ptr(), 0, word_count() * sizeof(word_type));
        }
        bit_count_ = 0;
    }

    void resize(std::size_t new_bit_count) noexcept
    {
        const std::size_t old_words = word_count();
        std::size_t new_words = words_for_bits(new_bit_count);
        if (new_words > capacity_words_)
        {
            grow_to(new_words);
            if (new_words > capacity_words_)
            {
                const std::size_t max_bits = capacity_words_ * bits_per_word;
                if (new_bit_count > max_bits)
                {
                    new_bit_count = max_bits;
                }
                new_words = words_for_bits(new_bit_count);
            }
        }
        if (new_words > old_words)
        {
            std::memset(data_ptr() + old_words, 0, (new_words - old_words) * sizeof(word_type));
        }
        bit_count_ = new_bit_count;
        if (new_bit_count != 0 && new_bit_count % bits_per_word != 0)
        {
            data_ptr()[new_words - 1] &= bitmap_detail::low_mask<word_type>(new_bit_count % bits_per_word);
        }
    }

    void reserve(std::size_t bit_capacity) noexcept
    {
        grow_to(words_for_bits(bit_capacity));
    }

    void shrink_to_fit() noexcept
    {
        const std::size_t need = word_count();
        if (data_ == nullptr)
        {
            return;
        }
        if (need <= inline_capacity)
        {
            bitmap_detail::copy_words(inline_words_.data(), data_, need);
            std::memset(inline_words_.data() + need, 0,
                        (inline_storage_words - need) * sizeof(word_type));
            bitmap_detail::free_words(data_);
            data_ = nullptr;
            capacity_words_ = inline_capacity;
            return;
        }
        if (need < capacity_words_)
        {
            word_type* fresh = bitmap_detail::allocate_words<word_type>(need);
            if (fresh == nullptr)
            {
                return;
            }
            bitmap_detail::copy_words(fresh, data_, need);
            bitmap_detail::free_words(data_);
            data_ = fresh;
            capacity_words_ = need;
        }
    }

    [[nodiscard]] bool test(std::size_t i) const noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= bit_count_)
            {
                return false;
            }
        }
        return (data_ptr()[i / bits_per_word] & (word_type(1) << (i % bits_per_word))) != 0;
    }

    void set(std::size_t i) noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= bit_count_)
            {
                return;
            }
        }
        data_ptr()[i / bits_per_word] |= word_type(1) << (i % bits_per_word);
    }

    void set(std::size_t i, bool value) noexcept
    {
        if (value)
        {
            set(i);
        }
        else
        {
            reset(i);
        }
    }

    void reset(std::size_t i) noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= bit_count_)
            {
                return;
            }
        }
        data_ptr()[i / bits_per_word] &= ~(word_type(1) << (i % bits_per_word));
    }

    void flip(std::size_t i) noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= bit_count_)
            {
                return;
            }
        }
        data_ptr()[i / bits_per_word] ^= word_type(1) << (i % bits_per_word);
    }

private:
    void clamp_range(std::size_t& begin, std::size_t& end) const noexcept
    {
        if (begin > bit_count_)
        {
            begin = bit_count_;
        }
        if (end > bit_count_)
        {
            end = bit_count_;
        }
        if (begin > end)
        {
            begin = end;
        }
    }

public:
    void set_range(std::size_t begin, std::size_t end) noexcept
    {
        clamp_range(begin, end);
        bitmap_detail::set_range_words(data_ptr(), begin, end);
    }

    void reset_range(std::size_t begin, std::size_t end) noexcept
    {
        clamp_range(begin, end);
        bitmap_detail::reset_range_words(data_ptr(), begin, end);
    }

    void flip_range(std::size_t begin, std::size_t end) noexcept
    {
        clamp_range(begin, end);
        bitmap_detail::flip_range_words(data_ptr(), begin, end);
    }

    [[nodiscard]] std::size_t count_range(std::size_t begin, std::size_t end) const noexcept
    {
        clamp_range(begin, end);
        return bitmap_detail::count_range_words(data_ptr(), begin, end);
    }

    [[nodiscard]] bool any_range(std::size_t begin, std::size_t end) const noexcept
    {
        return count_range(begin, end) != 0;
    }

    [[nodiscard]] bool all_range(std::size_t begin, std::size_t end) const noexcept
    {
        clamp_range(begin, end);
        return count_range(begin, end) == end - begin;
    }

    [[nodiscard]] bool none_range(std::size_t begin, std::size_t end) const noexcept
    {
        return count_range(begin, end) == 0;
    }

    [[nodiscard]] std::size_t count() const noexcept
    {
        std::size_t total = 0;
        const std::size_t wc = word_count();
        for (std::size_t i = 0; i < wc; ++i)
        {
            total += static_cast<std::size_t>(std::popcount(data_ptr()[i]));
        }
        return total;
    }

    [[nodiscard]] bool any() const noexcept
    {
        const std::size_t wc = word_count();
        for (std::size_t i = 0; i < wc; ++i)
        {
            if (data_ptr()[i] != 0)
            {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool none() const noexcept { return !any(); }

    [[nodiscard]] bool all() const noexcept { return bit_count_ == 0 || count() == bit_count_; }

    [[nodiscard]] std::size_t find_first() const noexcept
    {
        const std::size_t wc = word_count();
        for (std::size_t i = 0; i < wc; ++i)
        {
            const word_type w = data_ptr()[i];
            if (w != 0)
            {
                return i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
            }
        }
        return bitmap_npos;
    }

    [[nodiscard]] std::size_t find_next(std::size_t from) const noexcept
    {
        if (from >= bit_count_)
        {
            return bitmap_npos;
        }
        std::size_t i = from / bits_per_word;
        word_type w = data_ptr()[i] & ~bitmap_detail::low_mask<word_type>(from % bits_per_word);
        while (true)
        {
            if (w != 0)
            {
                const std::size_t bit = i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
                return bit < bit_count_ ? bit : bitmap_npos;
            }
            ++i;
            if (i >= word_count())
            {
                return bitmap_npos;
            }
            w = data_ptr()[i];
        }
    }

    [[nodiscard]] std::size_t find_first_zero() const noexcept
    {
        const std::size_t wc = word_count();
        for (std::size_t i = 0; i < wc; ++i)
        {
            word_type w = ~data_ptr()[i];
            if (i + 1 == wc && bit_count_ % bits_per_word != 0)
            {
                w &= bitmap_detail::low_mask<word_type>(bit_count_ % bits_per_word);
            }
            if (w != 0)
            {
                const std::size_t bit = i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
                return bit < bit_count_ ? bit : bitmap_npos;
            }
        }
        return bitmap_npos;
    }

    [[nodiscard]] std::size_t find_next_zero(std::size_t from) const noexcept
    {
        if (from >= bit_count_)
        {
            return bitmap_npos;
        }
        if (from == 0)
        {
            return find_first_zero();
        }
        const std::size_t i = from / bits_per_word;
        if (i >= word_count())
        {
            return bitmap_npos;
        }
        word_type w = ~data_ptr()[i] & ~bitmap_detail::low_mask<word_type>(from % bits_per_word);
        if (i + 1 == word_count() && bit_count_ % bits_per_word != 0)
        {
            w &= bitmap_detail::low_mask<word_type>(bit_count_ % bits_per_word);
        }
        if (w != 0)
        {
            const std::size_t bit = i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
            return bit < bit_count_ ? bit : bitmap_npos;
        }
        for (std::size_t j = i + 1; j < word_count(); ++j)
        {
            w = ~data_ptr()[j];
            if (j + 1 == word_count() && bit_count_ % bits_per_word != 0)
            {
                w &= bitmap_detail::low_mask<word_type>(bit_count_ % bits_per_word);
            }
            if (w != 0)
            {
                return j * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
            }
        }
        return bitmap_npos;
    }

    template <typename Fn>
    void for_each_set_bit(Fn&& fn) const noexcept
    {
        const std::size_t wc = word_count();
        for (std::size_t i = 0; i < wc; ++i)
        {
            word_type w = data_ptr()[i];
            while (w != 0)
            {
                const std::size_t bit = i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
                fn(bit);
                w &= static_cast<word_type>(w - 1);
            }
        }
    }

    template <typename Other>
    basic_bitmap& and_with(const Other& other) noexcept
    {
        const std::size_t wc = word_count();
        const std::size_t ow = other.word_count();
        for (std::size_t i = 0; i < wc; ++i)
        {
            data_ptr()[i] = i < ow ? static_cast<word_type>(data_ptr()[i] & other.word(i)) : word_type(0);
        }
        return *this;
    }

    template <typename Other>
    basic_bitmap& or_with(const Other& other) noexcept
    {
        const std::size_t wc = word_count();
        const std::size_t ow = other.word_count();
        for (std::size_t i = 0; i < wc && i < ow; ++i)
        {
            data_ptr()[i] = static_cast<word_type>(data_ptr()[i] | other.word(i));
        }
        return *this;
    }

    template <typename Other>
    basic_bitmap& xor_with(const Other& other) noexcept
    {
        const std::size_t wc = word_count();
        const std::size_t ow = other.word_count();
        for (std::size_t i = 0; i < wc && i < ow; ++i)
        {
            data_ptr()[i] = static_cast<word_type>(data_ptr()[i] ^ other.word(i));
        }
        return *this;
    }

    template <typename Other>
    basic_bitmap& and_not_with(const Other& other) noexcept
    {
        const std::size_t wc = word_count();
        const std::size_t ow = other.word_count();
        for (std::size_t i = 0; i < wc && i < ow; ++i)
        {
            data_ptr()[i] = static_cast<word_type>(data_ptr()[i] & ~other.word(i));
        }
        return *this;
    }

    template <typename Other>
    [[nodiscard]] bool equals(const Other& other) const noexcept
    {
        if (bit_count_ != other.bit_count())
        {
            return false;
        }
        const std::size_t wc = word_count();
        for (std::size_t i = 0; i < wc; ++i)
        {
            if (data_ptr()[i] != other.word(i))
            {
                return false;
            }
        }
        return true;
    }

    template <typename Other>
    [[nodiscard]] bool intersects(const Other& other) const noexcept
    {
        const std::size_t n = word_count() < other.word_count() ? word_count() : other.word_count();
        for (std::size_t i = 0; i < n; ++i)
        {
            if ((data_ptr()[i] & other.word(i)) != 0)
            {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bitmap_view<Config> view() noexcept;
    [[nodiscard]] const_bitmap_view<Config> view() const noexcept;
    [[nodiscard]] const_bitmap_view<Config> const_view() const noexcept;

    [[nodiscard]] basic_bitmap subview(std::size_t begin, std::size_t end) const noexcept
    {
        clamp_range(begin, end);
        basic_bitmap out(end - begin);
        for (std::size_t i = begin; i < end; ++i)
        {
            if (test(i))
            {
                out.set(i - begin);
            }
        }
        return out;
    }
};

using bitmap = basic_bitmap<bitmap_default_config>;

template <std::size_t BitCount, typename Config = bitmap_default_config>
class fixed_bitmap
{
public:
    using config_type = Config;
    using word_type = typename Config::word_type;
    static constexpr std::size_t bits_per_word = sizeof(word_type) * 8;
    static constexpr std::size_t static_word_count = (BitCount == 0 ? 0 : (BitCount - 1) / bits_per_word + 1);

private:
    std::array<word_type, static_word_count == 0 ? 1 : static_word_count> words_{};

    word_type* data_ptr() noexcept { return words_.data(); }
    const word_type* data_ptr() const noexcept { return words_.data(); }

public:
    constexpr fixed_bitmap() noexcept = default;

    [[nodiscard]] static constexpr std::size_t bit_count() noexcept { return BitCount; }
    [[nodiscard]] static constexpr std::size_t word_count() noexcept { return static_word_count; }
    [[nodiscard]] constexpr std::size_t capacity_words() const noexcept { return static_word_count; }
    [[nodiscard]] constexpr bool empty() const noexcept { return BitCount == 0; }
    [[nodiscard]] constexpr word_type* data() noexcept { return data_ptr(); }
    [[nodiscard]] constexpr const word_type* data() const noexcept { return data_ptr(); }
    [[nodiscard]] constexpr word_type word(std::size_t i) const noexcept { return data_ptr()[i]; }

    constexpr void clear() noexcept { words_.fill(0); }

    [[nodiscard]] constexpr bool test(std::size_t i) const noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= BitCount)
            {
                return false;
            }
        }
        return (data_ptr()[i / bits_per_word] & (word_type(1) << (i % bits_per_word))) != 0;
    }

    constexpr void set(std::size_t i) noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= BitCount)
            {
                return;
            }
        }
        data_ptr()[i / bits_per_word] |= word_type(1) << (i % bits_per_word);
    }

    constexpr void set(std::size_t i, bool value) noexcept
    {
        if (value)
        {
            set(i);
        }
        else
        {
            reset(i);
        }
    }

    constexpr void reset(std::size_t i) noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= BitCount)
            {
                return;
            }
        }
        data_ptr()[i / bits_per_word] &= ~(word_type(1) << (i % bits_per_word));
    }

    constexpr void flip(std::size_t i) noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= BitCount)
            {
                return;
            }
        }
        data_ptr()[i / bits_per_word] ^= word_type(1) << (i % bits_per_word);
    }

    constexpr void set_range(std::size_t begin, std::size_t end) noexcept
    {
        if (end > BitCount) end = BitCount;
        if (begin > end) begin = end;
        bitmap_detail::set_range_words(data_ptr(), begin, end);
    }

    constexpr void reset_range(std::size_t begin, std::size_t end) noexcept
    {
        if (end > BitCount) end = BitCount;
        if (begin > end) begin = end;
        bitmap_detail::reset_range_words(data_ptr(), begin, end);
    }

    constexpr void flip_range(std::size_t begin, std::size_t end) noexcept
    {
        if (end > BitCount) end = BitCount;
        if (begin > end) begin = end;
        bitmap_detail::flip_range_words(data_ptr(), begin, end);
    }

    [[nodiscard]] constexpr std::size_t count_range(std::size_t begin, std::size_t end) const noexcept
    {
        if (end > BitCount) end = BitCount;
        if (begin > end) begin = end;
        return bitmap_detail::count_range_words(data_ptr(), begin, end);
    }

    [[nodiscard]] constexpr bool any_range(std::size_t begin, std::size_t end) const noexcept
    {
        return count_range(begin, end) != 0;
    }

    [[nodiscard]] constexpr bool all_range(std::size_t begin, std::size_t end) const noexcept
    {
        if (end > BitCount) end = BitCount;
        if (begin > end) begin = end;
        return count_range(begin, end) == end - begin;
    }

    [[nodiscard]] constexpr bool none_range(std::size_t begin, std::size_t end) const noexcept
    {
        return count_range(begin, end) == 0;
    }

    [[nodiscard]] constexpr std::size_t count() const noexcept
    {
        std::size_t total = 0;
        for (std::size_t i = 0; i < static_word_count; ++i)
        {
            total += static_cast<std::size_t>(std::popcount(data_ptr()[i]));
        }
        return total;
    }

    [[nodiscard]] constexpr bool any() const noexcept { return count() != 0; }
    [[nodiscard]] constexpr bool none() const noexcept { return count() == 0; }
    [[nodiscard]] constexpr bool all() const noexcept { return BitCount == 0 || count() == BitCount; }

    [[nodiscard]] constexpr std::size_t find_first() const noexcept
    {
        for (std::size_t i = 0; i < static_word_count; ++i)
        {
            if (data_ptr()[i] != 0)
            {
                return i * bits_per_word + static_cast<std::size_t>(std::countr_zero(data_ptr()[i]));
            }
        }
        return bitmap_npos;
    }

    [[nodiscard]] constexpr std::size_t find_next(std::size_t from) const noexcept
    {
        if (from >= BitCount)
        {
            return bitmap_npos;
        }
        std::size_t i = from / bits_per_word;
        word_type w = data_ptr()[i] & ~bitmap_detail::low_mask<word_type>(from % bits_per_word);
        while (true)
        {
            if (w != 0)
            {
                const std::size_t bit = i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
                return bit < BitCount ? bit : bitmap_npos;
            }
            ++i;
            if (i >= static_word_count)
            {
                return bitmap_npos;
            }
            w = data_ptr()[i];
        }
    }

    [[nodiscard]] constexpr std::size_t find_first_zero() const noexcept
    {
        for (std::size_t i = 0; i < static_word_count; ++i)
        {
            word_type w = ~data_ptr()[i];
            if (i + 1 == static_word_count && BitCount % bits_per_word != 0)
            {
                w &= bitmap_detail::low_mask<word_type>(BitCount % bits_per_word);
            }
            if (w != 0)
            {
                const std::size_t bit = i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
                return bit < BitCount ? bit : bitmap_npos;
            }
        }
        return bitmap_npos;
    }

    [[nodiscard]] constexpr std::size_t find_next_zero(std::size_t from) const noexcept
    {
        if (from >= BitCount)
        {
            return bitmap_npos;
        }
        if (from == 0)
        {
            return find_first_zero();
        }
        std::size_t i = from / bits_per_word;
        word_type w = ~data_ptr()[i] & ~bitmap_detail::low_mask<word_type>(from % bits_per_word);
        if (i + 1 == static_word_count && BitCount % bits_per_word != 0)
        {
            w &= bitmap_detail::low_mask<word_type>(BitCount % bits_per_word);
        }
        if (w != 0)
        {
            const std::size_t bit = i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
            return bit < BitCount ? bit : bitmap_npos;
        }
        for (std::size_t j = i + 1; j < static_word_count; ++j)
        {
            w = ~data_ptr()[j];
            if (j + 1 == static_word_count && BitCount % bits_per_word != 0)
            {
                w &= bitmap_detail::low_mask<word_type>(BitCount % bits_per_word);
            }
            if (w != 0)
            {
                return j * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
            }
        }
        return bitmap_npos;
    }

    template <typename Fn>
    constexpr void for_each_set_bit(Fn&& fn) const noexcept
    {
        for (std::size_t i = 0; i < static_word_count; ++i)
        {
            word_type w = data_ptr()[i];
            while (w != 0)
            {
                fn(i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w)));
                w &= static_cast<word_type>(w - 1);
            }
        }
    }

    [[nodiscard]] constexpr bool equals(const fixed_bitmap& other) const noexcept
    {
        for (std::size_t i = 0; i < static_word_count; ++i)
        {
            if (data_ptr()[i] != other.word(i))
            {
                return false;
            }
        }
        return true;
    }
};

template <typename Config>
class bitmap_view
{
public:
    using config_type = Config;
    using word_type = typename Config::word_type;
    static constexpr std::size_t bits_per_word = sizeof(word_type) * 8;

private:
    word_type* data_{nullptr};
    std::size_t bit_count_{0};

public:
    bitmap_view() noexcept = default;
    bitmap_view(word_type* data, std::size_t bit_count) noexcept : data_(data), bit_count_(bit_count) {}
    explicit bitmap_view(std::span<word_type> words) noexcept
        : data_(words.data()), bit_count_(words.size() * bits_per_word)
    {
    }

    [[nodiscard]] std::size_t bit_count() const noexcept { return bit_count_; }
    [[nodiscard]] std::size_t word_count() const noexcept
    {
        return bit_count_ == 0 ? 0 : (bit_count_ - 1) / bits_per_word + 1;
    }
    [[nodiscard]] word_type* data() noexcept { return data_; }
    [[nodiscard]] const word_type* data() const noexcept { return data_; }
    [[nodiscard]] word_type word(std::size_t i) const noexcept { return data_[i]; }

    [[nodiscard]] bool test(std::size_t i) const noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= bit_count_) return false;
        }
        return (data_[i / bits_per_word] & (word_type(1) << (i % bits_per_word))) != 0;
    }

    void set(std::size_t i) noexcept { data_[i / bits_per_word] |= word_type(1) << (i % bits_per_word); }
    void set(std::size_t i, bool value) noexcept { if (value) set(i); else reset(i); }
    void reset(std::size_t i) noexcept { data_[i / bits_per_word] &= ~(word_type(1) << (i % bits_per_word)); }
    void flip(std::size_t i) noexcept { data_[i / bits_per_word] ^= word_type(1) << (i % bits_per_word); }

    void set_range(std::size_t begin, std::size_t end) noexcept
    {
        if (end > bit_count_) end = bit_count_;
        if (begin > end) begin = end;
        bitmap_detail::set_range_words(data_, begin, end);
    }

    void reset_range(std::size_t begin, std::size_t end) noexcept
    {
        if (end > bit_count_) end = bit_count_;
        if (begin > end) begin = end;
        bitmap_detail::reset_range_words(data_, begin, end);
    }

    void flip_range(std::size_t begin, std::size_t end) noexcept
    {
        if (end > bit_count_) end = bit_count_;
        if (begin > end) begin = end;
        bitmap_detail::flip_range_words(data_, begin, end);
    }

    [[nodiscard]] std::size_t count_range(std::size_t begin, std::size_t end) const noexcept
    {
        if (end > bit_count_) end = bit_count_;
        if (begin > end) begin = end;
        return bitmap_detail::count_range_words(data_, begin, end);
    }

    [[nodiscard]] bool any_range(std::size_t begin, std::size_t end) const noexcept
    {
        return count_range(begin, end) != 0;
    }

    [[nodiscard]] bool all_range(std::size_t begin, std::size_t end) const noexcept
    {
        if (end > bit_count_) end = bit_count_;
        if (begin > end) begin = end;
        return count_range(begin, end) == end - begin;
    }

    [[nodiscard]] bool none_range(std::size_t begin, std::size_t end) const noexcept
    {
        return count_range(begin, end) == 0;
    }

    [[nodiscard]] std::size_t count() const noexcept
    {
        std::size_t total = 0;
        for (std::size_t i = 0; i < word_count(); ++i)
        {
            total += static_cast<std::size_t>(std::popcount(data_[i]));
        }
        return total;
    }

    [[nodiscard]] bool any() const noexcept { return count() != 0; }
    [[nodiscard]] bool none() const noexcept { return count() == 0; }
    [[nodiscard]] bool all() const noexcept { return bit_count_ == 0 || count() == bit_count_; }

    [[nodiscard]] std::size_t find_first() const noexcept
    {
        for (std::size_t i = 0; i < word_count(); ++i)
        {
            if (data_[i] != 0)
            {
                return i * bits_per_word + static_cast<std::size_t>(std::countr_zero(data_[i]));
            }
        }
        return bitmap_npos;
    }

    [[nodiscard]] std::size_t find_next(std::size_t from) const noexcept
    {
        if (from >= bit_count_) return bitmap_npos;
        std::size_t i = from / bits_per_word;
        word_type w = data_[i] & ~bitmap_detail::low_mask<word_type>(from % bits_per_word);
        while (true)
        {
            if (w != 0)
            {
                const std::size_t bit = i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
                return bit < bit_count_ ? bit : bitmap_npos;
            }
            ++i;
            if (i >= word_count()) return bitmap_npos;
            w = data_[i];
        }
    }

    [[nodiscard]] std::size_t find_first_zero() const noexcept
    {
        for (std::size_t i = 0; i < word_count(); ++i)
        {
            word_type w = ~data_[i];
            if (i + 1 == word_count() && bit_count_ % bits_per_word != 0)
            {
                w &= bitmap_detail::low_mask<word_type>(bit_count_ % bits_per_word);
            }
            if (w != 0)
            {
                return i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
            }
        }
        return bitmap_npos;
    }

    template <typename Fn>
    void for_each_set_bit(Fn&& fn) const noexcept
    {
        for (std::size_t i = 0; i < word_count(); ++i)
        {
            word_type w = data_[i];
            while (w != 0)
            {
                fn(i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w)));
                w &= static_cast<word_type>(w - 1);
            }
        }
    }

    [[nodiscard]] bitmap_view subview(std::size_t begin, std::size_t end) const noexcept
    {
        if (end > bit_count_) end = bit_count_;
        if (begin > end) begin = end;
        return bitmap_view(data_ + begin / bits_per_word, end - begin);
    }
};

template <typename Config>
class const_bitmap_view
{
public:
    using config_type = Config;
    using word_type = typename Config::word_type;
    static constexpr std::size_t bits_per_word = sizeof(word_type) * 8;

private:
    const word_type* data_{nullptr};
    std::size_t bit_count_{0};

public:
    const_bitmap_view() noexcept = default;
    const_bitmap_view(const word_type* data, std::size_t bit_count) noexcept
        : data_(data), bit_count_(bit_count)
    {
    }
    explicit const_bitmap_view(std::span<const word_type> words) noexcept
        : data_(words.data()), bit_count_(words.size() * bits_per_word)
    {
    }

    [[nodiscard]] std::size_t bit_count() const noexcept { return bit_count_; }
    [[nodiscard]] std::size_t word_count() const noexcept
    {
        return bit_count_ == 0 ? 0 : (bit_count_ - 1) / bits_per_word + 1;
    }
    [[nodiscard]] const word_type* data() const noexcept { return data_; }
    [[nodiscard]] word_type word(std::size_t i) const noexcept { return data_[i]; }

    [[nodiscard]] bool test(std::size_t i) const noexcept
    {
        if constexpr (Config::bounds_check)
        {
            if (i >= bit_count_) return false;
        }
        return (data_[i / bits_per_word] & (word_type(1) << (i % bits_per_word))) != 0;
    }

    [[nodiscard]] std::size_t count_range(std::size_t begin, std::size_t end) const noexcept
    {
        if (end > bit_count_) end = bit_count_;
        if (begin > end) begin = end;
        return bitmap_detail::count_range_words(data_, begin, end);
    }

    [[nodiscard]] bool any_range(std::size_t begin, std::size_t end) const noexcept
    {
        return count_range(begin, end) != 0;
    }

    [[nodiscard]] bool all_range(std::size_t begin, std::size_t end) const noexcept
    {
        if (end > bit_count_) end = bit_count_;
        if (begin > end) begin = end;
        return count_range(begin, end) == end - begin;
    }

    [[nodiscard]] bool none_range(std::size_t begin, std::size_t end) const noexcept
    {
        return count_range(begin, end) == 0;
    }

    [[nodiscard]] std::size_t count() const noexcept
    {
        std::size_t total = 0;
        for (std::size_t i = 0; i < word_count(); ++i)
        {
            total += static_cast<std::size_t>(std::popcount(data_[i]));
        }
        return total;
    }

    [[nodiscard]] bool any() const noexcept { return count() != 0; }
    [[nodiscard]] bool none() const noexcept { return count() == 0; }
    [[nodiscard]] bool all() const noexcept { return bit_count_ == 0 || count() == bit_count_; }

    [[nodiscard]] std::size_t find_first() const noexcept
    {
        for (std::size_t i = 0; i < word_count(); ++i)
        {
            if (data_[i] != 0)
            {
                return i * bits_per_word + static_cast<std::size_t>(std::countr_zero(data_[i]));
            }
        }
        return bitmap_npos;
    }

    [[nodiscard]] std::size_t find_next(std::size_t from) const noexcept
    {
        if (from >= bit_count_) return bitmap_npos;
        std::size_t i = from / bits_per_word;
        word_type w = data_[i] & ~bitmap_detail::low_mask<word_type>(from % bits_per_word);
        while (true)
        {
            if (w != 0)
            {
                const std::size_t bit = i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w));
                return bit < bit_count_ ? bit : bitmap_npos;
            }
            ++i;
            if (i >= word_count()) return bitmap_npos;
            w = data_[i];
        }
    }

    template <typename Fn>
    void for_each_set_bit(Fn&& fn) const noexcept
    {
        for (std::size_t i = 0; i < word_count(); ++i)
        {
            word_type w = data_[i];
            while (w != 0)
            {
                fn(i * bits_per_word + static_cast<std::size_t>(std::countr_zero(w)));
                w &= static_cast<word_type>(w - 1);
            }
        }
    }

    template <typename Other>
    [[nodiscard]] bool equals(const Other& other) const noexcept
    {
        if (bit_count_ != other.bit_count()) return false;
        for (std::size_t i = 0; i < word_count(); ++i)
        {
            if (data_[i] != other.word(i)) return false;
        }
        return true;
    }

    template <typename Other>
    [[nodiscard]] bool intersects(const Other& other) const noexcept
    {
        const std::size_t n = word_count() < other.word_count() ? word_count() : other.word_count();
        for (std::size_t i = 0; i < n; ++i)
        {
            if ((data_[i] & other.word(i)) != 0) return true;
        }
        return false;
    }
};

template <typename Config>
inline bitmap_view<Config> basic_bitmap<Config>::view() noexcept
{
    return bitmap_view<Config>(data_ptr(), bit_count_);
}

template <typename Config>
inline const_bitmap_view<Config> basic_bitmap<Config>::view() const noexcept
{
    return const_bitmap_view<Config>(data_ptr(), bit_count_);
}

template <typename Config>
inline const_bitmap_view<Config> basic_bitmap<Config>::const_view() const noexcept
{
    return const_bitmap_view<Config>(data_ptr(), bit_count_);
}

#include "memory/list_memory_pool.hpp"

namespace bitmap_detail
{
inline memory::list_memory_pool& bitmap_allocator() noexcept
{
    static memory::list_memory_pool allocator;
    return allocator;
}

template <typename Word>
inline Word* allocate_words(std::size_t count) noexcept
{
    if (count == 0)
    {
        return nullptr;
    }
        const std::size_t bytes = count * sizeof(Word);
        void* raw = bitmap_allocator().acquire(bytes);
        if (raw == nullptr)
        {
            memory::handle_oom(bytes, "bitmap::allocate");
            return nullptr;
        }
    std::memset(raw, 0, bytes);
    return static_cast<Word*>(raw);
}

template <typename Word>
inline void free_words(Word* data) noexcept
{
    if (data != nullptr)
    {
        bitmap_allocator().hard_delete(data);
    }
}
} // namespace bitmap_detail
