#include "past_page.h"

#include "clock.h"
#include "commit.h"
#include "days.h"
#include "disk.h"
#include "git_hands.h"
#include "git_signs.h"
#include "map_page.h"
#include "past.h"

#include <cmath>

namespace orbit {
namespace {

constexpr f32 k_left = 30;      // of the first lane, in the middle of it
constexpr f32 k_lane = 25;      // from one to the next, where there is room
constexpr f32 k_node = 9.5f;    // half of a commit
constexpr u32 k_pace_days = 60;
constexpr f32 k_pace_tall = 46;
constexpr f32 k_with_hash = 760, k_with_files = 660, k_with_lines = 500; // the page is this wide: else they are not there

struct Page { // of the repository in view
    char folder[600] = "";
    Arena arena;
    GraphRows rows;
    u64 made_of = 0;
    u32* open = nullptr; // merges, in the order of the commits
    u32 open_count = 0;
    u32 branches = 0;    // how many names there are

    GraphWork works[k_most_in_repo + 1];
    u32 work_count = 0;
    u32 whose = 0;

    DayPace pace[k_pace_days];
    u64 pace_of = 0;

    u64 at = 0;          // the row the keyboard is on
    u32 hot = k_nowhere; // the line under the pointer
    bool over = false;   // it still is
    u64 unfolds = 0;     // the merge that was opened just now...
    f32 unfolds_from = 0;

    bool map = false;    // of the branches, in place of the list
    char asks_of[44] = ""; // the commit a dialog is about
    char written[400] = ""; // in it
    bool searching = false, opens = false;
    char words[120] = "";
    u64 found_of = 0;
    u32* found = nullptr; // commits with those words
    u32 found_count = 0, found_at = 0;
    bool found_goes = false; // the one found is to be in view
    Arena found_arena;
};
Page g;

// ---- what there is to show -------------------------------------------------------------------------------------

void find_works(const Model& m, const Repo& r) {
    const u32 whose = whose_update(m, r);
    if (!whose || whose == g.whose) return;
    g.whose = whose;
    g.work_count = 0;
    const GitNews& news = files_news(r.files);
    for (u32 i = 0; i < news.count; ++i) {
        const i32 chat = whose_file(m, r, news.files[i].path);
        const u32 of = chat < 0 ? k_nowhere : static_cast<u32>(chat); // those of nobody are the last
        u32 at = 0;
        while (at < g.work_count && g.works[at].chat < of) ++at;
        if (at == g.work_count || g.works[at].chat != of) {
            if (g.work_count == CELERE_ARRAY_COUNT(g.works)) continue;
            for (u32 k = g.work_count++; k > at; --k) g.works[k] = g.works[k - 1];
            g.works[at] = {of};
        }
        ++g.works[at].files;
        g.works[at].added += news.files[i].added;
        g.works[at].removed += news.files[i].removed;
    }
}

u32 names_in(const Past* past) {
    u32 count = 0, names = 0;
    const Branch* branches = past_branches(past, &count);
    for (u32 i = 0; i < count; ++i) {
        bool there = false;
        for (u32 k = 0; k < i && !there; ++k) there = str_eq(branches[k].name, branches[i].name);
        names += !there;
    }
    return names;
}

void make(const Model& m, const Repo& r, const Graph& graph) {
    if (!str_eq(g.folder, r.folder)) {
        const Arena arena = g.arena, found = g.found_arena;
        g = Page{};
        g.arena = arena;
        g.found_arena = found;
        format(g.folder, sizeof(g.folder), "%s", r.folder);
    }
    find_works(m, r);
    u64 of = hash_bytes(g.works, sizeof(GraphWork) * g.work_count);
    const u32 now[] = {past_made(r.past), past_opened(r.past), static_cast<u32>(today()), g.work_count};
    of = hash_bytes(now, sizeof(now), of);
    if (of == g.made_of) return;
    if (!g.arena.base) g.arena = arena_create(CELERE_MB(64));
    arena_reset(&g.arena);
    g.made_of = of;
    g.open = push_array<u32>(&g.arena, max_of(graph.count, 1u));
    g.open_count = 0;
    for (u32 i = 0; i < graph.count; ++i)
        if (graph.commits[i].holds && past_is_open(r.past, graph.commits[i].hash)) g.open[g.open_count++] = i;
    g.rows = GraphRows{};
    graph_rows(graph, {g.works, g.work_count, g.open, g.open_count, date_of}, &g.arena, &g.rows);
    g.branches = names_in(r.past);
}

bool is_open(u32 commit) {
    for (u32 i = 0; i < g.open_count; ++i)
        if (g.open[i] == commit) return true;
    return false;
}

void find_pace(const Repo& r, const Graph& graph) {
    const u32 now[] = {past_made(r.past), past_counted(r.past), static_cast<u32>(today())};
    const u64 of = hash_bytes(now, sizeof(now), hash_str(r.folder));
    if (of == g.pace_of) return;
    g.pace_of = of;
    i32 date = today();
    for (u32 i = k_pace_days; i-- > 0; date = day_before(date)) g.pace[i] = {date};
    graph_pace(graph, date_of, g.pace, k_pace_days);
}

// ---- looking for one -------------------------------------------------------------------------------------------

bool has_words(Str text, Str words) {
    for (usize at = 0; at + words.len <= text.len; ++at) {
        usize n = 0;
        while (n < words.len && lower(text.ptr[at + n]) == lower(words.ptr[n])) ++n;
        if (n == words.len) return true;
    }
    return false;
}

bool is_found(const Graph& graph, u32 commit) {
    const GraphCommit& c = graph.commits[commit];
    const Str words = g.words;
    if (has_words(c.subject, words) || has_words(c.author, words)) return true;
    if (words.len >= 4 && c.hash.len >= words.len && has_words(Str(c.hash.ptr, words.len), words)) return true;
    for (u32 i = 0; i < c.ref_count; ++i)
        if (has_words(c.refs[i].name, words)) return true;
    return c.parent_count > 1 && has_words(merged_name(c.subject), words);
}

void find_words(const Repo& r, const Graph& graph) {
    const u32 made = past_made(r.past);
    const u64 of = hash_str(g.words, hash_bytes(&made, sizeof(made)));
    if (of == g.found_of) return;
    g.found_of = of;
    if (!g.found_arena.base) g.found_arena = arena_create(CELERE_MB(1));
    arena_reset(&g.found_arena);
    g.found = push_array<u32>(&g.found_arena, max_of(graph.count, 1u));
    g.found_count = g.found_at = 0;
    for (u32 i = 0; i < graph.count && g.words[0]; ++i)
        if (is_found(graph, i)) g.found[g.found_count++] = i;
}

// ---- the drawing -----------------------------------------------------------------------------------------------

struct Drawing {
    const Graph* graph;
    const f32* tops; // of the rows from `first` to `last`, as they are now: they may be on their way
    u32 first, last;
    f32 from, left, lane; // logical pixels
    ui::Color colors[k_line_colors];
    ui::Color ground;
    f32 fade; // of the lines that are not the one under the pointer

