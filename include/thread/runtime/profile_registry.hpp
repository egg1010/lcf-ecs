#pragma once
// 执行配置档案表：管理可复用的命名 execution_profile，支持软/硬删除。

#include <cstring>

#include "../../part/dense.hpp"
#include "../base/thread_types.hpp"

namespace thread
{
namespace detail
{
struct profile_entry
{
    std::uint32_t generation = 1;
    bool soft_removed = false;
    char name[64]{};
    execution_profile profile{};
};

class profile_registry
{
public:
    std::uint32_t create_profile(std::string_view name, const execution_profile& p, bool& error) noexcept
    {
        error = false;
        if (name.empty())
        {
            error = true;
            return 0;
        }
        for (std::size_t i = 0; i < profiles_.size(); ++i)
        {
            if (!profiles_[i].soft_removed && name_of(profiles_[i]) == name)
            {
                error = true;
                return 0;
            }
        }
        std::uint32_t slot_id = 0;
        for (std::size_t i = 0; i < profiles_.size(); ++i)
        {
            if (profiles_[i].name[0] == '\0' || profiles_[i].soft_removed)
            {
                slot_id = static_cast<std::uint32_t>(i + 1);
                profile_entry saved_gen = profiles_[i];
                profiles_[i].profile = p;
                set_name(profiles_[i], name);
                profiles_[i].soft_removed = false;
                profiles_[i].generation = saved_gen.soft_removed ? (saved_gen.generation + 1) : saved_gen.generation;
                if (profiles_[i].generation == 0)
                {
                    profiles_[i].generation = 1;
                }
                return slot_id;
            }
        }
        profile_entry pe{};
        set_name(pe, name);
        pe.profile = p;
        profiles_.emplace_back(pe);
        return static_cast<std::uint32_t>(profiles_.size());
    }

    const execution_profile* find_profile(std::uint32_t profile_id) const noexcept
    {
        if (profile_id == 0 || profile_id > profiles_.size())
        {
            return nullptr;
        }
        const profile_entry& e = profiles_[profile_id - 1];
        return e.soft_removed ? nullptr : &e.profile;
    }

    std::uint32_t find_profile_id(std::string_view name) const noexcept
    {
        if (name.empty())
        {
            return 0;
        }
        for (std::size_t i = 0; i < profiles_.size(); ++i)
        {
            if (!profiles_[i].soft_removed && name_of(profiles_[i]) == name)
            {
                return static_cast<std::uint32_t>(i + 1);
            }
        }
        return 0;
    }

    bool soft_remove_profile(std::uint32_t profile_id) noexcept
    {
        if (profile_id == 0 || profile_id > profiles_.size())
        {
            return false;
        }
        profile_entry& e = profiles_[profile_id - 1];
        e.soft_removed = true;
        e.name[0] = '\0';
        return true;
    }

    bool hard_remove_profile(std::uint32_t profile_id) noexcept
    {
        if (profile_id == 0 || profile_id > profiles_.size())
        {
            return false;
        }
        profile_entry& e = profiles_[profile_id - 1];
        e.soft_removed = true;
        e.name[0] = '\0';
        ++e.generation;
        e.profile = execution_profile{};
        return true;
    }

private:
    static std::string_view name_of(const profile_entry& e) noexcept { return std::string_view(e.name); }

    static void set_name(profile_entry& e, std::string_view n) noexcept
    {
        const std::size_t len = n.size() < 63 ? n.size() : 63;
        if (len != 0)
        {
            std::memcpy(e.name, n.data(), len);
        }
        e.name[len] = '\0';
    }

private:
    dense<profile_entry> profiles_;
};
} // namespace detail
} // namespace thread
