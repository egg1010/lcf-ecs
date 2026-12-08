window.DOCS_DATA = window.DOCS_DATA || {};

window.DOCS_DATA['logger'] = {
  id: 'logger',
  title: "logger\\<Capacity> — 缓冲日志",
  category: 'log',
  icon: 'L',
  order: 62,
  content: `## logger\\<Capacity> — 缓冲日志

无命名空间。所有接口 \`noexcept\`。**单线程缓冲核心**：\`record\` 将记录写入缓冲，\`flush\` 排空到后端 sink；组件不内置后台线程，排空时机由调用方决定（可由 thread 模块的 worker 周期调用 \`flush\`）。析构时自动排空残留记录。**禁止拷贝与移动**（sink ctx 可能指向外部对象）。

模板参数 \`Capacity\`：缓冲记录条数，默认 1024；真实容量以 \`capacity()\` 为准（可能大于 \`Capacity\`）。

### log_level — 日志级别

\`\`\`cpp
enum class log_level : uint8_t {
    trace = 0, debug = 1, info = 2, warn = 3, error = 4, fatal = 5, off = 6
};
\`\`\`

| 接口 | 说明 |
|------|------|
| \`log_level_name(log_level lv)\` | 返回级别名称字符串（\`"trace"\` … \`"off"\`） |

### log_record — 日志记录

可平凡复制的定长记录，直接按值存入缓冲。

| 字段 | 类型 | 说明 |
|------|------|------|
| \`timestamp_ns\` | \`uint64_t\` | 记录时刻（单调纳秒） |
| \`site\` | \`std::source_location\` | 调用点文件/行号 |
| \`code\` | \`uint32_t\` | 可选错误码（如 operating_message 的 \`code()\`），0 = 无 |
| \`message_length\` | \`uint16_t\` | 消息字节数（不含结尾 NUL） |
| \`level\` | \`log_level\` | 级别 |
| \`message\` | \`char[log_message_capacity]\` | 消息缓冲，始终以 NUL 结尾 |

\`inline constexpr size_t log_message_capacity = 256\`（含结尾 NUL）。超长消息截断到 255 字节，截断不切分 UTF-8 多字节序列。

### sink 后端

| 接口 | 说明 |
|------|------|
| \`using log_sink = void (*)(const log_record& rec, void* ctx) noexcept\` | 后端回调类型；\`ctx\` 语义由 sink 自定 |
| \`default_log_sink(const log_record& rec, void* ctx)\` | 默认后端：C stdio 直写；\`ctx\` 为 \`std::FILE*\`，空则写 \`stderr\` |
| \`log_utf8_cut(std::string_view text, size_t cap)\` | 返回截断到 \`cap\` 字节且不切分 UTF-8 序列的保留字节数 |

### log_overflow_policy — 缓冲满策略

\`\`\`cpp
enum class log_overflow_policy : uint8_t {
    drop_new = 0,          // 丢新记录（默认）
    overwrite_oldest = 1   // 覆盖最旧记录
};
\`\`\`

### logger 接口

#### 构造与析构

| 接口 | 说明 |
|------|------|
| \`logger()\` | 默认构造；分配失败输出 OOM 诊断（错误码 \`out_of_memory\`）、通知已注册的 OOM 钩子后终止程序 |
| \`explicit logger(operating_message& error, std::source_location site = std::source_location::current())\` | 可恢复构造：已注册 OOM 钩子时，分配失败写入 \`om_err_out_of_memory\`（error 级）并保持空缓冲，对象仍可安全使用（写入返回 false，\`flush\` 返回 0）；未注册钩子时与默认构造一样终止 |
| \`~logger()\` | 析构前自动 \`flush()\` 排空残留记录 |
| 拷贝构造/赋值、移动构造/赋值 | 全部删除，禁止拷贝与移动 |

#### 配置

| 接口 | 说明 |
|------|------|
| \`set_level(log_level lv)\` / \`level()\` | 设置/查询最低记录级别，默认 \`info\`；低于该级别或 \`off\` 的记录被过滤（返回 false，不上报错误） |
| \`set_sink(log_sink fn, void* ctx = nullptr)\` | 设置后端；\`fn\` 为空恢复默认 sink（stderr） |
| \`set_overflow_policy(log_overflow_policy p)\` / \`overflow_policy()\` | 设置/查询缓冲满策略，默认 \`drop_new\` |

#### 记录

| 接口 | 说明 |
|------|------|
| \`record(log_level lv, std::string_view text, uint32_t code = 0, std::source_location site = std::source_location::current())\` | 记录入缓冲，成功返回 true；被级别过滤、缓冲满丢弃或空缓冲时返回 false |
| \`record(log_level lv, const char* text, uint32_t code = 0, site...)\` | 裸指针重载；\`nullptr\` 记为空消息，不崩 |
| \`trace(text, site...)\` / \`debug(...)\` / \`info(...)\` / \`warn(...)\` / \`error(...)\` / \`fatal(...)\` | 各级别快捷接口，等价 \`record(级别, text, 0, site)\`，返回 bool |

缓冲满时：\`drop_new\` 丢弃新记录并返回 false；\`overwrite_oldest\` 覆盖最旧记录并返回 true（被覆盖条数计入 \`dropped_count()\`）。

#### 排空

| 接口 | 说明 |
|------|------|
| \`flush()\` | 排空全部待处理记录到 sink，返回排出条数 |
| \`flush(size_t max_records)\` | 限量排空，最多消费 \`max_records\` 条，未尽部分保留，返回排出条数 |

#### 状态与统计

| 接口 | 说明 |
|------|------|
| \`status()\` | 返回错误上报对象 \`operating_message&\`（默认内部对象，可恢复构造时为注入对象）；首个失败粘滞，\`reset()\` 后可继续 |
| \`dropped_count()\` | 累计丢弃条数（满丢弃 + 覆盖淘汰） |
| \`pending_count()\` | 待排空记录数 |
| \`clear()\` | 丢弃全部待排空记录（不计入 \`dropped_count()\`） |
| \`static constexpr capacity()\` | 真实缓冲容量 |

### 错误上报

失败经 \`status()\` 返回的 operating_message 上报（首个失败粘滞）：

| 错误码 | 级别 | 触发条件 |
|--------|------|---------|
| \`om_err_capacity_exceeded\` | warn | 缓冲满且策略为 \`drop_new\`，新记录被丢弃 |
| \`om_err_out_of_memory\` | warn | 可恢复构造分配失败后空缓冲上写入被拒绝 |

### 使用

\`\`\`cpp
logger<1024> lg;                       // 默认 info 级、drop_new、stderr 后端

lg.info("startup");                    // 入缓冲
lg.warn("disk almost full");
lg.record(log_level::error, "write failed", om_err_io_failed.code);
lg.flush();                            // 排空到 stderr

// 自定义后端
struct file_ctx { std::FILE* fp; };
void file_sink(const log_record& rec, void* p) noexcept
{
    auto* c = static_cast<file_ctx*>(p);
    std::fprintf(c->fp, "[%s] %.*s\\n", log_level_name(rec.level),
                 static_cast<int>(rec.message_length), rec.message);
}
file_ctx ctx{std::fopen("app.log", "w")};
lg.set_sink(&file_sink, &ctx);
lg.set_level(log_level::trace);        // 放开全部级别

// 保留最近 N 条语义
lg.set_overflow_policy(log_overflow_policy::overwrite_oldest);

// 分片排空（如 thread worker 每轮消费一部分）
size_t n = lg.flush(64);
while (lg.pending_count() > 0) { lg.flush(64); }

// 错误检查与恢复
if (!lg.status())
{
    // 缓冲曾满：lg.status().code() == om_err_capacity_exceeded.code
    lg.status().reset();
}
uint64_t lost = lg.dropped_count();

// 可恢复构造（需已注册 OOM 钩子）
operating_message om;
logger<1024> safe_lg(om);
if (!om) { /* 分配失败，safe_lg 为空缓冲，写入返回 false */ }

// 析构自动排空残留记录
\`\`\`

### 不要做什么

| 错误做法 | 问题 | 正确做法 |
|---------|------|---------|
| 期望 \`record\` 后立即在 sink 看到输出 | 记录只入缓冲，不触发排空 | 调用 \`flush()\` 或 \`flush(max)\` |
| 多线程同时调用同一 logger | 单线程核心，无内部同步 | 每线程一个 logger，或经 thread 模块串行化 |
| sink 回调内向本 logger 回写记录 | 新记录会在本轮继续排空 | sink 内只做输出，不回写本 logger |
| 拷贝或移动 logger | 已删除，编译错误 | 就地使用，或经指针/引用传递 |
| 缓冲满后不检查 \`status()\`/\`dropped_count()\` | 丢日志无感知 | 周期检查，必要时改用 \`overwrite_oldest\` 或增大 \`Capacity\` |
| 需要分配失败可恢复时用默认构造 | 默认构造分配失败会终止程序 | 用 \`logger(om)\` 构造并检查 om（需先注册 OOM 钩子） |
| 依赖 \`clear()\` 计入丢弃统计 | \`clear()\` 是主动丢弃，不计数 | 统计丢弃看 \`dropped_count()\` |
| sink ctx 指向的对象先于 logger 析构 | 悬空指针 | 保证 ctx 对象生命周期覆盖 logger（析构会排空） |

---
`
};