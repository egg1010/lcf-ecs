window.DOCS_DATA_EN = window.DOCS_DATA_EN || {};
window.DOCS_DATA_EN['spatial_hash'] = {
  title: "ecs::spatial_hash\\<Coord, Dim> — Spatial hash",
  content: `## ecs::spatial_hash\\<Coord, Dim> — Spatial hash

Namespace \`ecs\`. All interfaces are \`noexcept\`. An entity-keyed spatial index (collision broadphase): maintains entity positions and provides AABB / radius / neighbor / candidate-pair queries. Independent of the ECS storage and usable standalone. Single-threaded component.

### Template parameters and types

| Parameter/type | Description |
|------|------|
| \`Coord\` | Coordinate scalar, must be a floating-point type (default \`float\`), otherwise a compile error |
| \`Dim\` | Dimension, must be within [1, 4] (default 2), otherwise a compile error |
| \`position_type\` | \`std::array<Coord, Dim>\`, the input/output type of all position interfaces |
| \`cell_coord_type\` | \`std::array<int64_t, Dim>\`, the grid-cell coordinate type |

Negative and extremely large finite coordinates are safe to use; positions containing NaN / infinity are treated as invalid arguments.

### Construction

| Interface | Description |
|------|------|
| \`spatial_hash()\` | Default construction, \`cell_size = 1\` |
| \`explicit spatial_hash(Coord cell_size, operating_message* om = nullptr)\` | Specifies the cell edge length; a non-positive or non-finite \`cell_size\` reports \`invalid_argument\` and falls back to 1; \`om\` is an injected external error object, an internal one is used when null |
| \`spatial_hash(Coord cell_size, operating_message& om)\` | Reference-injection overload |

### Modification

| Interface | Description |
|------|------|
| \`insert(entity e, const position_type& p)\` | Inserts an entity with its position, returns true on success; returns false and reports on invalid entity / non-finite position / duplicate insert / capacity exceeded |
| \`update(entity e, const position_type& p)\` | Updates the position of an inserted entity; returns false (\`not_found\`) if not inserted; on capacity failure the old state is fully preserved |
| \`remove(entity e)\` | Removes an entity; returns false and reports if the entity is invalid or not inserted |
| \`clear()\` | Removes all entities and cells |
| \`reserve(size_t n)\` | Reserves capacity; \`n = 0\` is a no-op, oversized values are clamped to the limit |

### Queries (callback versions)

Callback versions return the hit count; queries are const operations.

| Interface | Callback signature | Description |
|------|---------|------|
| \`query_aabb(const position_type& min, const position_type& max, Fn&& fn) const\` | \`fn(entity)\` | Axis-aligned bounding-box query, **bounds inclusive**; silently returns 0 when any component has \`min > max\`; non-finite min/max reports \`invalid_argument\` and returns 0 |
| \`query_radius(const position_type& center, Coord r, Fn&& fn) const\` | \`fn(entity)\` | Radius query, hits when squared distance ≤ r² (boundary inclusive); \`r < 0\` or non-finite center/r reports \`invalid_argument\` and returns 0 |
| \`for_each_neighbor(entity e, Coord r, Fn&& fn) const\` | \`fn(entity)\` | Radius neighbors centered at e's current position, **excluding e itself**, returns the neighbor count; returns 0 and reports when e is invalid / not inserted / r is illegal |
| \`query_pairs(Fn&& fn) const\` | \`fn(entity a, entity b)\` | Broadphase candidate pairs: only reports pairs in the same or adjacent cells (per-dimension cell coordinate difference ≤ 1), each unordered pair exactly once, returns the pair count; returns 0 with fewer than 2 entities |

### Queries (std::vector output versions)

Results are **appended** to the output container without clearing existing content; returns the number appended.

| Interface | Description |
|------|------|
| \`query_aabb(min, max, std::vector<entity>& out) const\` | Appends AABB query results to \`out\` |
| \`query_radius(center, r, std::vector<entity>& out) const\` | Appends radius query results to \`out\` |
| \`query_pairs(std::vector<std::pair<entity, entity>>& out) const\` | Appends candidate pairs to \`out\` |

### Observation

| Interface | Description |
|------|------|
| \`size()\` | Number of inserted entities |
| \`empty()\` | Whether empty |
| \`cell_count()\` | Number of currently occupied cells |
| \`cell_size()\` | Cell edge length (the actual value after the constructor fallback) |
| \`contains(entity e) const\` | Whether inserted; a pure query, never reports errors |
| \`position_of(entity e) const\` | Returns \`const position_type*\`; returns \`nullptr\` when invalid or not inserted, never reports errors |
| \`message()\` / \`message() const\` | Current error-reporting object (the injected external object or the internal one) |

### Error reporting

Failures are reported through the operating_message returned by \`message()\` (warn level, first failure sticky, call \`reset()\` to continue):

| Error code | Trigger |
|--------|---------|
| \`om_err_invalid_entity\` | insert/update/remove/for_each_neighbor received an invalid entity |
| \`om_err_invalid_argument\` | Non-finite position/radius, negative radius, non-positive or non-finite cell_size |
| \`om_err_already_exists\` | insert of an entity that is already present |
| \`om_err_not_found\` | update/remove/for_each_neighbor on an entity that is not inserted |
| \`om_err_capacity_exceeded\` | insert/update capacity exceeded |

### Usage

\`\`\`cpp
using ecs::spatial_hash;
using ecs::entity;
using pos2 = std::array<float, 2>;

spatial_hash<float, 2> grid(10.0f);    // cell edge length 10
grid.reserve(1024);

entity a(1, 1), b(2, 1), c(3, 1);      // entities usually come from manager::create_entity()
grid.insert(a, pos2{0.0f, 0.0f});
grid.insert(b, pos2{5.0f, 5.0f});
grid.insert(c, pos2{100.0f, 100.0f});

// update after moving
grid.update(a, pos2{4.0f, 4.0f});

// AABB query (callback version, bounds inclusive)
size_t hits = grid.query_aabb(pos2{0.0f, 0.0f}, pos2{10.0f, 10.0f},
    [](entity e) { /* hits a and b */ });

// radius query (std::vector output version, appends without clearing)
std::vector<entity> near;
grid.query_radius(pos2{4.0f, 4.0f}, 3.0f, near);   // a and b

// neighbor query (excludes self)
size_t n = grid.for_each_neighbor(a, 3.0f, [](entity other) { /* b */ });

// broadphase candidate pairs
grid.query_pairs([](entity x, entity y) { /* narrowphase exact test */ });
std::vector<std::pair<entity, entity>> pairs;
grid.query_pairs(pairs);

// observation
bool has = grid.contains(a);
const pos2* p = grid.position_of(a);   // points to the internal position; invalidated by update/remove/clear
size_t cells = grid.cell_count();

// error checking
grid.insert(a, pos2{0.0f, 0.0f});      // false, duplicate insert
if (!grid.message())
{
    // grid.message().code() == om_err_already_exists.code
    grid.message().reset();
}

// illegal cell_size fallback
operating_message om;
spatial_hash<float, 2> fallback(0.0f, om);   // reports invalid_argument
fallback.cell_size();                        // 1 (fallback value)

// 3D / double precision
spatial_hash<double, 3> volume(2.0);
volume.insert(a, std::array<double, 3>{1.0, 2.0, 3.0});

grid.remove(a);
grid.clear();
\`\`\`

### What not to do

| Wrong practice | Problem | Correct practice |
|---------|------|---------|
| Calling \`insert\` again to move an inserted entity | Returns false (\`already_exists\`), position unchanged | Use \`update\` |
| Calling \`update\` on an entity that is not inserted | Returns false (\`not_found\`) | \`insert\` first, or check \`contains\` |
| Caching the \`position_of\` pointer across update/remove/clear | The pointer is invalidated | Fetch it again before each use |
| Expecting \`query_pairs\` to report every entity pair | Only same-cell or adjacent-cell candidate pairs are reported | Enumerate all pairs yourself, or increase \`cell_size\` |
| Expecting the vector output versions to clear the container | Results are appended without clearing | Call \`out.clear()\` yourself before reuse |
| Passing NaN / infinity positions or a negative radius | Reports \`invalid_argument\`, the query returns 0 | Validate that values are finite before calling |
| Calling \`query_aabb\` with min > max | Silently returns 0, nothing reported | Ensure every component of min ≤ max |
| Operating one spatial_hash from multiple threads | Single-threaded component, no internal synchronization | One instance per thread, or serialize through the thread module |
| Modifying this index inside a query callback | Traversal state is corrupted | Collect results first, modify after the query |

---
`
};