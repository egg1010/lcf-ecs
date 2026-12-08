window.DOCS_DATA_EN = window.DOCS_DATA_EN || {};
window.DOCS_DATA_EN['logger'] = {
  title: "logger\\<Capacity> — Buffered logger",
  content: `## logger\\<Capacity> — Buffered logger

No namespace. All interfaces are \`noexcept\`. **Single-threaded buffered core**: \`record\` writes a record into the buffer and \`flush\` drains it to the backend sink; the component has no built-in background thread, so the caller decides when to drain (a worker from the thread module can call \`flush\` periodically). The destructor flushes any remaining records automatically. **Copy and move are deleted** (the sink ctx may point to an external object).

Template parameter \`Capacity\`: number of buffered records, default 1024; the actual capacity is reported by \`capacity()\` and may be larger than \`Capacity\`.

### log_level — Severity levels

\`\`\`cpp
enum class log_level : uint8_t {
    trace = 0, debug = 1, info = 2, warn = 3, error = 4, fatal = 5, off = 6
};
\`\`\`

| Interface | Description |
|------|------|
| \`log_level_name(log_level lv)\` | Returns the level name string (\`"trace"\` … \`"off"\`) |

### log_record — Log record

A trivially copyable fixed-size record, stored by value in the buffer.

| Field | Type | Description |
|------|------|------|
| \`timestamp_ns\` | \`uint64_t\` | Record time (monotonic nanoseconds) |
| \`site\` | \`std::source_location\` | Call-site file/line |
| \`code\` | \`uint32_t\` | Optional error code (e.g. \`code()\` of an operating_message), 0 = none |
| \`message_length\` | \`uint16_t\` | Message bytes (excluding the trailing NUL) |
| \`level\` | \`log_level\` | Severity |
| \`message\` | \`char[log_message_capacity]\` | Message buffer, always NUL-terminated |

\`inline constexpr size_t log_message_capacity = 256\` (including the trailing NUL). Longer messages are truncated to 255 bytes without splitting a UTF-8 multi-byte sequence.

### Sink backend

| Interface | Description |
|------|------|
| \`using log_sink = void (*)(const log_record& rec, void* ctx) noexcept\` | Backend callback type; the meaning of \`ctx\` is defined by the sink |
| \`default_log_sink(const log_record& rec, void* ctx)\` | Default backend: writes via C stdio; \`ctx\` is a \`std::FILE*\`, or \`stderr\` when null |
| \`log_utf8_cut(std::string_view text, size_t cap)\` | Returns the number of bytes to keep when truncating to \`cap\` bytes without splitting a UTF-8 sequence |

### log_overflow_policy — Buffer-full policy

\`\`\`cpp
enum class log_overflow_policy : uint8_t {
    drop_new = 0,          // drop the new record (default)
    overwrite_oldest = 1   // overwrite the oldest record
};
\`\`\`

### logger interfaces

#### Construction and destruction

| Interface | Description |
|------|------|
| \`logger()\` | Default construction; on allocation failure an OOM diagnostic (error code \`out_of_memory\`) is printed, the registered OOM hook is notified, and the program terminates |
| \`explicit logger(operating_message& error, std::source_location site = std::source_location::current())\` | Recoverable construction: with an OOM hook registered, allocation failure writes \`om_err_out_of_memory\` (error level) and keeps an empty buffer; the object stays safe to use (writes return false, \`flush\` returns 0). Without a hook it terminates like the default constructor |
| \`~logger()\` | Automatically calls \`flush()\` before destruction to drain remaining records |
| Copy/move construction and assignment | All deleted; copying and moving are forbidden |

#### Configuration

| Interface | Description |
|------|------|
| \`set_level(log_level lv)\` / \`level()\` | Set/query the minimum recorded level, default \`info\`; records below it or at \`off\` are filtered out (returns false, no error reported) |
| \`set_sink(log_sink fn, void* ctx = nullptr)\` | Set the backend; a null \`fn\` restores the default sink (stderr) |
| \`set_overflow_policy(log_overflow_policy p)\` / \`overflow_policy()\` | Set/query the buffer-full policy, default \`drop_new\` |

#### Recording

| Interface | Description |
|------|------|
| \`record(log_level lv, std::string_view text, uint32_t code = 0, std::source_location site = std::source_location::current())\` | Enqueues a record, returns true on success; returns false when filtered by level, dropped on a full buffer, or rejected by an empty buffer |
| \`record(log_level lv, const char* text, uint32_t code = 0, site...)\` | Raw-pointer overload; \`nullptr\` is recorded as an empty message, never crashes |
| \`trace(text, site...)\` / \`debug(...)\` / \`info(...)\` / \`warn(...)\` / \`error(...)\` / \`fatal(...)\` | Per-level shortcuts, equivalent to \`record(level, text, 0, site)\`, returning bool |

When the buffer is full: \`drop_new\` discards the new record and returns false; \`overwrite_oldest\` evicts the oldest record and returns true (evicted records count toward \`dropped_count()\`).

#### Draining

| Interface | Description |
|------|------|
| \`flush()\` | Drains all pending records to the sink, returns the number drained |
| \`flush(size_t max_records)\` | Budgeted drain, consumes at most \`max_records\` records and keeps the rest, returns the number drained |

#### Status and statistics

| Interface | Description |
|------|------|
| \`status()\` | Returns the error-reporting object \`operating_message&\` (an internal object by default, or the injected one for recoverable construction); the first failure is sticky, call \`reset()\` to continue |
| \`dropped_count()\` | Cumulative dropped records (full-buffer drops + overwrite evictions) |
| \`pending_count()\` | Number of records waiting to be drained |
| \`clear()\` | Discards all pending records (not counted in \`dropped_count()\`) |
| \`static constexpr capacity()\` | Actual buffer capacity |

### Error reporting

Failures are reported through the operating_message returned by \`status()\` (first failure sticky):

| Error code | Level | Trigger |
|--------|------|---------|
| \`om_err_capacity_exceeded\` | warn | Buffer full with \`drop_new\` policy, the new record was dropped |
| \`om_err_out_of_memory\` | warn | A write is rejected by the empty buffer left after a failed recoverable construction |

### Usage

\`\`\`cpp
logger<1024> lg;                       // default: info level, drop_new, stderr backend

lg.info("startup");                    // enqueue
lg.warn("disk almost full");
lg.record(log_level::error, "write failed", om_err_io_failed.code);
lg.flush();                            // drain to stderr

// custom backend
struct file_ctx { std::FILE* fp; };
void file_sink(const log_record& rec, void* p) noexcept
{
    auto* c = static_cast<file_ctx*>(p);
    std::fprintf(c->fp, "[%s] %.*s\\n", log_level_name(rec.level),
                 static_cast<int>(rec.message_length), rec.message);
}
file_ctx ctx{std::fopen("app.log", "w")};
lg.set_sink(&file_sink, &ctx);
lg.set_level(log_level::trace);        // enable all levels

// keep-the-most-recent-N semantics
lg.set_overflow_policy(log_overflow_policy::overwrite_oldest);

// budgeted draining (e.g. a thread worker consumes a slice per round)
size_t n = lg.flush(64);
while (lg.pending_count() > 0) { lg.flush(64); }

// error checking and recovery
if (!lg.status())
{
    // the buffer was full: lg.status().code() == om_err_capacity_exceeded.code
    lg.status().reset();
}
uint64_t lost = lg.dropped_count();

// recoverable construction (requires a registered OOM hook)
operating_message om;
logger<1024> safe_lg(om);
if (!om) { /* allocation failed; safe_lg is an empty buffer, writes return false */ }

// the destructor drains remaining records automatically
\`\`\`

### What not to do

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Expecting sink output right after \`record\` | Records only enter the buffer; nothing is drained | Call \`flush()\` or \`flush(max)\` |
| Calling one logger from multiple threads | Single-threaded core, no internal synchronization | One logger per thread, or serialize through the thread module |
| Recording back into this logger inside the sink callback | New records keep being drained in the same round | Only produce output inside the sink; never write back |
| Copying or moving a logger | Deleted, compile error | Use in place, or pass by pointer/reference |
| Never checking \`status()\`/\`dropped_count()\` after the buffer fills | Silent log loss | Check periodically; switch to \`overwrite_oldest\` or increase \`Capacity\` if needed |
| Using the default constructor when allocation failure must be recoverable | The default constructor terminates on allocation failure | Construct with \`logger(om)\` and check om (register an OOM hook first) |
| Expecting \`clear()\` to count toward drop statistics | \`clear()\` is a deliberate discard and is not counted | Read \`dropped_count()\` for drop statistics |
| Letting the sink ctx object die before the logger | Dangling pointer | Keep the ctx object alive for the logger's lifetime (the destructor drains) |

---
`
};