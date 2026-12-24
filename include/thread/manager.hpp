#pragma once
// thread 模块接口与实现。

#include "detail/manager_core.hpp"
#include "strategy.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <new>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include "detail/manager_state.hpp"
#include "detail/manager_claim.hpp"
#include "detail/manager_loop.hpp"
#include "detail/manager_lifecycle.hpp"
#include "detail/manager_tasks.hpp"
#include "detail/manager_run.hpp"
#include "detail/manager_engine.hpp"
#include "detail/manager_async.hpp"