    f32 middle(u32 row) const {
        const GraphRow& r = g.rows.rows[row];
        return (row >= first && row < last ? tops[row - first] : r.top) - from + (r.kind == RowKind::Day ? k_graph_day : k_graph_row) * 0.5f;
    }
    ui::Color color(u32 line) const {
        const ui::Color c = colors[graph->lines[line].color];
        return line == g.hot ? c : gfx::mix(c, ground, fade);
    }
};

struct Stroke { // of one line, on whole pixels
    gfx::DrawList* list;
    ui::Color color;
    f32 wide;

    f32 snap(f32 v) const { return static_cast<f32>(static_cast<i32>(v - wide * 0.5f + 0.5f)) + wide * 0.5f; }
    void down(f32 x, f32 y0, f32 y1) const {
        if (y1 > y0) gfx::draw_rect(list, ui::Rect{x - wide * 0.5f, y0, x + wide * 0.5f, y1}, color);
    }
    void across(f32 x0, f32 x1, f32 y) const {
        if (x0 != x1) gfx::draw_rect(list, ui::Rect{min_of(x0, x1), y - wide * 0.5f, max_of(x0, x1), y + wide * 0.5f}, color);
    }
    void corner(f32 x, f32 y, f32 r, f32 right, f32 below) const { // a quarter of a ring around x, y
        const f32 out = r + wide * 0.5f;
        gfx::draw_push_clip(list, ui::Rect{right > 0 ? x : x - out, below > 0 ? y : y - out, right > 0 ? x + out : x, below > 0 ? y + out : y});
        gfx::Quad* q = gfx::draw_quad(list);
        q->rect = ui::Rect{x - out, y - out, x + out, y + out};
        q->border = wide;
        q->border_color = color;
        for (f32& radius : q->radii) radius = out;
        gfx::draw_pop_clip(list);
    }
};

void paint_dots(gfx::DrawList* list, f32 x0, f32 y0, f32 lane, f32 y1, f32 x1, f32 r, f32 k, ui::Color color, f32 top, f32 bottom) {
    f32 way[2 + 6 + 6 + 2][2];
    u32 n = 0;
    const auto add = [&](f32 x, f32 y) {
        way[n][0] = x;
        way[n++][1] = y;
    };
    add(x0, y0);
    if (lane != x0) // (a chat is always on the lane of its own line, but for the last one that finds no room)
        for (u32 i = 0; i <= 5; ++i) add(lane - (lane > x0 ? r : -r) * (1 - std::sin(static_cast<f32>(i) * 0.314159f)), y0 + r * (1 - std::cos(static_cast<f32>(i) * 0.314159f)));
    if (x1 != lane)
        for (u32 i = 0; i <= 5; ++i) add(lane + (x1 > lane ? r : -r) * (1 - std::cos(static_cast<f32>(i) * 0.314159f)), y1 - r * (1 - std::sin(static_cast<f32>(i) * 0.314159f)));
    add(x1, y1);
    const f32 step = 6 * k, dot = 2.4f * k;
    f32 along = 0;
    for (u32 i = 0; i + 1 < n; ++i) {
        const f32 dx = way[i + 1][0] - way[i][0], dy = way[i + 1][1] - way[i][1], length = std::sqrt(dx * dx + dy * dy);
        if (length <= 0) continue;
        for (; along < length; along += step) {
            const f32 x = way[i][0] + dx * along / length, y = way[i][1] + dy * along / length;
            if (y < top || y > bottom) continue;
            gfx::draw_rect(list, ui::Rect{x - dot * 0.5f, y - dot * 0.5f, x + dot * 0.5f, y + dot * 0.5f}, color, dot * 0.5f);
        }
        along -= length;
    }
}

void paint_graph(void* user, gfx::DrawList* list, ui::Rect r) {
    const Drawing& d = *static_cast<const Drawing*>(user);
    const f32 k = ui::scale(), wide = max_of(1.0f, static_cast<f32>(static_cast<i32>(2 * k + 0.5f)));
    const Stroke whole{list, {}, wide};
    const auto x_of = [&](u32 lane) { return whole.snap(r.x0 + (d.left + d.lane * static_cast<f32>(min_of(lane, k_most_lanes - 1))) * k); };
    const auto y_of = [&](u32 row) { return whole.snap(r.y0 + d.middle(row) * k); };
    for (u32 i = 0; i < g.rows.edge_count; ++i) {
        const GraphEdge& e = g.rows.edges[i];
        if (e.from >= d.last) break;
        if (e.to != k_nowhere && e.to < d.first) continue;
        const GraphRow& from = g.rows.rows[e.from];
        const f32 x0 = x_of(from.lane), y0 = y_of(e.from), lane = x_of(e.lane);
        const f32 x1 = e.to == k_nowhere ? lane : x_of(g.rows.rows[e.to].lane), y1 = e.to == k_nowhere ? r.y1 + 20 * k : y_of(e.to);
        const f32 round = min_of(9 * k, max_of((y1 - y0) * 0.5f, 0.0f));
        const Stroke s{list, d.color(e.line), wide};
        if (e.work) {
            paint_dots(list, x0, y0, lane, y1, x1, round, k, s.color, r.y0 - 10 * k, r.y1 + 10 * k);
            continue;
        }
        f32 top = y0, bottom = y1;
        if (lane != x0) {
            const f32 way = lane > x0 ? 1.0f : -1.0f, turn = min_of(round, std::fabs(lane - x0));
            s.across(x0, lane - way * turn, y0);
            s.corner(lane - way * turn, y0 + turn, turn, way, -1);
            top = y0 + turn;
        }
        if (x1 != lane) {
            const f32 way = x1 > lane ? 1.0f : -1.0f, turn = min_of(round, std::fabs(x1 - lane));
            s.corner(lane + way * turn, y1 - turn, turn, -way, 1);
            s.across(lane + way * turn, x1, y1);
            bottom = y1 - turn;
        }
        s.down(lane, top, bottom);
    }
    const f32 node = min_of(k_node, d.lane * 0.42f) * k;
    for (u32 i = d.first; i < d.last; ++i) {
        const GraphRow& row = g.rows.rows[i];
        if (row.kind == RowKind::Day) continue;
        const f32 x = x_of(row.lane), y = y_of(i);
        if (row.kind == RowKind::Work) { // not there yet: a ring of points
            const ui::Color color = d.color(0);
            const f32 out = min_of(6.0f, node / k) * k;
            gfx::draw_rect(list, ui::Rect{x - out, y - out, x + out, y + out}, d.ground, out);
            for (u32 n = 0; n < 9; ++n) {
                const f32 a = static_cast<f32>(n) * 6.283185f / 9.0f, dot = 1.15f * k, cx = x + out * std::sin(a), cy = y - out * std::cos(a);
                gfx::draw_rect(list, ui::Rect{cx - dot, cy - dot, cx + dot, cy + dot}, color, dot);
            }
            continue;
        }
        const GraphCommit& c = d.graph->commits[row.at];
        const ui::Color color = d.color(c.line);
        if (c.parent_count > 1) {
            if (c.holds && !is_open(row.at) && c.parents[1] != k_nowhere) { // what is inside it, seen from the side
                const Stroke s{list, d.color(d.graph->commits[c.parents[1]].line), wide};
                s.corner(x, y, node, 1, -1);
                s.corner(x, y, node, 1, 1);
            }
            const f32 half = min_of(4.5f * k, node);
            gfx::draw_rect(list, ui::Rect{x - half, y - half, x + half, y + half}, color, half);
            if (d.graph->server && !c.sent) gfx::draw_rect(list, ui::Rect{x - half + wide, y - half + wide, x + half - wide, y + half - wide}, d.ground, half);
            continue;
        }
        paint_who(list, x, y, node, who_made(c), color, d.ground, c.sent || !d.graph->server);
    }
}

struct Band {
    f32 from, to;
    ui::Color color;
};

void paint_band(void* user, gfx::DrawList* list, ui::Rect r) { // of the color of its branch, from the commit to its words
    const Band& b = *static_cast<const Band*>(user);
    const f32 k = ui::scale(), half = static_cast<f32>(static_cast<i32>(12 * k)), y = static_cast<f32>(static_cast<i32>((r.y0 + r.y1) * 0.5f));
    gfx::Quad* q = gfx::draw_quad(list);
    q->rect = ui::Rect{r.x0 + b.from * k, y - half, min_of(r.x0 + b.to * k, r.x1), y + half};
    q->color[0] = q->color[2] = b.color;
    q->color[1] = q->color[3] = gfx::fade(b.color, 0);
}

// ---- the rows --------------------------------------------------------------------------------------------------

struct Place { // how the page is laid out: the same for all of its rows
    f32 width = 0, words = 0, left = 0, lane = 0;
    bool list_focused = false;
    f32 fade = 0; // see Drawing
};

u64 row_key(const Graph& graph, const GraphRow& row) {
    if (row.kind == RowKind::Commit) return hash_str(graph.commits[row.at].hash);
    const u32 of[] = {static_cast<u32>(row.kind), row.kind == RowKind::Day ? static_cast<u32>(row.date) : g.works[row.at].chat};
    return hash_bytes(of, sizeof(of));
}

ui::Style row_style(f32 top, f32 tall) {
    ui::Style row;
    row.floating = true;
    row.offset_y = top;
    row.dir = ui::Dir::Row;
    row.w = ui::pct(100);
    row.h = ui::px(tall);
    row.cross = ui::Align::Baseline;
    return row;
}

void column(f32 wide, Str words, bool mono, f32 faint) {
    const ui::Theme& t = ui::theme();
    ui::Style place;
    place.dir = ui::Dir::Row;
    place.w = ui::px(wide);
    place.main = ui::Align::End;
    place.cross = ui::Align::Baseline;
    ui::begin(place, 0, "column");
    ui::TextStyle s = ui::status_style();
    if (mono) {
        s.font = t.font_mono;
        s.size = 11;
    }
    s.color = gfx::fade(mono ? gfx::mix(t.text_muted, t.well, 0.25f) : t.text_muted, faint);
    ui::text(words, s);
    ui::end();
}

void lines_column(u32 added, u32 removed, f32 faint) {
    ui::Style place;
    place.dir = ui::Dir::Row;
    place.w = ui::px(86);
    place.gap = 6;
    place.main = ui::Align::End;
    place.cross = ui::Align::Baseline;
    ui::begin(place, 0, "lines");
    ui::TextStyle number;
    number.font = ui::theme().font_mono;
    number.size = 11;
    number.color = gfx::fade(added_color(), faint);
    if (added) ui::textf(number, "+%u", added);
    number.color = gfx::fade(removed_color(), faint);
    if (removed) ui::textf(number, "\xE2\x88\x92%u", removed);
    ui::end();
}

void choose(Repo* r, const GraphCommit& c) {
    files_show_commit(r->files, c.hash);
    g.at = hash_str(c.hash);
}

void fold(Repo* r, const GraphCommit& c, bool open, f32 top) {
    past_open_merge(r->past, c.hash, open);
    if (open) {
        g.unfolds = hash_str(c.hash);
        g.unfolds_from = top;
    }
    app::request_frame();
}

void plates(Repo* r, const Graph& graph, const GraphCommit& c, f32 room, f32 faint) {
    const ui::Color color = branch_color(r->color, graph.lines[c.line].color);
    const Str branch = files_news(r->files).branch;
    const u32 most = room < 260 ? 1 : room < 420 ? 2 : 3;
    u32 shown = 0;
    char others[600];
    usize n = 0;
    others[0] = 0;
    for (u32 pass = 0; pass < 3; ++pass) // first the branches that are here, then those of the server, then the versions
        for (u32 i = 0; i < c.ref_count; ++i) {
            const GraphRef& ref = c.refs[i];
            if (static_cast<u32>(ref.kind) != pass || str_eq(ref.name, "HEAD")) continue;
            if (shown == most) {
                format_append(others, &n, "%s%s", n ? "\n" : "", ref.name);
                continue;
            }
            ++shown;
            if (ref.kind == RefKind::Tag) tag_plate(ref.name, faint);
            else branch_plate(ref.kind == RefKind::Remote && str_eq(ref.name, branch) ? past_server(r->past) : ref.name, color, ref.server, faint);
        }
    if (!n) return;
    ui::Style more;
    ui::begin(more, ui::make_id("more"), "more");
    ui::text("\xE2\x80\xA6", ui::status_style());
    ui::end();
    ui::tooltip(ui::frame_str(others));
}

const char* g_asked = nullptr; // the dialog to be opened: from the scope of the page, and not of a row

void tell_chat(Model* m, const Repo& r, const GraphCommit& c) { // which commit: what to do with it is for the user to say
    if (!r.count) return;
    Chat& chat = m->chats[r.chats[r.current]];
    if (!chat.terminal || chat.ended) return;
    char text[300];
    format(text, sizeof(text), "commit %s (%s) ", Str(c.hash.ptr, min_of<usize>(c.hash.len, 8)), c.subject);
    term::terminal_paste(chat.terminal, text);
}

void commit_menu(Model* m, Repo* r, const Graph& graph, const GraphCommit& c) {
    if (!ui::begin_context_menu("commit_menu")) return;
    const bool free = hands_free(), last = str_eq(files_news(r->files).last, c.hash), ours = !graph.server || !c.sent;
    if (last && ours) {
        if (ui::menu_item(ui::Icon::Undo, "&Undo commit", {}, {.enabled = free && c.parent_count == 1})) hand_undo(*r, c);
        if (ui::menu_item(ui::Icon::Edit, "&Amend: cambia il messaggio", {}, {.enabled = free && c.subject.len < sizeof(g.written)})) {
            g_asked = "amend";
            format(g.asks_of, sizeof(g.asks_of), "%s", c.hash);
            format(g.written, sizeof(g.written), "%s", c.subject);
        }
    } else if (ui::menu_item(ui::Icon::Undo, "&Revert", {}, {.enabled = free && c.parent_count})) hand_revert(*m, *r, c);
    if (ui::menu_item(ui::Icon::Branch, "Nuovo &branch da qui", {}, {.enabled = free})) {
        g_asked = "branch";
        format(g.asks_of, sizeof(g.asks_of), "%s", c.hash);
        g.written[0] = 0;
    }
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Copy, "&Copia l'hash")) ui::clipboard_set(c.hash);
    const bool there = r->count && m->chats[r->chats[r->current]].terminal;
    if (ui::menu_item(ui::Icon::ArrowRight, "&Manda alla chat", {}, {.enabled = there})) tell_chat(m, *r, c);
    ui::end_menu();
}

