(function () {
  "use strict";

  const T = {
    zh: {
      docTitle: "LCF-ECS 开发文档",
      brandSub: "开发文档",
      searchPlaceholder: "搜索接口、函数…",
      searchInputPlaceholder: "搜索接口、类型、宏或说明…",
      bands: { api: "库接口", config: "宏配置", modules: "模块接口" },
      bandKicker: { api: "上部 · Library API", config: "中部 · Configuration", modules: "下部 · Module Interfaces" },
      sidebarBands: { api: "上部 · 库接口", config: "中部 · 宏配置", modules: "下部 · 模块接口" },
      sidebarFoot: "篇接口文档 · 与公开接口同步",
      heroBadge: "Header-only · C++20 · 跨平台",
      heroTitle1: "数据驱动的 ",
      heroTitleGrad: "C++20 引擎库",
      heroLead: "LCF-ECS 提供实体组件系统（ECS）、运行时反射、对象与世界序列化、标签化多线程调度，以及可独立使用的容器、内存分配器与通用模块接口。",
      ctaStart: "快速上手",
      ctaConfig: "查看宏配置",
      statModules: "核心库",
      statApis: "模块接口文档",
      statPages: "接口文档总数",
      statLang: "语言标准",
      showcaseCaption: "完整可编译示例，已通过 clang++ 与 g++ 本机运行验证",
      qsTitle: "5 分钟快速上手",
      qsDesc: "从创建 ECS 管理器、查询组件到反射、序列化与多线程任务调度的完整可运行示例。",
      qsGo: "开始阅读",
      coreTitle: "四大核心库",
      coreSub: "覆盖实体组件管理、运行时类型反射、序列化存档与多线程任务调度",
      cfgTitle: "编译期宏配置",
      cfgSub: "include/config/ 下公开的配置开关，控制栈缓冲、字段容量与分配器行为",
      cfgMore: "查看完整配置说明",
      cfgSideTitle: "按需开关，头文件级生效",
      cfgSideText: "所有配置宏位于 include/config/ 目录下，只需在包含对应头文件前定义（或直接编辑配置文件注释开关），即可调整库行为。",
      modTitle: "模块接口",
      modSub: "part/ 下的独立基础模块，可按需单独包含使用",
      modMore: "浏览模块接口分区",
      filterAll: "全部",
      pagesUnit: "页",
      tocTitle: "本页目录",
      backTop: "回到顶部",
      prev: "上一篇",
      next: "下一篇",
      copy: "复制",
      copied: "已复制",
      inBand: "本分区",
      allCore: "全部核心库",
      loading: "正在加载文档…",
      notFoundTitle: "未找到该页面",
      notFoundDesc: "该地址对应的页面不存在，请从左侧目录或下方入口重新选择。",
      goHome: "返回文档首页",
      searchQuick: "快速入口",
      searchEmpty: "没有找到匹配“",
      searchEmptySuffix: "”的内容，试试类名、函数名或英文关键字。",
      groupTitles: {
        ecs: "ECS 实体组件",
        reflection: "Reflection 反射",
        serialization: "Serialization 序列化",
        thread: "Thread 多线程",
        allocators: "内存分配器",
        containers: "容器",
        algorithms: "算法",
        codec: "编解码",
        log: "日志",
        resource: "资源管理",
        time: "时间与定时器",
        tools: "通用工具",
        type: "类型工具",
        utf8: "UTF-8 文本"
      }
    },
    en: {
      docTitle: "LCF-ECS Developer Docs",
      brandSub: "Developer Docs",
      searchPlaceholder: "Search API, functions…",
      searchInputPlaceholder: "Search types, functions, macros or descriptions…",
      bands: { api: "Library API", config: "Configuration", modules: "Module Interfaces" },
      bandKicker: { api: "Part I · Library API", config: "Part II · Configuration", modules: "Part III · Module Interfaces" },
      sidebarBands: { api: "I · Library API", config: "II · Configuration", modules: "III · Module Interfaces" },
      sidebarFoot: "API documents · synced with public headers",
      heroBadge: "Header-only · C++20 · Cross-platform",
      heroTitle1: "Data-driven ",
      heroTitleGrad: "C++20 Engine Core",
      heroLead: "LCF-ECS brings together an entity-component system (ECS), runtime reflection, object and world serialization, tag-based multi-threaded scheduling, and standalone containers, allocators, and utilities.",
      ctaStart: "Quick Start",
      ctaConfig: "Configuration",
      statModules: "Core Libraries",
      statApis: "Module Docs",
      statPages: "Total Pages",
      statLang: "Standard",
      showcaseCaption: "Complete programs verified by compiling and running with clang++ and g++",
      qsTitle: "5-Minute Quick Start",
      qsDesc: "Runnable examples covering ECS managers, views, reflection, serialization, and thread scheduling.",
      qsGo: "Start Reading",
      coreTitle: "Four Core Libraries",
      coreSub: "Entity-component storage, runtime type metadata, serialization, and task scheduling",
      cfgTitle: "Compile-time Macros",
      cfgSub: "Public configuration switches in include/config/ for stack buffers, field limits, and allocators",
      cfgMore: "Full macro reference",
      cfgSideTitle: "Header-level switches",
      cfgSideText: "All configuration macros live in include/config/. Define them before including the relevant header, or toggle them in the configuration header itself.",
      modTitle: "Module Interfaces",
      modSub: "Standalone building blocks under part/ — include only what you need",
      modMore: "Browse module band",
      filterAll: "All",
      pagesUnit: "pages",
      tocTitle: "On this page",
      backTop: "Back to top",
      prev: "Previous",
      next: "Next",
      copy: "Copy",
      copied: "Copied",
      inBand: "In this band",
      allCore: "All core libraries",
      loading: "Loading document…",
      notFoundTitle: "Page not found",
      notFoundDesc: "The requested page does not exist. Choose a topic from the sidebar below.",
      goHome: "Back to home",
      searchQuick: "Quick links",
      searchEmpty: "No results for “",
      searchEmptySuffix: "”. Try a class, function, or English keyword.",
      groupTitles: {
        ecs: "ECS",
        reflection: "Reflection",
        serialization: "Serialization",
        thread: "Thread",
        allocators: "Memory Allocators",
        containers: "Containers",
        algorithms: "Algorithms",
        codec: "Codecs",
        log: "Logging",
        resource: "Resources",
        time: "Time & Timers",
        tools: "Utilities",
        type: "Type Utilities",
        utf8: "UTF-8 Text"
      }
    }
  };

  const ICONS = {
    chevron: '<svg class="sb-chev" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="9 18 15 12 9 6"/></svg>',
    arrowRight: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><line x1="5" y1="12" x2="19" y2="12"/><polyline points="12 5 19 12 12 19"/></svg>',
    file: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M14 2H6a2 2 0 00-2 2v16a2 2 0 002 2h12a2 2 0 002-2V8z"/><polyline points="14 2 14 8 20 8"/></svg>',
    tag: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M20.59 13.41l-7.17 7.17a2 2 0 01-2.83 0L2 12V2h10l8.59 8.59a2 2 0 010 2.82z"/><line x1="7" y1="7" x2="7.01" y2="7"/></svg>',
    cube: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><path d="M21 16V8a2 2 0 00-1-1.73l-7-4a2 2 0 00-2 0l-7 4A2 2 0 003 8v8a2 2 0 001 1.73l7 4a2 2 0 002 0l7-4A2 2 0 0021 16z"/><polyline points="3.27 6.96 12 12.01 20.73 6.96"/><line x1="12" y1="22.08" x2="12" y2="12"/></svg>',
    branch: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><circle cx="6" cy="5" r="2.5"/><circle cx="6" cy="19" r="2.5"/><circle cx="18" cy="12" r="2.5"/><path d="M6 7.5v9M8.5 5H13a4 4 0 014 4v1M8.5 19H13a4 4 0 004-4v-1"/></svg>',
    prism: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><path d="M12 3l9 17H3L12 3z"/><line x1="12" y1="8" x2="12" y2="15"/><line x1="9.5" y1="12" x2="14.5" y2="12"/></svg>',
    archive: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="3" width="18" height="5" rx="1.5"/><path d="M5 8v11a2 2 0 002 2h10a2 2 0 002-2V8"/><line x1="10" y1="12" x2="14" y2="12"/></svg>',
    sliders: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round"><line x1="4" y1="6" x2="20" y2="6"/><circle cx="9" cy="6" r="2" fill="currentColor"/><line x1="4" y1="12" x2="20" y2="12"/><circle cx="15" cy="12" r="2" fill="currentColor"/><line x1="4" y1="18" x2="20" y2="18"/><circle cx="8" cy="18" r="2" fill="currentColor"/></svg>',
    cpu: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round"><rect x="6" y="6" width="12" height="12" rx="2"/><rect x="9.5" y="9.5" width="5" height="5" rx="1"/><path d="M9 2v4M15 2v4M9 18v4M15 18v4M2 9h4M2 15h4M18 9h4M18 15h4"/></svg>',
    box: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="3" width="8" height="8" rx="1.5"/><rect x="13" y="3" width="8" height="8" rx="1.5"/><rect x="3" y="13" width="8" height="8" rx="1.5"/><rect x="13" y="13" width="8" height="8" rx="1.5"/></svg>',
    sort: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><path d="M4 6h16M4 12h11M4 18h6"/><path d="M18 15l3 3-3 3" opacity=".7"/></svg>',
    code: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><polyline points="16 18 22 12 16 6"/><polyline points="8 6 2 12 8 18"/></svg>',
    terminal: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><polyline points="4 17 10 11 4 5"/><line x1="12" y1="19" x2="20" y2="19"/></svg>',
    layers: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><polygon points="12 2 2 7 12 12 22 7 12 2"/><polyline points="2 17 12 22 22 17"/><polyline points="2 12 12 17 22 12"/></svg>',
    clock: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><polyline points="12 7 12 12 15 14"/></svg>',
    wrench: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><path d="M14.7 6.3a4.5 4.5 0 00-6 5.6L3 17.6 6.4 21l5.7-5.7a4.5 4.5 0 005.6-6l-3 3-2.5-.5-.5-2.5 3-3z"/></svg>',
    type: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><polyline points="4 7 4 4 20 4 20 7"/><line x1="12" y1="4" x2="12" y2="20"/><line x1="8" y1="20" x2="16" y2="20"/></svg>',
    globe: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><line x1="3" y1="12" x2="21" y2="12"/><path d="M12 3a14 14 0 010 18 14 14 0 010-18z"/></svg>',
    rocket: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M5 15c-1.5 1.5-2 5-2 5s3.5-.5 5-2M15 9a2 2 0 100-4 2 2 0 000 4z"/><path d="M9 15l-3-3 4-6c3-3 8-3 11-2 1 3 1 8-2 11l-6 4-3-3"/></svg>',
    book: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><path d="M4 19.5A2.5 2.5 0 016.5 17H20V3H6.5A2.5 2.5 0 004 5.5v14z"/><path d="M4 19.5A2.5 2.5 0 006.5 22H20v-5"/></svg>'
  };

  const GROUP_ICON = {
    start: "rocket", ecs: "cube", reflection: "prism", serialization: "archive", thread: "branch",
    config: "sliders", allocators: "cpu", containers: "box", algorithms: "sort", codec: "code",
    log: "terminal", resource: "layers", time: "clock", tools: "wrench", type: "type", utf8: "globe"
  };

  const MODULE_META = {
    ecs: {
      accent: "linear-gradient(135deg,#4f46e5,#6366f1)", fg: "#4f46e5", bg: "#eef2ff", darkBg: "rgba(99,102,241,.16)",
      icon: "cube", entry: "manager",
      descZh: "轻量实体句柄、密集组件存储与零分支视图/分组查询，配合命令缓冲与延迟信号处理帧级结构变更。",
      descEn: "Lightweight entity handles, dense component storage, zero-branch views and groups, command buffers, and deferred signals.",
      tagsZh: ["实体与组件", "多视图查询", "分组缓存", "命令缓冲"],
      tagsEn: ["Entities", "Views & Groups", "Command Buffer", "Signals"],
      links: ["manager", "views", "groups", "command_buffer"]
    },
    reflection: {
      accent: "linear-gradient(135deg,#7c3aed,#a855f7)", fg: "#7c3aed", bg: "#f5f3ff", darkBg: "rgba(168,85,247,.16)",
      icon: "prism", entry: "reflection_usage",
      descZh: "通过 reflect::manager 注册类型与字段元数据，在运行时完成字段读写、方法调用、枚举互转与属性遍历。",
      descEn: "Register types and field metadata via reflect::manager for runtime field access, method invocation, enums, and attributes.",
      tagsZh: ["字段读写", "方法调用", "枚举反射", "字段属性"],
      tagsEn: ["Fields", "Methods", "Enums", "Attributes"],
      links: ["reflection_usage", "reflection_meta"]
    },
    serialization: {
      accent: "linear-gradient(135deg,#059669,#10b981)", fg: "#059669", bg: "#ecfdf5", darkBg: "rgba(16,185,129,.16)",
      icon: "archive", entry: "serialization",
      descZh: "支持通用对象序列化/反序列化以及完整 ECS 世界存档，提供 JSON、Protobuf、FlatBuffers 等编码后端与安全限制。",
      descEn: "Object serialization and full ECS world archives with JSON, Protobuf, FlatBuffers backends and safety limits.",
      tagsZh: ["对象序列化", "世界存档", "多编码后端", "安全限制"],
      tagsEn: ["Object Archive", "World Save/Load", "Multi-Codec", "Safety Limits"],
      links: ["serialization"]
    },
    thread: {
      accent: "linear-gradient(135deg,#0284c7,#06b6d4)", fg: "#0284c7", bg: "#f0f9ff", darkBg: "rgba(6,182,212,.15)",
      icon: "branch", entry: "thread_manager",
      descZh: "标签驱动的多线程任务调度：编译期与运行时任务管理、并行区间、任务改标签、异步结果槽与协程挂起恢复。",
      descEn: "Tag-driven task scheduling: compile-time and runtime task APIs, parallel ranges, retagging, async slots, and coroutines.",
      tagsZh: ["任务调度", "并行区间", "异步结果槽", "协程原语"],
      tagsEn: ["Tasks & Ranges", "Async Slots", "Coroutines", "Tag Policies"],
      links: ["thread_manager"]
    }
  };

  const SHOWCASE = {
    ecs: {
      labelZh: "ECS", labelEn: "ECS",
      code: `#include "ecs/manager.hpp"
#include <cstdio>

struct Position
{
    float x;
    float y;
};

struct Velocity
{
    float dx;
    float dy;
};

int main()
{
    ecs::manager mgr;
    ecs::entity e = mgr.create_entity();
    (void)mgr.add(e, Position{1.0f, 2.0f});
    (void)mgr.add(e, Velocity{3.0f, 4.0f});

    mgr.view<Position, Velocity>().for_each(
        [](Position& p, const Velocity& v)
        {
            p.x += v.dx;
            p.y += v.dy;
        });

    Position* p = mgr.get_ptr<Position>(e);
    if (p != nullptr)
    {
        std::printf("pos = %.1f\\n", static_cast<double>(p->x));
    }

    return (p != nullptr && p->x == 4.0f) ? 0 : 1;
}`
    },
    thread: {
      labelZh: "多线程", labelEn: "Thread",
      code: `#include "thread/manager.hpp"
#include <atomic>
#include <cstdio>

struct worker_tag
{
    static constexpr thread::execution_mode mode =
        thread::execution_mode::ordered;
};

std::atomic<int> g_count{0};

void work()
{
    g_count.fetch_add(1, std::memory_order_relaxed);
}

int main()
{
    thread::manager m;
    auto w = thread::basic_thread::create<worker_tag>("worker-0");
    (void)m.add_thread<worker_tag>("worker-0", std::move(w));

    (void)m.post<worker_tag>(&work);
    (void)m.post<worker_tag>(&work);
    m.run_until_idle<worker_tag>();

    std::printf("count = %d\\n", g_count.load());
    m.shutdown();
    return (g_count.load() == 2) ? 0 : 1;
}`
    },
    reflection: {
      labelZh: "反射", labelEn: "Reflection",
      code: `#include "reflection/manager.hpp"
#include <cstdio>
#include <tuple>

struct Vec3
{
    float x;
    float y;
    float z;
};

int main()
{
    reflect::manager m;
    (void)m.add_type_as<Vec3>("Vec3");
    (void)m.add_fields<Vec3>(std::tuple{
        std::pair{"x", &Vec3::x},
        std::pair{"y", &Vec3::y},
        std::pair{"z", &Vec3::z}
    });

    Vec3 v{1.0f, 2.0f, 3.0f};
    m.get<Vec3>().get_by_name<float>(&v, "y") = 20.0f;

    std::printf("y = %.1f\\n", static_cast<double>(v.y));
    return (v.y == 20.0f) ? 0 : 1;
}`
    },
    serialization: {
      labelZh: "序列化", labelEn: "Serialization",
      code: `#include "serialization/manager.hpp"
#include <cstdio>
#include <string>

struct item
{
    int id;
    float weight;
};

int main()
{
    reflect::global().register_type_only<item>("item");
    reflect::global().register_member_runtime<item>("item", "id", &item::id);
    reflect::global().register_member_runtime<item>("item", "weight", &item::weight);

    serialize::manager ser;
    ser.set_format(serialize::archive_format::json);

    std::string out;
    (void)ser.save_object(out, item{7, 1.5f});

    item back{};
    (void)ser.load_object(out, back);

    std::printf("id = %d\\n", back.id);
    return (back.id == 7) ? 0 : 1;
}`
    }
  };

  // State
  const state = {
    lang: "zh",
    theme: "light",
    route: { view: "overview", id: "", band: "" },
    expanded: new Set(["start", "ecs"]),
    loadedScripts: new Set(),
    loadingPromises: {},
    filterGroup: "all",
    showcaseTab: "ecs",
    searchIndex: { zh: null, en: null },
    searchResults: [],
    searchSel: 0,
    lastDocId: { zh: "", en: "" },
    tocObserver: null
  };

  try {
    const savedLang = localStorage.getItem("lcf-docs-lang");
    if (savedLang === "en" || savedLang === "zh") state.lang = savedLang;
    const savedTheme = localStorage.getItem("lcf-docs-theme");
    if (savedTheme === "dark" || savedTheme === "light") state.theme = savedTheme;
  } catch (e) {}

  const els = {
    content: document.getElementById("content"),
    sidebar: document.getElementById("sidebar"),
    toc: document.getElementById("toc"),
    shell: document.getElementById("shell"),
    bandSwitch: document.getElementById("band-switch"),
    brandLink: document.getElementById("brand-link"),
    brandSub: document.getElementById("brand-sub"),
    searchOpen: document.getElementById("search-open"),
    searchPlaceholder: document.getElementById("search-placeholder"),
    themeToggle: document.getElementById("theme-toggle"),
    sidebarToggle: document.getElementById("sidebar-toggle"),
    sidebarBackdrop: document.getElementById("sidebar-backdrop"),
    searchOverlay: document.getElementById("search-overlay"),
    searchInput: document.getElementById("search-input"),
    searchResults: document.getElementById("search-results"),
    searchClose: document.getElementById("search-close"),
    backTop: document.getElementById("back-top")
  };

  function t() {
    return T[state.lang];
  }

  function manifest(lang) {
    lang = lang || state.lang;
    return (window.LCF_MANIFEST && window.LCF_MANIFEST[lang]) || { bands: [], groups: [], pages: [] };
  }

  function findPageMeta(id, lang) {
    const m = manifest(lang);
    return m.pages.find(p => p.id === id) || null;
  }

  function validIdSet(lang) {
    const m = manifest(lang);
    const s = new Set();
    m.pages.forEach(p => s.add(p.id));
    return s;
  }

  function esc(s) {
    return window.LCF_MD.escapeHtml(s);
  }

  function applyTheme(theme) {
    state.theme = theme === "dark" ? "dark" : "light";
    document.documentElement.setAttribute("data-theme", state.theme);
    try { localStorage.setItem("lcf-docs-theme", state.theme); } catch (e) {}
  }

  function applyLangChrome() {
    const tr = t();
    document.documentElement.lang = state.lang === "zh" ? "zh-CN" : "en";
    document.title = tr.docTitle;
    els.brandSub.textContent = tr.brandSub;
    els.searchPlaceholder.textContent = tr.searchPlaceholder;
    els.searchInput.placeholder = tr.searchInputPlaceholder;
    els.brandLink.href = "#/" + state.lang;
    document.querySelectorAll(".lang-btn").forEach(btn => {
      btn.classList.toggle("active", btn.getAttribute("data-lang") === state.lang);
    });
    const bandLabels = tr.bands;
    els.bandSwitch.querySelectorAll(".band-pill").forEach(a => {
      const b = a.getAttribute("data-band");
      a.querySelector(".band-pill-text").textContent = bandLabels[b];
      a.href = b === "config" ? "#/" + state.lang + "/config" : "#/" + state.lang + "/band/" + b;
    });
  }

  function loadScriptOnce(src) {
    if (state.loadedScripts.has(src)) return Promise.resolve();
    if (state.loadingPromises[src]) return state.loadingPromises[src];
    state.loadingPromises[src] = new Promise((resolve, reject) => {
      const s = document.createElement("script");
      s.src = src;
      s.async = true;
      s.onload = function () {
        state.loadedScripts.add(src);
        delete state.loadingPromises[src];
        resolve();
      };
      s.onerror = function () {
        delete state.loadingPromises[src];
        reject(new Error("Failed to load " + src));
      };
      document.head.appendChild(s);
    });
    return state.loadingPromises[src];
  }

  function loadPageData(lang, id) {
    const key = lang + "/" + id;
    if (window.LCF_PAGES && window.LCF_PAGES[key]) return Promise.resolve(window.LCF_PAGES[key]);
    const meta = findPageMeta(id, lang);
    if (!meta) return Promise.reject(new Error("Unknown page id: " + id));
    return loadScriptOnce(meta.file).then(() => {
      if (window.LCF_PAGES && window.LCF_PAGES[key]) return window.LCF_PAGES[key];
      throw new Error("Page payload missing for " + key);
    });
  }

  function ensureLangScripts(lang) {
    return Promise.all([loadPageData(lang, "quickstart"), loadPageData(lang, "config")]);
  }

  function navLabel(p, group) {
    let title = p.title;
    if (title.indexOf(" — ") !== -1) {
      title = title.split(" — ")[0].trim();
    }
    if (group !== "start" && group !== "config") {
      title = title.replace(/^ecs::/, "").replace(/^reflect::/, "");
    }
    return title;
  }

  function isProseTitle(title) {
    return title.indexOf(" — ") === -1;
  }

  function groupTitle(g) {
    const tr = t();
    return tr.groupTitles[g.group] || (state.lang === "zh" ? g.title_zh : g.title_en);
  }

  function renderSidebar(activeId) {
    const m = manifest();
    const tr = t();
    const dotClass = { api: "dot-indigo", config: "dot-amber", modules: "dot-cyan" };
    let html = "";

    ["api", "config", "modules"].forEach(band => {
      html += '<div class="sb-band" data-band-section="' + band + '">';
      html += '<div class="sb-band-label"><span class="band-dot ' + dotClass[band] + '"></span>' + esc(tr.sidebarBands[band]) + "</div>";
      const groups = m.groups.filter(g => g.band === band);
      groups.forEach(g => {
        // Single-page groups without dedicated section (start, config) render direct links
        if (g.pages.length === 1 && (g.group === "start" || g.group === "config")) {
          const p = g.pages[0];
          const active = p.id === activeId ? " active" : "";
          const titleLabel = g.group === "config"
            ? (state.lang === "zh" ? "宏配置（编译期开关）" : "Configuration Macros")
            : (state.lang === "zh" ? "快速上手" : "Quick Start");
          html += '<a class="sb-link prose-link' + active + '" href="#/' + state.lang + "/doc/" + p.id + '">' + esc(titleLabel) + "</a>";
          return;
        }
        const expanded = state.expanded.has(g.group) ? " expanded" : "";
        html += '<div class="sb-group' + expanded + '" data-group="' + esc(g.group) + '">';
        html += '<button type="button" class="sb-group-btn" data-toggle-group="' + esc(g.group) + '" aria-expanded="' + (state.expanded.has(g.group) ? "true" : "false") + '">';
        html += '<span class="sb-group-btn-left"><span class="sb-group-icon">' + (ICONS[GROUP_ICON[g.group]] || ICONS.box) + "</span><span>" + esc(groupTitle(g)) + '</span></span>' + ICONS.chevron;
        html += "</button>";
        html += '<div class="sb-group-items">';
        g.pages.forEach(p => {
          const active = p.id === activeId ? " active" : "";
          const metaFull = findPageMeta(p.id) || p;
          const label = navLabel(metaFull, g.group);
          const prose = isProseTitle(metaFull.title) ? " prose-link" : "";
          html += '<a class="sb-link' + prose + active + '" title="' + esc(metaFull.title) + '" href="#/' + state.lang + "/doc/" + p.id + '">' + esc(label) + "</a>";
        });
        html += "</div></div>";
      });
      html += "</div>";
    });

    const docCount = m.pages.length;
    html += '<div class="sb-footer"><span class="sb-backdrop-dot"></span>' + docCount + " " + esc(tr.sidebarFoot) + "</div>";
    els.sidebar.innerHTML = html;

    if (activeId) {
      const activeEl = els.sidebar.querySelector(".sb-link.active");
      if (activeEl) {
        const rect = activeEl.getBoundingClientRect();
        const sbRect = els.sidebar.getBoundingClientRect();
        if (rect.top < sbRect.top + 40 || rect.bottom > sbRect.bottom - 60) {
          activeEl.scrollIntoView({ block: "center" });
        }
      }
    }
  }

  function highlightActiveBandPill(band) {
    els.bandSwitch.querySelectorAll(".band-pill").forEach(a => {
      a.classList.toggle("active", a.getAttribute("data-band") === band);
    });
  }

  function closeMobileSidebar() {
    document.body.classList.remove("sidebar-open");
    els.sidebarBackdrop.hidden = true;
  }

  function parseRoute() {
    let h = location.hash || "";
    if (!h.startsWith("#/")) return null;
    h = h.slice(2);
    const qIdx = h.indexOf("?");
    let anchor = "";
    if (qIdx !== -1) {
      const params = new URLSearchParams(h.slice(qIdx + 1));
      anchor = params.get("a") || "";
      h = h.slice(0, qIdx);
    }
    const parts = h.split("/").filter(Boolean);
    const lang = (parts[0] === "en" || parts[0] === "zh") ? parts.shift() : state.lang;
    if (!parts.length) return { view: "overview", lang: lang, id: "", band: "", anchor: anchor };
    if (parts[0] === "band" && parts[1]) return { view: "band", lang: lang, band: parts[1], id: "", anchor: anchor };
    if (parts[0] === "doc" && parts[1]) {
      return { view: "doc", lang: lang, id: decodeURIComponent(parts[1]), band: "", anchor: anchor };
    }
    if (findPageMeta(parts[0], lang)) {
      return { view: "doc", lang: lang, id: parts[0], band: "", anchor: anchor };
    }
    return { view: "notfound", lang: lang, id: "", band: "", anchor: "" };
  }

  function renderLoading() {
    let html = '<div class="skeleton" style="padding-top:12px">';
    html += '<div class="sk-line" style="width:45%;height:28px;margin-bottom:22px"></div>';
    for (let i = 0; i < 7; i++) {
      html += '<div class="sk-line" style="width:' + (85 - (i % 3) * 14) + '%"></div>';
    }
    html += "</div>";
    els.content.innerHTML = html;
    els.toc.innerHTML = "";
  }

  function renderNotFound() {
    const tr = t();
    els.shell.classList.add("is-overview");
    els.content.innerHTML =
      '<div class="band-hero"><div class="band-hero-icon">' + ICONS.book + "</div><div><h1>" + esc(tr.notFoundTitle) + "</h1><p>" + esc(tr.notFoundDesc) + '</p></div></div>' +
      '<p><a class="btn-primary" href="#/' + state.lang + '">' + esc(tr.goHome) + ICONS.arrowRight + "</a></p>";
  }

  function shortDesc(metaFull, pageMarkdownCache) {
    const md = pageMarkdownCache || "";
    if (!md) return "";
    const firstPara = md.split(/\n\s*\n/).find(block => {
      const s = block.trim();
      return s && !s.startsWith("#") && !s.startsWith("|") && !s.startsWith("```") && !s.startsWith(">");
    });
    if (!firstPara) return "";
    return firstPara.replace(/`([^`]*)`/g, "$1").replace(/\s+/g, " ").trim().slice(0, 90);
  }

  const descCache = { zh: {}, en: {} };

  function warmDescriptions(lang) {
    // Preload group first pages to fill descriptions for directory cards lazily without blocking.
    const m = manifest(lang);
    const ids = ["manager", "views", "reflection_usage", "serialization", "thread_manager"];
    ids.forEach(id => {
      if (m.pages.some(p => p.id === id) && !descCache[lang][id]) {
        loadPageData(lang, id).then(p => {
          descCache[lang][id] = shortDesc(p, p.markdown);
        }).catch(() => {});
      }
    });
  }

  function renderOverview() {
    const tr = t();
    const m = manifest();
    els.shell.classList.add("is-overview");
    els.toc.innerHTML = "";
    highlightActiveBandPill("api");

    const modCount = m.groups.filter(g => g.band === "modules").reduce((acc, g) => acc + g.pages.length, 0);

    // Core module cards
    let coreCards = "";
    ["ecs", "reflection", "serialization", "thread"].forEach(key => {
      const mm = MODULE_META[key];
      const tags = (state.lang === "zh" ? mm.tagsZh : mm.tagsEn).map(tg => '<span class="mc-tag">' + esc(tg) + "</span>").join("");
      const links = mm.links.map(lid => {
        const pmeta = findPageMeta(lid);
        if (!pmeta) return "";
        const lbl = navLabel(pmeta, key);
        return '<a href="#/' + state.lang + "/doc/" + lid + '">' + esc(lbl) + "</a>";
      }).join("");
      coreCards +=
        '<div class="module-card" style="--card-accent:' + mm.accent + '">' +
          '<div class="mc-head">' +
            '<div class="mc-icon" style="color:' + mm.fg + ';background:' + (state.theme === "dark" ? mm.darkBg : mm.bg) + '">' + ICONS[mm.icon] + "</div>" +
            "<div>" +
              '<div class="mc-title">' + esc(groupTitle({ group: key, title_zh: key, title_en: key })) + "</div>" +
              '<div class="mc-sub">' + esc(mm.entry === "thread_manager" ? "include/thread/manager.hpp" : "include/" + (key === "ecs" ? "ecs/" : key + "/")) + "</div>" +
            "</div>" +
          "</div>" +
          '<p class="mc-desc">' + esc(state.lang === "zh" ? mm.descZh : mm.descEn) + "</p>" +
          '<div class="mc-tags">' + tags + "</div>" +
          '<div class="mc-links">' + links + '<a class="mc-enter" href="#/' + state.lang + "/doc/" + mm.entry + '">' + (state.lang === "zh" ? "进入文档" : "Open docs") + " →</a></div>" +
        "</div>";
    });

    // Config preview table (verified defaults)
    const cfgRows = [
      ["LCF_MINIMAL_STACK", "0", state.lang === "zh" ? "启用最小栈缓冲模式" : "Minimal stack buffer mode"],
      ["REFLECT_MAX_FIELDS", "64", state.lang === "zh" ? "单个类型可注册的字段数上限" : "Maximum fields per reflected type"],
      ["UTF8PP_USE_LAYERED_ALLOCATOR", "ON", state.lang === "zh" ? "UTF-8 字符串使用分层分配器" : "Use layered allocator in utf8pp"],
      ["VOID_ANY_ENABLE_SSO", "ON", state.lang === "zh" ? "void_any 小对象内联存储" : "Enable small-object optimization"],
      ["VOID_ANY_USE_LAYERED_ALLOCATOR", "ON", state.lang === "zh" ? "void_any 使用分层分配器" : "Use layered allocator in void_any"]
    ];
    let cfgTableHtml = '<table><thead><tr><th>' + (state.lang === "zh" ? "宏名称" : "Macro") + "</th><th>" + (state.lang === "zh" ? "默认" : "Default") + "</th><th>" + (state.lang === "zh" ? "作用" : "Purpose") + "</th></tr></thead><tbody>";
    cfgRows.forEach(r => {
      cfgTableHtml += '<tr><td><code style="font-family:var(--font-mono);font-size:12px;color:var(--inline-code-fg)">' + r[0] + '</code></td><td><span class="mc-tag" style="font-family:var(--font-mono)">' + r[1] + "</span></td><td>" + esc(r[2]) + "</td></tr>";
    });
    cfgTableHtml += "</tbody></table>";

    // Directory cards grouped by group
    const modGroups = m.groups.filter(g => g.band === "modules");
    let filterHtml = '<button type="button" class="filter-chip' + (state.filterGroup === "all" ? " active" : "") + '" data-filter-group="all">' + esc(tr.filterAll) + "</button>";
    modGroups.forEach(g => {
      filterHtml += '<button type="button" class="filter-chip' + (state.filterGroup === g.group ? " active" : "") + '" data-filter-group="' + esc(g.group) + '">' + esc(groupTitle(g)) + "</button>";
    });

    function dirCardsHtml(filter) {
      let cards = "";
      modGroups.forEach(g => {
        if (filter !== "all" && g.group !== filter) return;
        const items = g.pages.map(p => {
          const metaFull = findPageMeta(p.id) || p;
          const sym = metaFull.title.indexOf(" — ") !== -1 ? metaFull.title.split(" — ")[0].trim() : metaFull.title;
          const descPart = metaFull.title.indexOf(" — ") !== -1 ? metaFull.title.split(" — ").slice(1).join(" — ") : "";
          return '<li><a href="#/' + state.lang + "/doc/" + p.id + '"><span class="dir-sym">' + esc(sym) + '</span><span class="dir-desc">' + esc(descPart) + "</span></a></li>";
        }).join("");
        cards +=
          '<div class="dir-card">' +
            '<div class="dir-card-head"><div class="dir-card-title">' + (ICONS[GROUP_ICON[g.group]] || ICONS.box) + "<span>" + esc(groupTitle(g)) + '</span></div><span class="dir-card-count">' + g.pages.length + " " + esc(tr.pagesUnit) + "</span></div>" +
            '<ul class="dir-links">' + items + "</ul>" +
          "</div>";
      });
      return cards;
    }

    els.content.innerHTML =
      '<section class="hero">' +
        '<div class="hero-copy">' +
          '<div class="hero-badge"><span class="pulse"></span>' + esc(tr.heroBadge) + "</div>" +
          "<h1>" + esc(tr.heroTitle1) + '<span class="grad-text">' + esc(tr.heroTitleGrad) + "</span></h1>" +
          '<p class="hero-lead">' + esc(tr.heroLead) + "</p>" +
          '<div class="hero-cta">' +
            '<a class="btn-primary" href="#/' + state.lang + '/doc/quickstart">' + esc(tr.ctaStart) + ICONS.arrowRight + "</a>" +
            '<a class="btn-secondary" href="#/' + state.lang + '/doc/config">' + esc(tr.ctaConfig) + "</a>" +
          "</div>" +
          '<div class="hero-stats">' +
            '<div class="hero-stat"><div class="hero-stat-val">4</div><div class="hero-stat-lbl">' + esc(tr.statModules) + "</div></div>" +
            '<div class="hero-stat"><div class="hero-stat-val">' + modCount + "</div><div class=\"hero-stat-lbl\">" + esc(tr.statApis) + "</div></div>" +
            '<div class="hero-stat"><div class="hero-stat-val">' + m.pages.length + "</div><div class=\"hero-stat-lbl\">" + esc(tr.statPages) + "</div></div>" +
            '<div class="hero-stat"><div class="hero-stat-val">C++20</div><div class="hero-stat-lbl">' + esc(tr.statLang) + "</div></div>" +
          "</div>" +
        "</div>" +
        '<div class="hero-showcase">' +
          '<div class="code-window" id="hero-code-window">' +
            '<div class="code-window-bar"><div class="win-dots"><span></span><span></span><span></span></div><div class="win-tabs" id="showcase-tabs"></div></div>' +
            '<pre class="code-body"><code id="showcase-code"></code></pre>' +
          "</div>" +
          '<div class="showcase-caption">' + esc(tr.showcaseCaption) + "</div>" +
        "</div>" +
      "</section>" +

      // 上部 库接口
      '<section class="ov-section" id="band-api-section">' +
        '<div class="ov-band-head"><div>' +
          '<div class="ov-band-kicker k-api">' + esc(tr.bandKicker.api) + "</div>" +
          '<h2 class="ov-band-title">' + esc(tr.coreTitle) + "</h2>" +
          '<p class="ov-band-desc">' + esc(tr.coreSub) + "</p>" +
        '</div><a class="ov-more-link" href="#/' + state.lang + '/band/api">' + esc(tr.allCore) + " →</a></div>" +
        '<a class="qs-card" href="#/' + state.lang + '/doc/quickstart">' +
          '<div class="qs-card-left"><div class="qs-card-icon">' + ICONS.rocket + "</div><div><div class=\"qs-card-title\">" + esc(tr.qsTitle) + '</div><div class="qs-card-desc">' + esc(tr.qsDesc) + "</div></div></div>" +
          '<span class="mc-enter" style="color:var(--brand);font-weight:600;font-size:13px;display:inline-flex;align-items:center;gap:6px">' + esc(tr.qsGo) + " →</span>" +
        "</a>" +
        '<div class="module-grid">' + coreCards + "</div>" +
      "</section>" +

      // 中部 宏配置
      '<section class="ov-section" id="band-config-section">' +
        '<div class="ov-band-head"><div>' +
          '<div class="ov-band-kicker k-config">' + esc(tr.bandKicker.config) + "</div>" +
          '<h2 class="ov-band-title">' + esc(tr.cfgTitle) + "</h2>" +
          '<p class="ov-band-desc">' + esc(tr.cfgSub) + "</p>" +
        '</div><a class="ov-more-link" href="#/' + state.lang + '/doc/config">' + esc(tr.cfgMore) + " →</a></div>" +
        '<div class="cfg-panel">' +
          '<div class="cfg-table-wrap">' + cfgTableHtml + "</div>" +
          '<div class="cfg-side"><h4>' + esc(tr.cfgSideTitle) + "</h4><p>" + esc(tr.cfgSideText) + '</p><a class="btn-secondary" style="align-self:flex-start;padding:7px 14px;font-size:13px" href="#/' + state.lang + '/doc/config">' + esc(tr.cfgMore) + "</a></div>" +
        "</div>" +
      "</section>" +

      // 下部 模块接口
      '<section class="ov-section" id="band-modules-section">' +
        '<div class="ov-band-head"><div>' +
          '<div class="ov-band-kicker k-modules">' + esc(tr.bandKicker.modules) + "</div>" +
          '<h2 class="ov-band-title">' + esc(tr.modTitle) + "</h2>" +
          '<p class="ov-band-desc">' + esc(tr.modSub) + "</p>" +
        '</div><a class="ov-more-link" href="#/' + state.lang + '/band/modules">' + esc(tr.modMore) + " →</a></div>" +
        '<div class="filter-chips" id="module-filters">' + filterHtml + "</div>" +
        '<div class="dir-grid" id="module-dir-grid">' + dirCardsHtml(state.filterGroup) + "</div>" +
      "</section>" + footerHtml();

    // Populate showcase tabs
    function renderShowcase() {
      const tabsEl = document.getElementById("showcase-tabs");
      const codeEl = document.getElementById("showcase-code");
      if (!tabsEl || !codeEl) return;
      tabsEl.innerHTML = ["ecs", "thread", "reflection", "serialization"].map(k => {
        const label = state.lang === "zh" ? SHOWCASE[k].labelZh : SHOWCASE[k].labelEn;
        return '<button type="button" class="win-tab' + (state.showcaseTab === k ? " active" : "") + '" data-showcase="' + k + '">' + esc(label) + "</button>";
      }).join("");
      codeEl.innerHTML = window.LCF_MD.highlightCpp(SHOWCASE[state.showcaseTab].code);
    }
    renderShowcase();

    // Filter chips interaction (delegated via content click handler too, explicit binding here)
    document.getElementById("module-filters").addEventListener("click", function (e) {
      const btn = e.target.closest("[data-filter-group]");
      if (!btn) return;
      state.filterGroup = btn.getAttribute("data-filter-group");
      document.querySelectorAll("#module-filters .filter-chip").forEach(c => c.classList.toggle("active", c === btn));
      document.getElementById("module-dir-grid").innerHTML = dirCardsHtml(state.filterGroup);
    });

    document.getElementById("showcase-tabs").addEventListener("click", function (e) {
      const btn = e.target.closest("[data-showcase]");
      if (!btn) return;
      state.showcaseTab = btn.getAttribute("data-showcase");
      renderShowcase();
    });

    warmDescriptions(state.lang);
  }

  function renderBandLanding(band) {
    const tr = t();
    const m = manifest();
    els.shell.classList.add("is-overview");
    els.toc.innerHTML = "";
    highlightActiveBandPill(band);

    if (band === "config") {
      location.hash = "#/" + state.lang + "/doc/config";
      return;
    }

    const groups = m.groups.filter(g => g.band === band);
    const icon = band === "modules" ? "box" : "cube";
    let html =
      '<div class="band-hero"><div class="band-hero-icon">' + ICONS[icon] + "</div><div>" +
        "<h1>" + esc(tr.bands[band]) + "</h1><p>" + esc(tr.bandKicker[band]) + " · " + esc(groups.reduce((a, g) => a + g.pages.length, 0) + " " + tr.pagesUnit) + "</p>" +
      "</div></div>";

    if (band === "api") {
      html += '<a class="qs-card" href="#/' + state.lang + '/doc/quickstart">' +
        '<div class="qs-card-left"><div class="qs-card-icon">' + ICONS.rocket + "</div><div><div class=\"qs-card-title\">" + esc(tr.qsTitle) + '</div><div class="qs-card-desc">' + esc(tr.qsDesc) + "</div></div></div>" +
        '<span style="color:var(--brand);font-weight:600;font-size:13px">' + esc(tr.qsGo) + " →</span></a>";
    }

    html += '<div class="dir-grid">';
    groups.forEach(g => {
      if (g.group === "start") return;
      const items = g.pages.map(p => {
        const metaFull = findPageMeta(p.id) || p;
        const sym = metaFull.title.indexOf(" — ") !== -1 ? metaFull.title.split(" — ")[0].trim() : metaFull.title;
        const descPart = metaFull.title.indexOf(" — ") !== -1 ? metaFull.title.split(" — ").slice(1).join(" — ") : "";
        return '<li><a href="#/' + state.lang + "/doc/" + p.id + '"><span class="dir-sym">' + esc(sym) + '</span><span class="dir-desc">' + esc(descPart) + "</span></a></li>";
      }).join("");
      html +=
        '<div class="dir-card">' +
          '<div class="dir-card-head"><div class="dir-card-title">' + (ICONS[GROUP_ICON[g.group]] || ICONS.box) + "<span>" + esc(groupTitle(g)) + '</span></div><span class="dir-card-count">' + g.pages.length + " " + esc(tr.pagesUnit) + "</span></div>" +
          '<ul class="dir-links">' + items + "</ul>" +
        "</div>";
    });
    html += "</div>";
    html += footerHtml();

    els.content.innerHTML = html;
  }

  function footerHtml() {
    const tr = t();
    return '<footer class="site-footer">' +
      '<div class="sf-left"><strong>LCF-ECS</strong><span>' + esc(tr.brandSub) + '</span><span class="sf-dot">·</span><span>C++20 Header-Only</span></div>' +
      '<div class="sf-links">' +
        '<a href="#/' + state.lang + '/doc/quickstart">' + (state.lang === "zh" ? "快速上手" : "Quick Start") + '</a>' +
        '<a href="#/' + state.lang + '/doc/config">' + esc(tr.bands.config) + '</a>' +
        '<a href="#/' + state.lang + '/band/modules">' + esc(tr.bands.modules) + '</a>' +
      "</div>" +
    "</footer>";
  }

  function renderToc(tocItems) {
    if (state.tocObserver) {
      state.tocObserver.disconnect();
      state.tocObserver = null;
    }
    const tr = t();
    if (!tocItems || tocItems.length === 0) {
      els.toc.innerHTML = "";
      return;
    }
    let html = '<div class="toc-title">' + esc(tr.tocTitle) + '</div><ul class="toc-list">';
    tocItems.forEach(h => {
      html += '<li class="toc-item lv' + h.level + '"><a href="#' + esc(h.id) + '" class="toc-anchor" data-anchor="' + esc(h.id) + '">' + esc(h.title) + "</a></li>";
    });
    html += '</ul><div class="toc-top"><a href="#" id="toc-back-top" style="color:var(--text-muted)">↑ ' + esc(tr.backTop) + "</a></div>";
    els.toc.innerHTML = html;

    if ("IntersectionObserver" in window) {
      const links = {};
      els.toc.querySelectorAll(".toc-anchor").forEach(a => { links[a.getAttribute("data-anchor")] = a; });
      let currentId = null;
      state.tocObserver = new IntersectionObserver(function (entries) {
        entries.forEach(entry => {
          if (entry.isIntersecting) currentId = entry.target.id;
        });
        if (currentId && links[currentId]) {
          els.toc.querySelectorAll(".toc-anchor.active").forEach(a => a.classList.remove("active"));
          links[currentId].classList.add("active");
        }
      }, { rootMargin: "-76px 0px -70% 0px", threshold: 0 });
      tocItems.forEach(h => {
        const el = document.getElementById(h.id);
        if (el) state.tocObserver.observe(el);
      });
    }
  }

  function findAnchorTarget(frag) {
    if (!frag) return null;
    let el = document.getElementById(frag);
    if (el) return el;
    // Try normalized matching for legacy Chinese fragments
    const headings = els.content.querySelectorAll("h2, h3, h4");
    for (let i = 0; i < headings.length; i++) {
      if (headings[i].textContent.replace(/\s+/g, "") === frag.replace(/\s+/g, "")) return headings[i];
    }
    return null;
  }

  function renderDocContent(data) {
    const tr = t();
    const m = manifest();
    const pageMeta = findPageMeta(data.id) || {};
    els.shell.classList.remove("is-overview");

    const groupObj = m.groups.find(g => g.band === data.band && g.group === data.group);
    const groupLabel = groupObj ? groupTitle(groupObj) : data.group;
    const bandLabel = tr.bands[data.band] || data.band;

    let titleHtml = esc(data.title);
    if (data.title.indexOf(" — ") !== -1) {
      const parts = data.title.split(" — ");
      const sym = parts.shift();
      const sub = parts.join(" — ");
      titleHtml = '<span class="title-symbol">' + esc(sym) + '</span><span class="title-sub">' + esc(sub) + "</span>";
    }

    const breadcrumb =
      '<nav class="breadcrumb">' +
        '<a href="#/' + state.lang + '">' + esc(state.lang === "zh" ? "文档首页" : "Docs Home") + "</a><span class=\"sep\">/</span>" +
        (data.band === "config"
          ? '<a href="#/' + state.lang + '/doc/config">' + esc(bandLabel) + "</a>"
          : '<a href="#/' + state.lang + '/band/' + data.band + '">' + esc(bandLabel) + "</a>") +
        '<span class="sep">/</span><span>' + esc(groupLabel) + "</span>" +
      "</nav>";

    let metaChips = '<div class="article-meta">';
    if (pageMeta.header) {
      pageMeta.header.split(/\s+/).filter(Boolean).forEach(function (h) {
        metaChips += '<span class="meta-chip mono">' + ICONS.file + esc(h) + "</span>";
      });
    }
    metaChips += '<span class="meta-chip">' + esc(groupLabel) + "</span></div>";

    // Flatten page list in manifest order for prev/next within band
    const bandPages = m.pages.filter(p => p.band === data.band);
    const idx = bandPages.findIndex(p => p.id === data.id);
    let prevCard = "<div></div>";
    let nextCard = "<div></div>";
    if (idx > 0) {
      const p = bandPages[idx - 1];
      prevCard = '<a class="pager-card" href="#/' + state.lang + "/doc/" + p.id + '"><span class="pager-dir">← ' + esc(tr.prev) + '</span><span class="pager-title">' + esc(p.title.indexOf(" — ") !== -1 ? p.title.split(" — ")[0] : p.title) + "</span></a>";
    }
    if (idx >= 0 && idx < bandPages.length - 1) {
      const p = bandPages[idx + 1];
      nextCard = '<a class="pager-card next" href="#/' + state.lang + "/doc/" + p.id + '"><span class="pager-dir">' + esc(tr.next) + ' →</span><span class="pager-title">' + esc(p.title.indexOf(" — ") !== -1 ? p.title.split(" — ")[0] : p.title) + "</span></a>";
    }

    const rendered = window.LCF_MD.render(data.markdown, {
      lang: state.lang,
      validIds: validIdSet(state.lang)
    });

    els.content.innerHTML =
      breadcrumb +
      '<header class="article-header"><h1 class="page-title">' + titleHtml + "</h1>" + metaChips + "</header>" +
      '<article class="md-body">' + rendered.html + "</article>" +
      '<nav class="pager">' + prevCard + nextCard + "</nav>" + footerHtml();

    document.title = data.title + " · " + tr.docTitle;
    renderToc(rendered.toc);

    // Bind code copy buttons
    els.content.querySelectorAll(".md-copy").forEach(btn => {
      btn.addEventListener("click", function () {
        const wrap = btn.closest(".md-code");
        const codeEl = wrap ? wrap.querySelector("code") : null;
        const text = codeEl ? codeEl.textContent : "";
        copyText(text, function () {
          btn.classList.add("copied");
          btn.querySelector("span").textContent = tr.copied;
          setTimeout(() => {
            btn.classList.remove("copied");
            btn.querySelector("span").textContent = tr.copy;
          }, 1600);
        });
      });
    });
  }

  function copyText(text, done) {
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(done, function () { fallbackCopy(text, done); });
    } else {
      fallbackCopy(text, done);
    }
  }

  function fallbackCopy(text, done) {
    const ta = document.createElement("textarea");
    ta.value = text;
    ta.style.position = "fixed";
    ta.style.opacity = "0";
    document.body.appendChild(ta);
    ta.select();
    try { document.execCommand("copy"); } catch (e) {}
    document.body.removeChild(ta);
    done();
  }

  function navigateToAnchor(frag, replaceHash) {
    const el = findAnchorTarget(frag);
    if (el) {
      el.scrollIntoView({ behavior: "instant", block: "start" });
      if (replaceHash) {
        try {
          history.replaceState(null, "", "#" + frag);
        } catch (e) {}
      }
    }
  }

  let routeSeq = 0;

  function handleRoute() {
    const r = parseRoute();
    if (!r) {
      if (location.hash && !location.hash.startsWith("#/") && els.content.querySelector(".doc-page, .hero")) {
        navigateToAnchor(decodeURIComponent(location.hash.slice(1)), false);
        return;
      }
      location.hash = "#/" + state.lang;
      return;
    }
    const seq = ++routeSeq;
    if (r.lang !== state.lang) {
      state.lang = r.lang;
      try { localStorage.setItem("lcf-docs-lang", state.lang); } catch (e) {}
      applyLangChrome();
    }

    if (r.view === "overview") {
      state.route = { view: "overview", id: "", band: "api" };
      renderSidebar("");
      renderOverview();
      document.title = t().docTitle;
      closeMobileSidebar();
      window.scrollTo({ top: 0, behavior: "instant" });
      return;
    }

    if (r.view === "band") {
      state.route = { view: "band", id: "", band: r.band };
      renderSidebar("");
      renderBandLanding(r.band);
      closeMobileSidebar();
      window.scrollTo({ top: 0, behavior: "instant" });
      return;
    }

    if (r.view === "notfound") {
      renderNotFound();
      renderSidebar("");
      return;
    }

    // Doc view
    const meta = findPageMeta(r.id, state.lang);
    if (!meta) {
      renderSidebar("");
      renderNotFound();
      return;
    }
    if (meta.group && !state.expanded.has(meta.group)) {
      state.expanded.add(meta.group);
    }
    state.route = { view: "doc", id: r.id, band: meta.band };
    renderSidebar(r.id);
    highlightActiveBandPill(meta.band);
    closeMobileSidebar();
    renderLoading();

    loadPageData(state.lang, r.id).then(data => {
      if (seq !== routeSeq) return;
      renderDocContent(data);
      if (r.anchor) {
        setTimeout(() => navigateToAnchor(r.anchor, false), 30);
      } else {
        window.scrollTo({ top: 0, behavior: "instant" });
      }
    }).catch(err => {
      if (seq !== routeSeq) return;
      console.error(err);
      renderNotFound();
    });
  }

  // ---------- Search ----------
  function openSearch() {
    els.searchOverlay.hidden = false;
    els.searchInput.value = "";
    runSearch("");
    setTimeout(() => els.searchInput.focus(), 20);
    if (!state.searchIndex[state.lang]) {
      loadScriptOnce("data/search_" + state.lang + ".js").then(() => {
        state.searchIndex[state.lang] = window.LCF_SEARCH[state.lang] || [];
        runSearch(els.searchInput.value);
      }).catch(() => {});
    }
  }

  function closeSearch() {
    els.searchOverlay.hidden = true;
  }

  function escapeReg(s) {
    return s.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
  }

  function makeSnippet(text, q) {
    const idx = text.toLowerCase().indexOf(q.toLowerCase());
    let start = idx > 40 ? idx - 40 : 0;
    const slice = text.slice(start, start + 170);
    const escaped = esc(slice);
    if (!q) return escaped;
    return escaped.replace(new RegExp("(" + escapeReg(esc(q)) + ")", "ig"), "<mark>$1</mark>");
  }

  function runSearch(rawQuery) {
    const tr = t();
    const q = rawQuery.trim();
    state.searchSel = 0;
    if (!q) {
      const quick = ["quickstart", "manager", "config", "thread_manager", "serialization", "reflection_usage", "bitmap", "list_memory_pool"];
      state.searchResults = quick.map(id => {
        const pm = findPageMeta(id);
        return pm ? { id: id, title: pm.title, band: pm.band, group: pm.group, text: "" } : null;
      }).filter(Boolean);
      state.searchResults._isQuick = true;
    } else {
      const index = state.searchIndex[state.lang] || [];
      const tokens = q.toLowerCase().split(/\s+/).filter(Boolean);
      const scored = [];
      index.forEach(item => {
        const titleLower = item.title.toLowerCase();
        let score = 0;
        let allMatch = true;
        tokens.forEach(tok => {
          let ts = 0;
          if (titleLower === tok) ts = 120;
          else if (titleLower.startsWith(tok)) ts = 70;
          else if (titleLower.indexOf(tok) !== -1) ts = 40;
          const tl = item.text.toLowerCase();
          let pos = tl.indexOf(tok);
          let occ = 0;
          while (pos !== -1 && occ < 4) {
            occ++;
            pos = tl.indexOf(tok, pos + tok.length);
          }
          ts += occ * 6;
          if (ts === 0) allMatch = false;
          score += ts;
        });
        if (allMatch && score > 0) scored.push({ item: item, score: score });
      });
      scored.sort((a, b) => b.score - a.score);
      state.searchResults = scored.slice(0, 24).map(s => s.item);
      state.searchResults._isQuick = false;
    }
    renderSearchResults(q);
  }

  function renderSearchResults(q) {
    const tr = t();
    const items = state.searchResults;
    if (!items.length) {
      els.searchResults.innerHTML = '<div class="sr-empty">' + esc(tr.searchEmpty) + esc(q) + esc(tr.searchEmptySuffix) + "</div>";
      return;
    }
    let html = "";
    if (items._isQuick) {
      html += '<div class="sr-section-label">' + esc(tr.searchQuick) + "</div>";
    }
    items.forEach((it, i) => {
      const bandLabel = tr.bands[it.band] || it.band;
      const titleHtml = q
        ? esc(it.title).replace(new RegExp("(" + escapeReg(esc(q)) + ")", "ig"), "<mark>$1</mark>")
        : esc(it.title);
      html +=
        '<button type="button" class="sr-item' + (i === state.searchSel ? " selected" : "") + '" data-sr-idx="' + i + '">' +
          '<div class="sr-item-top"><span class="sr-title">' + titleHtml + '</span><span class="sr-band-badge">' + esc(bandLabel) + "</span></div>" +
          (it.text && q ? '<div class="sr-snippet">' + makeSnippet(it.text, q) + "</div>" : "") +
        "</button>";
    });
    els.searchResults.innerHTML = html;

    const sel = els.searchResults.querySelector(".sr-item.selected");
    if (sel) sel.scrollIntoView({ block: "nearest" });
  }

  function activateSearchItem(idx) {
    const items = state.searchResults;
    if (!items || !items[idx]) return;
    const target = items[idx];
    closeSearch();
    const targetHash = "#/" + state.lang + "/doc/" + target.id;
    if (location.hash === targetHash) handleRoute();
    else location.hash = targetHash;
  }

  // ---------- Events ----------
  function bindEvents() {
    window.addEventListener("hashchange", function () {
      // If hash is an in-page anchor (does not start with #/), handle as anchor scroll
      if (location.hash && !location.hash.startsWith("#/")) {
        const frag = decodeURIComponent(location.hash.slice(1));
        navigateToAnchor(frag, true);
        return;
      }
      handleRoute();
    });

    // Global click delegation for anchor links & TOC links
    document.addEventListener("click", function (e) {
      const a = e.target.closest("a");
      if (!a) return;
      const anchor = a.getAttribute("data-anchor");
      if (anchor !== null && anchor !== "") {
        e.preventDefault();
        navigateToAnchor(anchor, true);
        return;
      }
      if (a.id === "toc-back-top") {
        e.preventDefault();
        window.scrollTo({ top: 0, behavior: "smooth" });
      }
    });

    // Sidebar group toggle
    els.sidebar.addEventListener("click", function (e) {
      const btn = e.target.closest("[data-toggle-group]");
      if (!btn) return;
      const g = btn.getAttribute("data-toggle-group");
      if (state.expanded.has(g)) state.expanded.delete(g);
      else state.expanded.add(g);
      const groupEl = els.sidebar.querySelector('[data-group="' + g + '"]');
      if (groupEl) {
        groupEl.classList.toggle("expanded", state.expanded.has(g));
        btn.setAttribute("aria-expanded", state.expanded.has(g) ? "true" : "false");
      }
    });

    // Band switch clicks: if already on target band landing, scroll sidebar to that band
    els.bandSwitch.addEventListener("click", function (e) {
      const pill = e.target.closest(".band-pill");
      if (!pill) return;
      const band = pill.getAttribute("data-band");
      if (band === "config") {
        // direct page, handled by hashchange
      }
    });

    // Language buttons
    document.querySelectorAll(".lang-btn").forEach(btn => {
      btn.addEventListener("click", function () {
        const nextLang = btn.getAttribute("data-lang");
        if (nextLang === state.lang) return;
        let targetHash = "#/" + nextLang;
        if (state.route.view === "doc" && state.route.id) {
          targetHash = findPageMeta(state.route.id, nextLang)
            ? "#/" + nextLang + "/doc/" + state.route.id
            : "#/" + nextLang;
        } else if (state.route.view === "band" && state.route.band) {
          targetHash = "#/" + nextLang + "/band/" + state.route.band;
        }
        state.expanded = new Set();
        location.hash = targetHash;
      });
    });

    els.themeToggle.addEventListener("click", function () {
      applyTheme(state.theme === "dark" ? "light" : "dark");
      if (state.route.view === "overview") renderOverview();
    });

    els.sidebarToggle.addEventListener("click", function () {
      const open = !document.body.classList.contains("sidebar-open");
      document.body.classList.toggle("sidebar-open", open);
      els.sidebarBackdrop.hidden = !open;
    });
    els.sidebarBackdrop.addEventListener("click", closeMobileSidebar);

    els.searchOpen.addEventListener("click", openSearch);
    els.searchClose.addEventListener("click", closeSearch);
    els.searchOverlay.addEventListener("click", function (e) {
      if (e.target === els.searchOverlay) closeSearch();
    });

    els.searchInput.addEventListener("input", function () {
      runSearch(els.searchInput.value);
    });

    els.searchResults.addEventListener("click", function (e) {
      const item = e.target.closest("[data-sr-idx]");
      if (!item) return;
      activateSearchItem(parseInt(item.getAttribute("data-sr-idx"), 10));
    });

    document.addEventListener("keydown", function (e) {
      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "k") {
        e.preventDefault();
        if (els.searchOverlay.hidden) openSearch();
        else closeSearch();
        return;
      }
      if (e.key === "/" && !els.searchOverlay.hidden === false) return;
      if (e.key === "/" && els.searchOverlay.hidden) {
        const tag = (document.activeElement && document.activeElement.tagName) || "";
        if (tag !== "INPUT" && tag !== "TEXTAREA") {
          e.preventDefault();
          openSearch();
          return;
        }
      }
      if (!els.searchOverlay.hidden) {
        if (e.key === "Escape") {
          e.preventDefault();
          closeSearch();
        } else if (e.key === "ArrowDown") {
          e.preventDefault();
          if (state.searchResults.length) {
            state.searchSel = (state.searchSel + 1) % state.searchResults.length;
            renderSearchResults(els.searchInput.value.trim());
          }
        } else if (e.key === "ArrowUp") {
          e.preventDefault();
          if (state.searchResults.length) {
            state.searchSel = (state.searchSel - 1 + state.searchResults.length) % state.searchResults.length;
            renderSearchResults(els.searchInput.value.trim());
          }
        } else if (e.key === "Enter") {
          e.preventDefault();
          activateSearchItem(state.searchSel);
        }
      } else if (e.key === "Escape" && document.body.classList.contains("sidebar-open")) {
        closeMobileSidebar();
      }
    });

    window.addEventListener("scroll", function () {
      els.backTop.hidden = window.scrollY < 480;
    }, { passive: true });

    els.backTop.addEventListener("click", function () {
      window.scrollTo({ top: 0, behavior: "smooth" });
    });
  }

  function init() {
    applyTheme(state.theme);
    applyLangChrome();
    bindEvents();

    // Ensure direct doc routes show sidebar from the beginning
    if (!location.hash || location.hash === "#/") {
      history.replaceState(null, "", "#/" + state.lang);
    }
    const r = parseRoute();
    if (r && r.lang) {
      state.lang = r.lang;
      applyLangChrome();
    }
    handleRoute();
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", init);
  } else {
    init();
  }
})();
