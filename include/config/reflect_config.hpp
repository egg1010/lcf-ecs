#pragma once

// 聚合自动展开默认探测字段数 (可用 -DREFLECT_MAX_FIELDS=N 或在此覆盖, 允许 1..1024 任意整数)
#ifndef REFLECT_MAX_FIELDS
#define REFLECT_MAX_FIELDS 256
#endif

// 聚合结构化绑定阶梯展开的硬上限 (与 REFLECT_MAX_FIELDS 解耦, 不得超过生成宏阶梯容量)
#ifndef LCF_REFLECT_AGGREGATE_HARD_MAX
#define LCF_REFLECT_AGGREGATE_HARD_MAX 1024
#endif

// 继承链递归查找字段/方法的最大深度保护
#ifndef LCF_REFLECT_MAX_INHERITANCE_DEPTH
#define LCF_REFLECT_MAX_INHERITANCE_DEPTH 128
#endif