void dialogs(const Model& m, const Repo& r, const Graph& graph) {
    const u32 at = graph_find(graph, g.asks_of);
    if (g_asked) {
        ui::open_dialog(g_asked);
        g_asked = nullptr;
        g.opens = true;
    }
    const auto field = [&](Str name, Str hint) {
        const u64 id = ui::make_id("##written");
        if (g.opens) {
            g.opens = false;
            ui::set_focus(id, true);
        }
        ui::text_field("##written", g.written, sizeof(g.written), hint);
        ui::access_describe(AccessRole::Edit, name, Str(g.written));
        return ui::field_ended() == Key::Enter;
    };
    if (ui::begin_dialog("amend", "Amend: cambia il messaggio", 460)) {
        const bool enter = field("Messaggio", "Che cosa fa questo commit");
        ui::begin_row({.w = ui::grow(), .pad = ui::Edges{0, 8, 0, 0}, .gap = 8, .main = ui::Align::End});
        if (ui::button("Annulla")) ui::close_dialog();
        Str rest; // what is under the first line stays
        const bool ready = past_message_rest(r.past, g.asks_of, &rest) && g.written[0] && at != k_nowhere;
        if (ui::button("Amend", ui::ButtonKind::Primary, ready) || (enter && ready)) {
            char message[9000];
            format(message, sizeof(message), "%s\n%s%s%s", g.written, rest.len ? "\n" : "", rest, rest.len ? "\n" : "");
            hand_reword(m, r, graph.commits[at], message);
            ui::close_dialog();
        }
        ui::end();
        ui::end_dialog();
    }
    if (ui::begin_dialog("branch", "Nuovo branch da qui", 380)) {
        const bool enter = field("Nome del branch", "Il nome, senza spazi"), ok = branch_name_ok(g.written);
        if (g.written[0] && !ok) {
            ui::TextStyle bad = ui::status_style();
            bad.color = ui::theme().error;
            ui::text("git non accetta questo nome", bad);
        }
        ui::begin_row({.w = ui::grow(), .pad = ui::Edges{0, 8, 0, 0}, .gap = 8, .main = ui::Align::End});
        if (ui::button("Annulla")) ui::close_dialog();
        if (ui::button("Crea", ui::ButtonKind::Primary, ok) || (enter && ok)) {
            hand_branch(r, g.written, g.asks_of);
            ui::close_dialog();
        }
        ui::end();
        ui::end_dialog();
    }
}

