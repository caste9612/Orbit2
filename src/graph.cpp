#include "graph.h"

#include <algorithm>

namespace orbit {
namespace {

bool begins(Str text, Str with) { return text.len >= with.len && !std::memcmp(text.ptr, with.ptr, with.len); }
Str from(Str text, usize at) { return Str(text.ptr + min_of(at, text.len), text.len - min_of(at, text.len)); }

Str field(Str* line) { // up to the next tab
    usize n = 0;
    while (n < line->len && line->ptr[n] != '\t') ++n;
    const Str out(line->ptr, n);
    *line = from(*line, n + 1);
    return out;
}

i64 whole(Str text) {
    i64 n = 0;
    for (usize i = 0; i < text.len && text.ptr[i] >= '0' && text.ptr[i] <= '9'; ++i) n = n * 10 + (text.ptr[i] - '0');
    return n;
}

bool says_claude(Str text) {
    constexpr Str k_name = "claude";
    for (usize at = 0; at + k_name.len <= text.len; ++at) {
        usize i = 0;
        while (i < k_name.len && (text.ptr[at + i] | 0x20) == k_name.ptr[i]) ++i;
        if (i == k_name.len) return true;
    }
    return false;
}

void read_refs(GraphCommit* c, Arena* arena, Str said) {
    u32 most = said.len ? 1u : 0u;
    for (usize i = 0; i + 1 < said.len; ++i) most += said.ptr[i] == ',' && said.ptr[i + 1] == ' ';
    if (!most) return;
    c->refs = push_array<GraphRef>(arena, most);
    while (said.len) {
        usize n = 0;
        while (n < said.len && !(said.ptr[n] == ',' && n + 1 < said.len && said.ptr[n + 1] == ' ')) ++n;
        Str one(said.ptr, n);
        said = from(said, n + 2);
        GraphRef ref;
        if (begins(one, "HEAD -> ")) {
            ref.here = true;
            one = from(one, 8);
        }
        if (begins(one, "tag: ")) one = from(one, 5);
        if (begins(one, "refs/heads/")) one = from(one, 11);
        else if (begins(one, "refs/tags/")) {
            one = from(one, 10);
            ref.kind = RefKind::Tag;
        } else if (begins(one, "refs/remotes/")) {
            one = from(one, 13);
            usize slash = 0;
            while (slash < one.len && one.ptr[slash] != '/') ++slash;
            one = from(one, slash + 1);
            ref.kind = RefKind::Remote;
            ref.server = true;
        } else if (str_eq(one, "HEAD")) ref.here = true; // on no branch
        else continue; // what others have put there
        if (!one.len || (ref.kind == RefKind::Remote && str_eq(one, "HEAD"))) continue;
        ref.name = push_str_copy(arena, one);
        c->refs[c->ref_count++] = ref;
    }
    // One that is here and on the server is one name.
    for (u32 i = 0; i < c->ref_count; ++i) {
        if (c->refs[i].kind != RefKind::Local) continue;
        for (u32 k = 0; k < c->ref_count;) {
            if (c->refs[k].kind != RefKind::Remote || !str_eq(c->refs[k].name, c->refs[i].name)) {
                ++k;
                continue;
            }
            c->refs[i].server = true;
            for (u32 n = k + 1; n < c->ref_count; ++n) c->refs[n - 1] = c->refs[n];
            --c->ref_count;
            if (k < i) --i;
        }
    }
    const auto rank = [](const GraphRef& r) { return r.here ? 0 : r.kind == RefKind::Local ? 1 : r.kind == RefKind::Remote ? 2 : 3; };
    std::stable_sort(c->refs, c->refs + c->ref_count, [&](const GraphRef& a, const GraphRef& b) { return rank(a) < rank(b); });
}

struct Places { // where each hash is
    u32* at = nullptr;
    u32 mask = 0;
};

Places places_of(const Graph& g, Arena* arena) {
    Places p;
    u32 size = 16;
    while (size < g.count * 2) size *= 2;
    p.at = push_array<u32>(arena, size);
    p.mask = size - 1;
    for (u32 i = 0; i < size; ++i) p.at[i] = k_nowhere;
    for (u32 i = 0; i < g.count; ++i) {
        u32 k = static_cast<u32>(hash_str(g.commits[i].hash)) & p.mask;
        while (p.at[k] != k_nowhere) k = (k + 1) & p.mask;
        p.at[k] = i;
    }
    return p;
}

u32 place_of(const Graph& g, const Places& p, Str hash) {
    for (u32 k = static_cast<u32>(hash_str(hash)) & p.mask; p.at[k] != k_nowhere; k = (k + 1) & p.mask)
        if (str_eq(g.commits[p.at[k]].hash, hash)) return p.at[k];
    return k_nowhere;
}

// The merge that both of them are inside of, or none.
u32 both_inside(const Graph& g, u32 a, u32 b) {
    while (a != b) {
        if (a == k_nowhere || b == k_nowhere) return k_nowhere;
        if (a > b) a = g.commits[a].inside; // a merge comes before what is inside it
        else b = g.commits[b].inside;
    }
    return a;
}

void make_lines(Graph* g, Arena* arena) {
    for (u32 i = 0; i < g->count; ++i) g->commits[i].line = k_nowhere;
    g->lines = push_array<GraphLine>(arena, max_of(g->count, 1u));
    u32 until[k_line_colors] = {}; // how far down each color is in use
    const auto follow = [&](u32 tip) {
        const u32 which = g->line_count++;
        GraphLine& l = g->lines[which] = GraphLine{};
        l.tip = l.first = tip;
        for (u32 at = tip; at != k_nowhere;) {
            GraphCommit& c = g->commits[at];
            if (c.line != k_nowhere) {
                l.from = at;
                break;
            }
            c.line = which;
            l.first = at;
            ++l.count;
            at = c.parent_count ? c.parents[0] : k_nowhere;
        }
        const GraphCommit& last = g->commits[tip];
        for (u32 i = 0; i < last.ref_count && !l.name.len; ++i)
            if (last.refs[i].kind != RefKind::Tag) l.name = last.refs[i].name;
        l.alive = l.name.len != 0;
        const u32 end = l.from == k_nowhere ? g->count : l.from;
        if (which) {
            l.color = 1;
            for (u32 k = 2; k < k_line_colors; ++k)
                if (until[k] < until[l.color]) l.color = k;
        }
        until[l.color] = max_of(until[l.color], end);
    };
    for (u32 i = 0; i < g->count; ++i) {
        bool here = false;
        for (u32 k = 0; k < g->commits[i].ref_count; ++k) here |= g->commits[i].refs[k].here;
        if (!here) continue;
        follow(i);
        break;
    }
    for (u32 i = 0; i < g->count; ++i)
        if (g->commits[i].line == k_nowhere) follow(i);
    for (u32 i = 0; i < g->count; ++i) { // the merge that brings a line back is the first one that was made: the last here
        const GraphCommit& c = g->commits[i];
        for (u32 k = 1; k < c.parent_count; ++k) {
            if (c.parents[k] == k_nowhere) continue;
            GraphLine& l = g->lines[g->commits[c.parents[k]].line];
            if (l.tip != c.parents[k] || g->commits[c.parents[k]].line == c.line) continue;
            l.into = i;
            if (!l.name.len) l.name = merged_name(c.subject);
        }
    }
}

} // namespace

void graph_line(Graph* g, Arena* arena, Str line) {
    if (!line.len || line.ptr[0] != 1) return;
    line = push_str_copy(arena, from(line, 1));
    if (g->count == g->room) {
        const u32 room = max_of(g->room * 2, 256u);
        GraphCommit* wider = push_array<GraphCommit>(arena, room);
        for (u32 i = 0; i < g->count; ++i) wider[i] = g->commits[i];
        g->commits = wider;
        g->room = room;
    }
    GraphCommit& c = g->commits[g->count] = GraphCommit{};
    c.hash = field(&line);
    if (!c.hash.len) return;
    Str parents = field(&line);
    c.when = whole(field(&line));
    c.email = field(&line);
    c.author = field(&line);
    const Str refs = field(&line);
    c.claude = says_claude(field(&line)) || str_eq(c.author, "Claude");
    c.subject = line;
    u32 most = parents.len ? 1u : 0u;
    for (usize i = 0; i < parents.len; ++i) most += parents.ptr[i] == ' ';
    c.parent_hashes = push_array<Str>(arena, max_of(most, 1u));
    for (usize at = 0; at < parents.len;) {
        usize n = at;
        while (n < parents.len && parents.ptr[n] != ' ') ++n;
        if (n > at) c.parent_hashes[c.parent_count++] = Str(parents.ptr + at, n - at);
        at = n + 1;
    }
    read_refs(&c, arena, refs);
    ++g->count;
}

void graph_end(Graph* g, Arena* arena) {
    const Places places = places_of(*g, arena);
    for (u32 i = 0; i < g->count; ++i) {
        GraphCommit& c = g->commits[i];
        c.parents = push_array<u32>(arena, max_of(c.parent_count, 1u));
        for (u32 k = 0; k < c.parent_count; ++k) {
            const u32 at = place_of(*g, places, c.parent_hashes[k]);
            c.parents[k] = at != k_nowhere && at > i ? at : k_nowhere;
        }
        for (u32 k = 0; k < c.ref_count; ++k) {
            c.sent |= c.refs[k].server;
            g->server |= c.refs[k].server;
        }
    }
    for (u32 i = 0; i < g->count; ++i) // a commit is always before those it comes from
        for (u32 k = 0; k < g->commits[i].parent_count; ++k)
            if (g->commits[i].sent && g->commits[i].parents[k] != k_nowhere) g->commits[g->commits[i].parents[k]].sent = true;
    make_lines(g, arena);
    // What is inside a merge is what only that one leads to. One pass: when a commit is reached, all that comes from it has been.
    Scratch scratch(arena);
    bool* const told = push_array<bool>(scratch.arena, max_of(g->count, 1u)); // somebody comes from it
    for (u32 i = 0; i < g->count; ++i) {
        GraphCommit& c = g->commits[i];
        if (!told[i]) c.inside = k_nowhere;
        for (u32 k = 0; k < c.ref_count; ++k) // one is there: it is not only a thing of the past
            if (c.refs[k].here) c.inside = k_nowhere;
        for (u32 k = 0; k < c.parent_count; ++k) {
            const u32 p = c.parents[k];
            if (p == k_nowhere) continue;
            const u32 says = k ? i : c.inside;
            g->commits[p].inside = told[p] ? both_inside(*g, g->commits[p].inside, says) : says;
            told[p] = true;
        }
    }
    g->counting = g->count ? g->count - 1 : 0;
    for (u32 i = g->count; i-- > 0;)
        if (const u32 in = g->commits[i].inside; in != k_nowhere) g->commits[in].holds += 1 + g->commits[i].holds;
}

void graph_size_line(Graph* g, Str line) {
    if (line.len && line.ptr[0] == 1) {
        const Str hash = from(line, 1);
        // The same commits in the same order, but for what has been made in between.
        for (u32 n = 0; n < g->count; ++n) {
            const u32 at = (g->counting + 1 + n) % g->count;
            if (!str_eq(g->commits[at].hash, hash)) continue;
            g->counting = at;
            g->commits[at].counted = true;
            return;
        }
        g->counting = k_nowhere - 1;
        return;
    }
    if (g->counting >= g->count) return;
    GraphCommit& c = g->commits[g->counting]; // " 3 files changed, 10 insertions(+), 2 deletions(-)"
    bool first = true;
    for (usize at = 0; at < line.len;) {
        if (line.ptr[at] < '0' || line.ptr[at] > '9') {
            ++at;
            continue;
        }
        const u32 n = static_cast<u32>(whole(from(line, at)));
        usize end = at;
        while (end < line.len && line.ptr[end] != ',') ++end;
        if (first) c.files = n;
        else if (end >= 3 && line.ptr[end - 2] == '+') c.added = n;
        else c.removed = n;
        first = false;
        at = end + 1;
    }
}

u32 graph_carry(const Graph& before, Graph* g, Arena* scratch) {
    u32 left = 0;
    const Places places = places_of(before, scratch);
    for (u32 i = 0; i < g->count; ++i) {
        GraphCommit& c = g->commits[i];
        const u32 at = c.counted ? k_nowhere : place_of(before, places, c.hash);
        if (at != k_nowhere && before.commits[at].counted) {
            const GraphCommit& was = before.commits[at];
            c.counted = true;
            c.files = was.files;
            c.added = was.added;
            c.removed = was.removed;
        }
        left += !c.counted;
    }
    return left;
}

void graph_sizes_end(Graph* g) {
    for (u32 i = 0; i < g->count; ++i)
        if (g->commits[i].parent_count > 1) g->commits[i].files = g->commits[i].added = g->commits[i].removed = 0;
    for (u32 i = g->count; i-- > 0;) {
        const GraphCommit& c = g->commits[i];
        if (c.inside == k_nowhere) continue;
        GraphCommit& in = g->commits[c.inside];
        in.files += c.files;
        in.added += c.added;
        in.removed += c.removed;
    }
}

u32 graph_find(const Graph& g, Str hash) {
    for (u32 i = 0; i < g.count && hash.len >= 7; ++i)
        if (begins(g.commits[i].hash, hash)) return i;
    return k_nowhere;
}

Str merged_name(Str subject) {
    if (!begins(subject, "Merge ")) return {};
    for (usize i = 6; i < subject.len; ++i) { // 'x', 'server/x'
        if (subject.ptr[i] != '\'') continue;
        usize end = i + 1;
        while (end < subject.len && subject.ptr[end] != '\'') ++end;
        Str name(subject.ptr + i + 1, end - i - 1);
        if (begins(subject, "Merge remote-tracking ") || begins(name, "origin/")) {
            usize slash = 0;
            while (slash < name.len && name.ptr[slash] != '/') ++slash;
            if (slash < name.len) name = from(name, slash + 1);
        }
        return name;
    }
    constexpr Str k_from = " from ";
    for (usize i = 0; begins(subject, "Merge pull request ") && i + k_from.len < subject.len; ++i) {
        if (!begins(from(subject, i), k_from)) continue;
        const Str whose = from(subject, i + k_from.len);
        usize slash = 0;
        while (slash < whose.len && whose.ptr[slash] != '/') ++slash;
        return slash < whose.len ? from(whose, slash + 1) : whose;
    }
    return {};
}

bool graph_seen(const Graph& g, const GraphView& view, u32 commit) {
    for (u32 in = g.commits[commit].inside; in != k_nowhere; in = g.commits[in].inside) {
        bool open = false;
        for (u32 i = 0; i < view.open_count && !open; ++i) open = view.open[i] == in;
        if (!open) return false;
    }
    return true;
}

void graph_rows(const Graph& g, const GraphView& view, Arena* arena, GraphRows* out) {
    *out = GraphRows{};
    Scratch scratch(arena);
    u32 edges = view.work_count;
    for (u32 i = 0; i < g.count; ++i) edges += g.commits[i].parent_count;
    out->rows = push_array<GraphRow>(arena, view.work_count + g.count * 2 + 1);
    out->edges = push_array<GraphEdge>(arena, max_of(edges, 1u));
    u32* const row_of = push_array<u32>(scratch.arena, max_of(g.count, 1u));
    bool* const seen = push_array<bool>(scratch.arena, max_of(g.count, 1u));
    bool* const opened = push_array<bool>(scratch.arena, max_of(g.count, 1u));
    for (u32 i = 0; i < view.open_count; ++i)
        if (view.open[i] < g.count) opened[view.open[i]] = true;
    for (u32 i = 0; i < g.count; ++i) { // a merge comes before what is inside it
        const u32 in = g.commits[i].inside;
        seen[i] = in == k_nowhere || (seen[in] && opened[in]);
        row_of[i] = k_nowhere;
    }
    // Who each lane is waiting for. The first is of the line one is on, from the top.
    struct Lane {
        u32 waits = k_nowhere;
        bool taken = false;
        u32 line = 0;
    };
    const u32 room = g.count + view.work_count + 2;
    Lane* const lanes = push_array<Lane>(scratch.arena, room);
    u32 used = 0;
    const auto free_lane = [&](u32 least) {
        u32 at = least;
        while (at < room - 1 && lanes[at].taken) ++at;
        used = max_of(used, at + 1);
        return at;
    };
    const u32 here = g.line_count ? g.lines[0].tip : k_nowhere;
    lanes[0] = {here, here != k_nowhere, 0};
    used = here != k_nowhere ? 1 : 0;
    f32 y = 0;
    for (u32 i = 0; i < view.work_count; ++i) { // the last one is over the commit, the others beside it
        const u32 left = view.work_count - 1 - i;
        GraphRow& row = out->rows[out->count];
        row = {RowKind::Work, i, 0, left, y};
        out->edges[out->edge_count++] = {out->count++, here, left, 0, true};
        used = max_of(used, left + 1);
        y += k_graph_row;
    }
    // (Beside the first one they are over by the row of the commit they start from: see below.)
    for (u32 i = 1; i < view.work_count; ++i) lanes[i] = {here, true, k_nowhere};
    i32 day = 0;
    for (u32 i = 0; i < g.count; ++i) {
        if (!seen[i]) continue;
        const GraphCommit& c = g.commits[i];
        const i32 date = view.date_of ? view.date_of(c.when) : 0;
        if (date && date != day && (!day || date < day)) { // (what comes from another branch may be of a day after: it goes with this one)
            out->rows[out->count++] = {RowKind::Day, i, date, 0, y};
            day = date;
            y += k_graph_day;
        }
        u32 lane = k_nowhere;
        if (c.line == 0 && lanes[0].waits == i) lane = 0;
        for (u32 k = 0; k < used; ++k) {
            if (!lanes[k].taken || lanes[k].waits != i) continue;
            if (lane == k_nowhere) lane = k;
            lanes[k] = {};
        }
        if (lane == k_nowhere) lane = free_lane(1);
        const u32 row = row_of[i] = out->count++;
        out->rows[row] = {RowKind::Commit, i, 0, lane, y};
        y += k_graph_row;
        for (u32 k = 0; k < c.parent_count; ++k) {
            const u32 p = c.parents[k];
            if (p == k_nowhere ? k > 0 : !seen[p]) continue;
            u32 along = lane;
            if (k) {
                along = k_nowhere;
                for (u32 n = 0; n < used && along == k_nowhere; ++n)
                    if (lanes[n].taken && lanes[n].waits == p && lanes[n].line == g.commits[p].line) along = n; // it is there already
                if (along == k_nowhere) along = free_lane(1);
            }
            lanes[along] = {p, true, k ? g.commits[p].line : c.line};
            out->edges[out->edge_count++] = {row, p, along, k ? g.commits[p].line : c.line, false};
        }
    }
    for (u32 i = 0; i < out->edge_count; ++i) {
        GraphEdge& e = out->edges[i];
        e.to = e.to == k_nowhere ? k_nowhere : row_of[e.to];
    }
    out->lanes = used;
    out->height = y;
}

void graph_pace(const Graph& g, i32 (*date_of)(i64 when), DayPace* days, u32 count) {
    if (!count) return;
    const i32 first = min_of(days[0].date, days[count - 1].date);
    for (u32 i = 0; i < g.count; ++i) {
        const GraphCommit& c = g.commits[i];
        const i32 date = date_of(c.when);
        if (date < first) continue;
        for (u32 d = 0; d < count; ++d) {
            if (days[d].date != date) continue;
            ++days[d].commits;
            if (c.parent_count < 2) { // a merge has the lines of what is inside it
                days[d].added += c.added;
                days[d].removed += c.removed;
            }
            break;
        }
    }
}

void graph_map(const Graph& g, u32 most, i32 (*date_of)(i64 when), Arena* arena, GraphMap* out) {
    *out = GraphMap{};
    const u32 count = min_of(g.count, most);
    out->x = push_array<f32>(arena, max_of(g.count, 1u));
    for (u32 i = 0; i < g.count; ++i) out->x[i] = -1;
    if (!count) return;
    // One step for each commit, in time: the days are as wide as what was done in them.
    f32 x = k_map_edge;
    out->days = push_array<MapDay>(arena, count + 1);
    for (u32 i = count; i-- > 0;) {
        const i32 date = date_of(g.commits[i].when);
        if (!out->day_count || date > out->days[out->day_count - 1].date) {
            if (out->day_count) out->days[out->day_count - 1].to = x - k_map_step * 0.5f;
            out->days[out->day_count++] = {date, out->day_count ? x - k_map_step * 0.5f : 0, 0};
        }
        out->x[i] = x;
        x += k_map_step;
    }
    out->width = x;
    out->days[out->day_count - 1].to = x;
    out->lines = push_array<MapLine>(arena, max_of(g.line_count, 1u));
    // Each line takes the level nearest to the middle that is free as far as it goes, above and below in turn.
    constexpr u32 k_levels = 24;
    Scratch scratch(arena);
    f32* const from_x = push_array<f32>(scratch.arena, k_levels * 2 + 1); // the leftmost place that is taken so far, each level
    for (u32 i = 0; i <= k_levels * 2; ++i) from_x[i] = 1e9f;
    for (u32 i = 0; i < g.line_count; ++i) { // the last made first: from right to left
        const GraphLine& l = g.lines[i];
        if (l.tip >= count) continue;
        MapLine m;
        m.line = i;
        m.last = out->x[l.tip];
        u32 at = l.tip;
        while (at != l.first && g.commits[at].parent_count && g.commits[at].parents[0] < count) at = g.commits[at].parents[0];
        m.first = out->x[at];
        m.leaves = l.from != k_nowhere && l.from < count ? out->x[l.from] : i ? 0 : m.first;
        m.back = l.into != k_nowhere && l.into < count ? out->x[l.into] : 0;
        if (i) {
            const f32 name = min_of(static_cast<f32>(l.name.len) * 7.5f, 190.0f); // over it, or after it if nothing has brought it back
            const f32 right = m.back > 0 ? max_of(m.back, m.first + name) : m.last + 24 + name;
            m.level = 0;
            for (u32 n = 1; n <= k_levels && !m.level; ++n)
                for (const i32 side : {-1, 1}) {
                    const i32 level = side * static_cast<i32>(n);
                    f32& taken = from_x[static_cast<i32>(k_levels) + level];
                    if (right + 12 > taken) continue;
                    m.level = level;
                    taken = m.leaves;
                    break;
                }
            if (!m.level) continue; // there is no room for all of them
            out->above = max_of(out->above, -m.level);
            out->below = max_of(out->below, m.level);
        }
        out->lines[out->line_count++] = m;
    }
}

} // namespace orbit
