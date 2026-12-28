#pragma once

// 跨 TU type_id 原子槽测试共享类型
namespace tid_slot_test_types
{
struct alpha_type { int a; };
struct beta_type { double b; };
struct gamma_type { long long c; };
template<int N> struct batch_type { int value; };
} // namespace tid_slot_test_types