void commit_row(Model* m, Repo* r, const Graph& graph, const GraphRow& at, f32 top, const Place& place) {
    const ui::Theme& t = ui::theme();
    const GraphCommit& c = graph.commits[at.at];
    const u64 id = ui::make_id("row");
    const ui::Signal s = ui::interact(id);
    if (s.hovered && graph.line_count > 1) g.hot = c.line;
    const bool folds = c.holds && c.parents[1] != k_nowhere, open = folds && is_open(at.at);
    const GraphLine& line = folds ? graph.lines[graph.commits[c.parents[1]].line] : graph.lines[c.line];
    const ui::Color color = branch_color(r->color, line.color);
    const bool chosen = str_eq(files_commit(r->files), c.hash);
    const f32 away = place.fade > 0 && c.line != g.hot ? place.fade : 0.0f;
    const f32 seen = g.searching && g.words[0] && !is_found(graph, at.at) ? 0.32f : 1.0f, faint = min_of(1.0f - 0.68f * away, seen);

    ui::Style row = row_style(top, k_graph_row);
    row.gap = 9;
    row.pad = ui::Edges{place.words, 0, 16, 0};
    row.bg = chosen ? gfx::mix(t.well, repo_color(r->color), 0.2f) : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 0.6f : 0.0f, 30.0f));
    if (chosen && place.list_focused) row.ring = ui::Ring::Inside;
    ui::begin(row, id, "commit");
    char when[40], spoken[700];
    const os::DateTime made = os::local_time(c.when);
    format(when, sizeof(when), "%02d:%02d", made.hour, made.minute);
    usize said = 0;
    format_append(spoken, &said, "%s, %s, %s", c.subject, c.claude ? Str("Claude") : c.author, when);
    if (c.counted) format_append(spoken, &said, ", %u file, +%u -%u", c.files, c.added, c.removed);
    if (graph.server && !c.sent) format_append(spoken, &said, ", non ancora su %s", past_server(r->past));
    ui::access_describe(AccessRole::ListItem, ui::frame_str(spoken), {}, static_cast<u16>((chosen ? Access_Selected : 0) | (folds ? (open ? Access_Expanded : Access_Collapsed) : 0)));

    Band* band = static_cast<Band*>(ui::frame_alloc(sizeof(Band), alignof(Band)));
    *band = {place.left + place.lane * static_cast<f32>(min_of(at.lane, k_most_lanes - 1)), min_of(place.words + 230, place.width * 0.8f), gfx::fade(color, 0.26f * faint)};
    ui::Style under;
    under.floating = true;
    under.w = under.h = ui::pct(100);
    ui::canvas(under, paint_band, band, 0, "band");

    ui::TextStyle words;
    words.size = 13.5f;
    words.ellipsis = true;
    words.color_emoji = true;
    words.color = gfx::fade(c.parent_count > 1 ? t.text_muted : t.text, faint);
    if (folds) {
        if (line.name.len) branch_plate(line.name, color, false, faint);
        char many[40];
        format(many, sizeof(many), "%u commit", c.holds);
        ui::text(open ? Str("merge") : ui::frame_str(many), words);
    } else {
        plates(r, graph, c, place.width - place.words, faint);
        ui::text(c.subject.len ? c.subject : Str("(senza messaggio)"), words);
    }
    ui::spacer();
    if (folds) fold_sign(gfx::fade(t.text_muted, faint), ui::animate(id, 1, open ? 1.0f : 0.0f, 22.0f));
    if (place.width >= k_with_files) {
        char files[24] = "";
        if (c.files) format(files, sizeof(files), "%u file", c.files);
        column(44, ui::frame_str(files), false, faint);
    }
    if (place.width >= k_with_lines) {
        lines_column(c.added, c.removed, faint);
        ui::Style bar;
        bar.w = ui::px(46);
        ui::begin(bar, 0, "bar");
        change_bar(c.added, c.removed, faint);
        ui::end();
    }
    if (place.width >= k_with_hash) column(50, Str(c.hash.ptr, min_of<usize>(c.hash.len, 7)), true, faint);
    column(36, ui::frame_str(when), false, faint);
    ui::end();
    commit_menu(m, r, graph, c);
    if (s.clicked) {
        choose(r, c);
        if (folds) fold(r, c, !open, at.top);
    }
}

void day_row(Repo* r, const GraphRow& at, f32 top, const Place& place) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("row");
    const ui::Signal s = ui::interact(id);
    const Day* day = files_day(r->files);
    const bool chosen = day && !files_commit(r->files).len && day->date == at.date;
    ui::Style row = row_style(top, k_graph_day);
    row.pad = ui::Edges{place.words, 6, 16, 0};
    row.gap = 6;
    ui::begin(row, id, "past_day");
    char name[40];
    day_name(at.date, name);
    ui::access_describe(AccessRole::ListItem, ui::frame_str(name), {}, chosen ? Access_Selected : 0);
    ui::TextStyle words;
    words.size = 11.5f;
    words.font = t.font_medium;
    words.color = chosen ? repo_color(r->color) : gfx::mix(gfx::mix(t.text_muted, t.well, 0.2f), t.text, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    ui::text(ui::frame_str(name), words);
    ui::end();
    if (s.hovered) ui::set_cursor(ui::Cursor::Hand);
    ui::tooltip("I file di tutto il giorno");
    if (s.clicked) files_show_day(r->files, chosen ? 0 : at.date);
}

void to_commit(Repo* r, u32 chat) {
    if (commit_on(*r)) commit_end();
    commit_begin(*r, chat == k_nowhere ? -1 : static_cast<i32>(chat));
    files_show_commit(r->files, {}); // the explorer shows these now, not the commit that was chosen
}

void work_row(Model* m, Repo* r, const GraphRow& at, f32 top, const Place& place) {
    const ui::Theme& t = ui::theme();
    const GraphWork& work = g.works[at.at];
    const Chat* chat = work.chat == k_nowhere ? nullptr : &m->chats[work.chat];
    const ui::Color color = repo_color(r->color);
    const u64 id = ui::make_id("row");
    const ui::Signal s = ui::interact(id);
    const bool here = place.list_focused && g.at == row_key({}, at);
    ui::Style row = row_style(top, k_graph_row);
    row.gap = 9;
    row.pad = ui::Edges{place.words, 0, 16, 0};
    row.bg = gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 0.6f : 0.0f, 30.0f));
    if (here) row.ring = ui::Ring::Inside;
    ui::begin(row, id, "work");
    const Str name = chat ? chat_name(*chat) : g.work_count > 1 ? Str("Altri file") : Str("Modifiche");
    char spoken[260];
    format(spoken, sizeof(spoken), "%s: %u file non ancora in un commit", name, work.files);
    ui::access_describe(AccessRole::ListItem, ui::frame_str(spoken));
    if (chat && chat_works(*chat)) working_sign(color);
    ui::TextStyle words;
    words.size = 13.5f;
    words.font = t.font_medium;
    words.ellipsis = true;
    ui::text(name, words);
    ui::spacer();
    if (place.width >= k_with_lines) line_counts(work.added, work.removed);
    const bool pressed = ui::button("Commit");
    ui::end();
    if (pressed || s.clicked) to_commit(r, work.chat);
}

// ---- how much, day by day ----

struct PaceLook {
    u32 hot;
    ui::Color up, down, none, hot_ground;
};

void paint_pace(void* user, gfx::DrawList* list, ui::Rect r) {
    const PaceLook& look = *static_cast<const PaceLook*>(user);
    const f32 k = ui::scale(), each = gfx::rect_w(r) / static_cast<f32>(k_pace_days), middle = r.y0 + 29 * k, gap = max_of(1.0f, static_cast<f32>(static_cast<i32>(2 * k)));
    const auto whole = [](f32 v) { return static_cast<f32>(static_cast<i32>(v + 0.5f)); };
    for (u32 i = 0; i < k_pace_days; ++i) {
        const DayPace& day = g.pace[i];
        const f32 x0 = whole(r.x0 + each * static_cast<f32>(i)), x1 = max_of(whole(r.x0 + each * static_cast<f32>(i + 1)) - gap, x0 + 1);
        if (i == look.hot) gfx::draw_rect(list, ui::Rect{x0 - gap * 0.5f, r.y0, x1 + gap * 0.5f, r.y1}, look.hot_ground, k);
        if (!day.commits) {
            gfx::draw_rect(list, ui::Rect{x0, whole(middle - k), x1, whole(middle - k) + max_of(1.0f, whole(k))}, look.none);
            continue;
        }
        const f32 up = 4 + min_of(std::sqrt(static_cast<f32>(day.added)) * 0.62f, 23.0f), down = day.removed ? 1.5f + min_of(std::sqrt(static_cast<f32>(day.removed)) * 0.42f, 12.0f) : 0.0f;
        gfx::draw_rect(list, ui::Rect{x0, whole(middle - up * k), x1, whole(middle)}, look.up, k);
        if (down > 0) gfx::draw_rect(list, ui::Rect{x0, whole(middle + 2 * k), x1, whole(middle + (2 + down) * k)}, look.down, k);
    }
}

void go_to_day(i32 date) { // or to the one before it that has something
    for (u32 i = 0; i < g.rows.count; ++i) {
        const GraphRow& row = g.rows.rows[i];
        if (row.kind != RowKind::Day || row.date > date) continue;
        ui::scroll_to("past", row.top, row.top + 400);
        return;
    }
}

void pace(Repo* r, const Graph& graph) {
    const ui::Theme& t = ui::theme();
    find_pace(*r, graph);
    ui::Style around;
    around.w = ui::grow();
    around.pad = ui::Edges{18, 0, 16, 8};
    ui::begin(around, 0, "pace_room");
    const u64 id = ui::make_id("pace");
    const ui::Signal s = ui::interact(id);
    PaceLook* look = static_cast<PaceLook*>(ui::frame_alloc(sizeof(PaceLook), alignof(PaceLook)));
    *look = {k_nowhere, gfx::mix(t.well, added_color(), 0.72f), gfx::mix(t.well, removed_color(), 0.72f), t.control, t.control};
    if (s.hovered && gfx::rect_w(s.rect) > 0) {
        ui::track_mouse();
        ui::set_cursor(ui::Cursor::Hand);
        look->hot = static_cast<u32>(clamp((ui::input().mouse_x - s.rect.x0) / gfx::rect_w(s.rect), 0.0f, 0.9999f) * static_cast<f32>(k_pace_days));
    }
    ui::Style bars;
    bars.w = ui::grow();
    bars.h = ui::px(k_pace_tall);
    ui::canvas(bars, paint_pace, look, id, "pace");
    char words[120];
    if (look->hot != k_nowhere) {
        const DayPace& day = g.pace[look->hot];
        char name[40];
        day_name(day.date, name);
        if (day.commits) format(words, sizeof(words), "%s: %u commit, +%u \xE2\x88\x92%u", name, day.commits, day.added, day.removed);
        else format(words, sizeof(words), "%s: niente", name);
        ui::tooltip(ui::frame_str(words));
        if (s.clicked) go_to_day(day.date);
    }
    u32 commits = 0;
    for (const DayPace& day : g.pace) commits += day.commits;
    format(words, sizeof(words), "Gli ultimi due mesi: %u commit", commits);
    ui::access_describe(AccessRole::Image, ui::frame_str(words));
    ui::end();
}

// ---- over all of it ----

bool plain(const char* name, Str said, ui::Color ink, f32 pad_x = 8) { // a button with what is put in it: ended by who calls
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id(name);
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::Style place;
    place.dir = ui::Dir::Row;
    place.h = ui::px(28);
    place.pad = ui::Edges{pad_x, 0, pad_x, 0};
    place.gap = 8;
    place.cross = ui::Align::Baseline;
    place.radius = t.radius;
    const f32 hot = ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f);
    place.bg = ink.a > 0 ? gfx::mix(t.well, ink, 0.42f + 0.12f * hot) : gfx::fade(t.control, hot);
    place.ring = f.visible ? ui::Ring::Outside : ui::Ring::None;
    ui::begin(place, id, "plain");
    ui::access_describe(AccessRole::Button, said);
    if (s.hovered) ui::set_cursor(ui::Cursor::Hand);
    return s.clicked || (f.keys && ui::key_struck(Key::Enter));
}

bool hand_button(const char* name, ui::Icon icon, u32 count, bool now, bool free, ui::Color ink) { // "Push 2"
    char words[24];
    if (count) format(words, sizeof(words), "%s %u", name, count);
    else format(words, sizeof(words), "%s", name);
    ui::begin_disabled(!free && !(now && hand_can_stop()));
    const bool clicked = plain(name, ui::frame_str(words), ink, 12);
    if (now) working_sign(ui::theme().text);
    else ui::icon(icon, ui::theme().text, 13);
    ui::TextStyle s;
    s.font = ui::theme().font_medium;
    ui::text(ui::frame_str(words), s);
    ui::end();
    if (now) ui::tooltip("Ferma");
    ui::end_disabled();
    return clicked;
}

void head(Model* m, Repo* r, const Graph& graph, f32 width) {
    const ui::Theme& t = ui::theme();
    const ui::Color color = repo_color(r->color);
    const GitNews& news = files_news(r->files);
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(50);
    row.pad = ui::Edges{18, 0, 12, 0};
    row.gap = 8;
    row.cross = ui::Align::Baseline;
    ui::begin(row, 0, "past_head");
    const u64 field = ui::make_id("##commit");
    if (g.searching) {
        if (g.opens) {
            g.opens = false;
            ui::set_focus(field, true);
        }
        const bool leave = ui::focus() == field && ui::key_struck(Key::Escape); // asked first: the field takes it for itself
        const bool back = ui::focus() == field && ui::key_pressed(Key::Enter, Mod_Shift);
        ui::text_field("##commit", g.words, sizeof(g.words), "Cerca un commit, un branch, un hash");
        ui::access_describe(AccessRole::Edit, "Cerca nella storia", Str(g.words));
        find_words(*r, graph);
        i32 step = back ? -1 : ui::field_ended() == Key::Enter ? 1 : 0;
        if (g.words[0] && g.found_count) {
            if (ui::icon_button(ui::Icon::ArrowUp, "found_before")) step = -1;
            ui::tooltip("Quello prima (Maiusc Invio)");
            if (ui::icon_button(ui::Icon::ArrowDown, "found_after")) step = 1;
            ui::tooltip("Quello dopo (Invio)");
        }
        char many[40] = "";
        if (g.found_count) format(many, sizeof(many), "%u di %u", g.found_at + 1, g.found_count);
        else if (g.words[0]) format(many, sizeof(many), "Nessuno");
        ui::text(ui::frame_str(many), ui::status_style());
        if (step) ui::set_focus(field, true);
        static u64 looked = 0; // the first one is shown at once
        const bool fresh = looked != g.found_of;
        looked = g.found_of;
        if (g.words[0] && g.found_count && (step || fresh)) {
            if (step) g.found_at = (g.found_at + (step > 0 ? 1 : g.found_count - 1)) % g.found_count;
            u32 at = g.found[g.found_at];
            choose(r, graph.commits[at]);
            for (u32 in = graph.commits[at].inside; in != k_nowhere; in = graph.commits[in].inside) past_open_merge(r->past, graph.commits[in].hash, true);
            g.unfolds = 0;
            g.found_goes = true;
            app::request_frame();
        }
        if (ui::icon_button(ui::Icon::Close, "stop_search") || leave) {
            g.searching = false;
            g.words[0] = 0;
            ui::set_focus(ui::make_id("past_list"), true);
            app::request_frame();
        }
        ui::tooltip("Chiude la ricerca (Esc)");
        ui::end();
        return;
    }
    ui::icon(ui::Icon::Branch, color, 16);
    ui::TextStyle name;
    name.font = t.font_medium;
    name.size = 16;
    name.ellipsis = true;
    ui::text(str_eq(news.branch, "(detached)") ? Str("detached HEAD") : Str(news.branch), name);
    if (g.branches > 1 || g.map) {
        char many[24];
        format(many, sizeof(many), width < 460 ? "%u" : "%u branch", g.branches);
        const bool clicked = plain("map", "I branch, tutti insieme", g.map ? t.control_active : ui::Color{});
        map_sign(g.map ? t.text : t.text_muted);
        ui::TextStyle words;
        words.color = g.map ? t.text : t.text_muted;
        ui::text(ui::frame_str(many), words);
        ui::end();
        ui::tooltip(g.map ? "Torna alla storia" : "I branch, tutti insieme");
        if (clicked) {
            g.map = !g.map;
            app::request_frame();
        }
    }
    ui::spacer();
    if (!g.map) {
        if (ui::icon_button(ui::Icon::Search, "search")) {
            g.searching = g.opens = true;
            app::request_frame();
        }
        ui::tooltip("Cerca nella storia");
    }
    if (graph.server) {
        const Hand now = hand_now(*r);
        const bool free = hands_free();
        if (now == Hand::Fetch) {
            const bool stops = plain("fetching", "Ferma il Fetch", {}, 6);
            working_sign(color);
            ui::end();
            ui::tooltip("Ferma");
            if (stops) hand_stop(m);
        } else {
            if (ui::icon_button(ui::Icon::Refresh, "fetch", {.enabled = free})) hand_fetch(*r);
            ui::tooltip("Fetch");
        }
        const bool on_branch = branch_name_ok(news.branch);
        if (news.behind && on_branch && hand_button("Pull", ui::Icon::ArrowDown, news.behind, now == Hand::Pull, free, t.control_hover)) hand_pull(*m, *r);
        const bool fresh = !news.follows && on_branch && news.last[0] != '(';
        if ((news.ahead || fresh) && hand_button("Push", ui::Icon::ArrowUp, news.ahead, now == Hand::Push, free, color)) {
            if (now == Hand::Push) hand_stop(m);
            else hand_push(*r);
        }
    }
    ui::end();
}

// ---- the keyboard ----

void keys(Repo* r, const Graph& graph) {
    const GraphRows& rows = g.rows;
    u32 at = k_nowhere;
    for (u32 i = 0; i < rows.count && at == k_nowhere; ++i)
        if (rows.rows[i].kind != RowKind::Day && row_key(graph, rows.rows[i]) == g.at) at = i;
    const auto next = [&](u32 from, i32 way) {
        for (i32 i = static_cast<i32>(from) + way; i >= 0 && i < static_cast<i32>(rows.count); i += way)
            if (rows.rows[i].kind != RowKind::Day) return static_cast<u32>(i);
        return from;
    };
    if (ui::key_struck(Key::Z, Mod_Ctrl) && hand_can_go_back(*r)) return hand_go_back();
    u32 to = at;
    if (ui::key_pressed(Key::Down)) to = at == k_nowhere ? next(~0u, 1) : next(at, 1);
    if (ui::key_pressed(Key::Up)) to = at == k_nowhere ? at : next(at, -1);
    if (ui::key_pressed(Key::PageDown))
        for (u32 i = 0; i < 10; ++i) to = next(to == k_nowhere ? ~0u : to, 1);
    if (ui::key_pressed(Key::PageUp) && to != k_nowhere)
        for (u32 i = 0; i < 10; ++i) to = next(to, -1);
    if (ui::key_pressed(Key::Home)) to = next(~0u, 1);
    if (ui::key_pressed(Key::End)) to = next(rows.count, -1);
    if (to != k_nowhere && to != at && to < rows.count) {
        const GraphRow& row = rows.rows[to];
        if (row.kind == RowKind::Commit) choose(r, graph.commits[row.at]);
        else files_show_commit(r->files, {});
        g.at = row_key(graph, row);
        ui::scroll_to("past", row.top - k_graph_day, row.top + k_graph_row);
        app::request_frame();
        return;
    }
    if (at == k_nowhere) return;
    const GraphRow& row = rows.rows[at];
    if (row.kind == RowKind::Work) {
        if (ui::key_struck(Key::Enter)) to_commit(r, g.works[row.at].chat);
        return;
    }
    const GraphCommit& c = graph.commits[row.at];
    if (!c.holds) return;
    const bool open = is_open(row.at);
    if (ui::key_struck(Key::Enter) || (open ? ui::key_struck(Key::Left) : ui::key_struck(Key::Right))) fold(r, c, !open, row.top);
}

void list(Model* m, Repo* r, const Graph& graph, f32 width) {
    const ui::Theme& t = ui::theme();
    const GraphRows& rows = g.rows;
    const u64 id = ui::make_id("past_list");
    const ui::Focus focus = ui::focusable(id);
    ui::Style all;
    all.w = all.h = ui::grow();
    ui::begin(all, id, "past_list");
    ui::access_describe(AccessRole::List, "Commit");
    if (focus.keys) keys(r, graph);
    if (focus.keys && files_commit(r->files).len && ui::key_struck(Key::Escape)) files_show_commit(r->files, {});
    if (g.found_goes) {
        g.found_goes = false;
        for (u32 i = 0; i < rows.count; ++i)
            if (rows.rows[i].kind == RowKind::Commit && row_key(graph, rows.rows[i]) == g.at) ui::scroll_to("past", rows.rows[i].top - 3 * k_graph_row, rows.rows[i].top + 4 * k_graph_row);
    }

    Place place;
    place.width = width;
    place.left = width < 420 ? 20.0f : k_left;
    const f32 lanes = static_cast<f32>(max_of(rows.lanes, 1u));
    place.lane = clamp((width * 0.3f - place.left) / lanes, 11.0f, k_lane);
    place.words = place.left + place.lane * (lanes - 1) + max_of(place.lane, 20.0f) + 6;
    place.list_focused = focus.visible;
    place.fade = ui::animate(id, 0, g.over && g.hot != k_nowhere ? 1.0f : 0.0f, 16.0f);

    ui::begin_scroll("past", {.w = ui::grow(), .h = ui::grow()});
    const u32 tall = static_cast<u32>(rows.height + 24);
    const ui::ListClip clip = ui::begin_list_clip(tall, 1); // a row for each pixel: they are not all as tall
    const f32 from = static_cast<f32>(clip.first), to = static_cast<f32>(clip.last);
    ui::Style view;
    view.w = ui::grow();
    view.h = ui::px(to - from);
    ui::begin(view, 0, "past_view");
    u32 first = 0, last = rows.count;
    for (u32 a = 0, b = rows.count; a < b;) { // the first that is not all above
        const u32 half = (a + b) / 2;
        if (rows.rows[half].top + k_graph_row <= from) a = first = half + 1;
        else b = half;
    }
    first = min_of(first, rows.count);
    for (last = first; last < rows.count && rows.rows[last].top < to; ++last) {}
    f32* tops = static_cast<f32*>(ui::frame_alloc(sizeof(f32) * max_of(last - first, 1u), alignof(f32)));
    bool over = false;
    for (u32 i = first; i < last; ++i) {
        const GraphRow& row = rows.rows[i];
        ui::push_id(row_key(graph, row));
        const u64 moves = ui::make_id("top");
        if (g.unfolds && row.kind == RowKind::Commit && graph.commits[row.at].inside != k_nowhere && hash_str(graph.commits[graph.commits[row.at].inside].hash) == g.unfolds)
            ui::animate(moves, 0, g.unfolds_from, 1000.0f); // it comes out of the merge
        const f32 top = tops[i - first] = ui::animate(moves, 0, row.top, 18.0f);
        if (row.kind == RowKind::Commit) commit_row(m, r, graph, row, top - from, place);
        else if (row.kind == RowKind::Work) work_row(m, r, row, top - from, place);
        else day_row(r, row, top - from, place);
        if (ui::interact(ui::make_id("row")).hovered) {
            over = true;
            if (ui::input().pressed[0] || ui::input().pressed[1]) ui::set_focus(id); // from there one goes on with the keys
        }
        ui::pop_id();
    }
    if (!over && place.fade <= 0) g.hot = k_nowhere;
    g.over = over;
    g.unfolds = 0;
    Drawing* d = static_cast<Drawing*>(ui::frame_alloc(sizeof(Drawing), alignof(Drawing)));
    *d = {&graph, tops, first, last, from, place.left, place.lane, {}, t.well, 0.75f * place.fade};
    for (u32 i = 0; i < k_line_colors; ++i) d->colors[i] = branch_color(r->color, i);
    ui::Style lines;
    lines.floating = true;
    lines.w = ui::px(place.words);
    lines.h = ui::pct(100);
    ui::canvas(lines, paint_graph, d, 0, "graph");
    ui::end();
    ui::end_list_clip(clip);
    ui::end_scroll();
    ui::end();
}

} // namespace

void past_page(Model* m, Repo* r, f32 width) {
    if (!r->past) r->past = past_open(r->folder); // (read from the next frame: chats.cpp)
    const Graph* graph = past_graph(r->past);
    if (!graph) return;
    make(*m, *r, *graph);
    head(m, r, *graph, width);
    dialogs(*m, *r, *graph);
    if (g.map && !g.searching) {
        MapWork works[CELERE_ARRAY_COUNT(g.works)];
        for (u32 i = 0; i < g.work_count; ++i) {
            const Chat* chat = g.works[i].chat == k_nowhere ? nullptr : &m->chats[g.works[i].chat];
            works[i] = {chat ? chat_name(*chat) : g.work_count > 1 ? Str("Altri file") : Str("Modifiche"), chat && chat_works(*chat)};
        }
        map_page(m, r, *graph, works, g.work_count, width);
        return;
    }
    if (graph->count > 1) pace(r, *graph);
    if (graph->count) list(m, r, *graph, width);
    else {
        ui::Style none;
        none.w = ui::grow();
        none.h = ui::px(60);
        none.main = none.cross = ui::Align::Center;
        ui::begin(none, 0, "none");
        ui::text("Nessun commit", ui::status_style());
        ui::end();
    }
}

void past_page_close() {
    if (g.arena.base) arena_destroy(&g.arena);
    if (g.found_arena.base) arena_destroy(&g.found_arena);
    g = Page{};
    map_page_close();
}

} // namespace orbit
