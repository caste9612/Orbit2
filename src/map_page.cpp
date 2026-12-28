#include "map_page.h"

#include "clock.h"
#include "git_hands.h"
#include "git_signs.h"

#include <cmath>

namespace orbit {
namespace {

constexpr u32 k_most_drawn = 600;  // commits, the last ones
constexpr f32 k_level = 62;        // from a line to the next
constexpr f32 k_days = 30;         // under the drawing: their names
constexpr f32 k_after = 260;       // after the last commit: the names of what is not committed yet

struct State { // of the repository in view
    char folder[600] = "";
    Arena arena;
    GraphMap map;     // as wide as it was made
    f32 narrow = 1;      // and as it is drawn: closer, where that is enough to see all of it
    u64 made_of = 0;
    f32 x = 0, y = 0;    // how far it was moved from its end, logical pixels
    f32 shown_x = 0;     // on its way there
    bool drags = false;
    f32 grab_x = 0, grab_y = 0, was_x = 0, was_y = 0;
    u32 hot = k_nowhere; // a line of the graph
    char chosen[128] = ""; // the branch whose menu is open
    ui::Rect chosen_at;
};
State g;

struct Look {
    const Graph* graph;
    f32 left, middle; // where the drawing begins and where its middle line is, logical pixels in the view
    ui::Color colors[k_line_colors];
    ui::Color ground;
    f32 fade; // of the lines that are not the one under the pointer
    u32 work_count;
};

i32 level_of(u32 line) {
    for (u32 i = 0; i < g.map.line_count; ++i)
        if (g.map.lines[i].line == line) return g.map.lines[i].level;
    return 0;
}

struct Way { // of a line, from where it leaves to where it is back
    f32 x[6], y[6];
    u32 count = 0;
    void add(f32 ax, f32 ay) {
        x[count] = ax;
        y[count++] = ay;
    }
};

Way way_of(const Graph& graph, const MapLine& m) {
    Way w;
    const f32 y = static_cast<f32>(m.level) * k_level;
    if (!m.level) {
        w.add(m.leaves > 0 ? min_of(m.leaves, m.first) : 0, y);
        w.add(m.last, y);
        return w;
    }
    const GraphLine& l = graph.lines[m.line];
    if (l.from != k_nowhere && m.leaves > 0) {
        const f32 from = static_cast<f32>(level_of(graph.commits[l.from].line)) * k_level;
        w.add(m.leaves, from);
        w.add(m.leaves + 8, from);
        w.add(m.first - 6, y);
    } else w.add(0, y); // it began before all this
    w.add(m.last, y);
    if (m.back > 0) {
        const f32 to = static_cast<f32>(level_of(graph.commits[l.into].line)) * k_level;
        w.add(max_of(m.back - 40 * g.narrow, m.last + 4), y);
        w.add(m.back - 4, to);
    }
    return w;
}

f32 away_from(const Way& w, f32 x, f32 y) { // the distance from the nearest of its stretches
    f32 best = 1e9f;
    for (u32 i = 0; i + 1 < w.count; ++i) {
        const f32 dx = w.x[i + 1] - w.x[i], dy = w.y[i + 1] - w.y[i], all = dx * dx + dy * dy;
        const f32 at = all > 0 ? clamp(((x - w.x[i]) * dx + (y - w.y[i]) * dy) / all, 0.0f, 1.0f) : 0.0f;
        const f32 ax = w.x[i] + dx * at - x, ay = w.y[i] + dy * at - y;
        best = min_of(best, std::sqrt(ax * ax + ay * ay));
    }
    return best;
}

void paint_map(void* user, gfx::DrawList* list, ui::Rect r) {
    const Look& look = *static_cast<const Look*>(user);
    const Graph& graph = *look.graph;
    const ui::Theme& t = ui::theme();
    const f32 k = ui::scale();
    const auto px = [&](f32 x) { return r.x0 + (look.left + x) * k; };
    const auto py = [&](f32 y) { return r.y0 + (look.middle + y) * k; };
    const f32 foot = r.y1 - k_days * k;
    for (u32 i = 0; i < g.map.day_count; ++i) { // one day lighter, one day darker
        const MapDay& day = g.map.days[i];
        const f32 x0 = i ? px(day.from) : r.x0, x1 = i + 1 == g.map.day_count ? r.x1 : px(day.to);
        if (x1 < r.x0 || x0 > r.x1) continue;
        if (i % 2) gfx::draw_rect(list, ui::Rect{x0, r.y0, x1, r.y1}, gfx::mix(t.well, t.control, 0.2f));
        ui::TextStyle words;
        words.size = 11.5f;
        words.font = t.font_medium;
        words.color = gfx::mix(t.text_muted, t.well, 0.2f);
        char name[40];
        day_name(day.date, name);
        const Str said = ui::frame_str(name);
        const f32 at = max_of(x0, r.x0) + 12 * k; // one that began before is named all the same
        if (at + ui::measure_text(said, words).width + 8 * k < x1) ui::paint_text(list, said, at, foot + 6 * k, words);
    }
    const auto color_of = [&](u32 line) {
        const ui::Color c = look.colors[graph.lines[line].color];
        return line == g.hot ? c : gfx::mix(c, look.ground, look.fade);
    };
    for (u32 pass = 0; pass < 2; ++pass) // the line in the middle is over the others
        for (u32 i = 0; i < g.map.line_count; ++i) {
            const MapLine& m = g.map.lines[i];
            if ((m.level == 0) != (pass == 1)) continue;
            const Way w = way_of(graph, m);
            const ui::Color color = color_of(m.line);
            const f32 thick = (m.level ? 6.0f : 8.0f) * k;
            for (u32 n = 0; n + 1 < w.count; ++n) gfx::draw_line(list, px(w.x[n]), py(w.y[n]), px(w.x[n + 1]), py(w.y[n + 1]), thick, color);
            if (!graph.server) continue;
            // What was not sent yet is hollow: from the last commit the server has to the end.
            f32 from = -1;
            for (u32 at = graph.lines[m.line].tip; at != k_nowhere && g.map.x[at] >= 0 && graph.commits[at].line == m.line && !graph.commits[at].sent;) {
                from = g.map.x[at];
                at = graph.commits[at].parent_count ? graph.commits[at].parents[0] : k_nowhere;
                if (at != k_nowhere && g.map.x[at] >= 0 && graph.commits[at].line == m.line) from = g.map.x[at];
            }
            const f32 y = static_cast<f32>(m.level) * k_level;
            if (from >= 0 && from < m.last) gfx::draw_line(list, px(from + 4), py(y), px(m.last - 4), py(y), thick - 4.5f * k, look.ground);
        }
    // What the chats have not committed yet goes on from the end, in points.
    const f32 tip = graph.lines[0].tip < graph.count && g.map.x[graph.lines[0].tip] >= 0 ? g.map.x[graph.lines[0].tip] : -1;
    for (u32 i = 0; i < look.work_count && tip >= 0; ++i) {
        const f32 to = (static_cast<f32>(i) - static_cast<f32>(look.work_count - 1) * 0.5f) * 26;
        const auto dots = [&](f32 ax, f32 ay, f32 bx, f32 by) {
            const f32 dx = bx - ax, dy = by - ay, length = std::sqrt(dx * dx + dy * dy);
            for (f32 at = 0; at < length; at += 6) {
                const f32 x = px(ax + dx * at / length), y = py(ay + dy * at / length), half = 1.3f * k;
                gfx::draw_rect(list, ui::Rect{x - half, y - half, x + half, y + half}, look.colors[0], half);
            }
        };
        dots(tip + 11, 0, tip + 22, 0);
        dots(tip + 22, 0, tip + 40, to);
        dots(tip + 40, to, tip + 66, to);
    }
    for (u32 i = 0; i < graph.count && g.map.x[i] >= 0; ++i) {
        const GraphCommit& c = graph.commits[i];
        i32 level = 0;
        bool there = false;
        for (u32 n = 0; n < g.map.line_count && !there; ++n) {
            there = g.map.lines[n].line == c.line;
            level = g.map.lines[n].level;
        }
        const f32 x = px(g.map.x[i]), y = py(static_cast<f32>(level) * k_level);
        if (!there || x < r.x0 - 10 * k || x > r.x1 + 10 * k) continue;
        const f32 half = (c.parent_count > 1 ? 4.0f : 5.5f) * k, edge = 2.4f * k;
        const bool hollow = graph.server && !c.sent;
        gfx::draw_rect(list, ui::Rect{x - half, y - half, x + half, y + half}, color_of(c.line), half);
        gfx::draw_rect(list, ui::Rect{x - half + edge, y - half + edge, x + half - edge, y + half - edge}, hollow ? look.ground : gfx::mix(gfx::hex(0xF2F2F5), look.ground, c.line == g.hot ? 0.0f : look.fade), half - edge);
    }
}

const Branch* branch_named(const Past* past, Str name) { // here before than on the server
    u32 count = 0;
    const Branch* all = past_branches(past, &count);
    const Branch* found = nullptr;
    for (u32 i = 0; i < count; ++i)
        if (str_eq(all[i].name, name) && (!found || (all[i].local && !found->local))) found = &all[i];
    return found;
}

void open_menu(Str name, ui::Rect at) {
    format(g.chosen, sizeof(g.chosen), "%s", name);
    g.chosen_at = at;
    ui::open_popup(ui::make_id("branch_menu"));
}

// The branches nobody has touched for long, that are not on the drawing: a row of names under it.
void quiet_ones(Repo* r, f32 width, bool* over) {
    u32 count = 0, quiet = 0;
    const Branch* all = past_branches(r->past, &count);
    for (u32 i = 0; i < count; ++i) quiet += all[i].quiet;
    if (!quiet) return;
    ui::separator();
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(38);
    row.pad = ui::Edges{18, 0, 12, 0};
    row.gap = 8;
    row.cross = ui::Align::Baseline;
    row.clip = true;
    ui::begin(row, 0, "quiet");
    ui::caption("Fermi da mesi");
    f32 room = width - 160;
    u32 shown = 0;
    for (u32 i = 0; i < count; ++i) {
        const Branch& b = all[i];
        if (!b.quiet) continue;
        ui::TextStyle words;
        words.size = 12;
        const f32 wants = ui::measure_text(b.name, words).width / ui::scale() + (b.server ? 43.0f : 24.0f);
        if (wants > room - (shown + 1 < quiet ? 70 : 0)) break;
        room -= wants;
        ++shown;
        ui::push_id(hash_str(b.name, b.server));
        const u64 id = ui::make_id("quiet_one");
        const ui::Signal s = ui::interact(id);
        ui::Style place;
        ui::begin(place, id, "quiet_one");
        ui::access_describe(AccessRole::Button, b.name);
        branch_plate(b.name, s.hovered ? ui::theme().text_muted : ui::theme().border_hot, b.server);
        ui::end();
        ui::pop_id();
        if (s.hovered) {
            *over = true;
            ui::set_cursor(ui::Cursor::Hand);
        }
        if (s.clicked) open_menu(b.name, s.rect);
    }
    if (shown < quiet) {
        char more[24];
        format(more, sizeof(more), "+%u", quiet - shown);
        if (ui::begin_menu(ui::frame_str(more))) {
            u32 n = 0;
            for (u32 i = 0; i < count; ++i) {
                if (!all[i].quiet || n++ < shown) continue;
                ui::push_id(static_cast<u64>(i));
                if (ui::menu_item(all[i].server && !all[i].local ? ui::Icon::Globe : ui::Icon::Branch, all[i].name)) open_menu(all[i].name, ui::last_rect(ui::make_id("quiet")));
                ui::pop_id();
            }
            ui::end_menu();
        }
    }
    ui::end();
}

} // namespace

void branch_menu(Model* m, Repo* r, const Branch& b) {
    const Str here = files_news(r->files).branch;
    char merge[200];
    format(merge, sizeof(merge), "&Merge in %s", here);
    const bool other = !str_eq(b.name, here), free = hands_free();
    if (ui::menu_item(ui::Icon::ArrowRight, b.local ? "&Switch" : "&Switch: lo porta qui", {}, {.enabled = other && free})) hand_switch(*m, *r, b.name);
    if (ui::menu_item(ui::Icon::Branch, ui::frame_str(merge), {}, {.enabled = other && free && branch_name_ok(here)})) hand_merge(*m, *r, b.name, !b.local);
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Copy, "&Copia il nome")) ui::clipboard_set(b.name);
    if (ui::menu_item(ui::Icon::Delete, "&Elimina il branch", {}, {.enabled = other && free && b.local})) hand_delete(*r, b.name, b.tip);
}

void map_page(Model* m, Repo* r, const Graph& graph, const MapWork* works, u32 work_count, f32 width) {
    const ui::Theme& t = ui::theme();
    if (!str_eq(g.folder, r->folder)) {
        const Arena arena = g.arena;
        g = State{};
        g.arena = arena;
        format(g.folder, sizeof(g.folder), "%s", r->folder);
    }
    const u32 now[] = {past_made(r->past), static_cast<u32>(today())};
    if (const u64 of = hash_bytes(now, sizeof(now)); of != g.made_of) {
        g.made_of = of;
        if (!g.arena.base) g.arena = arena_create(CELERE_MB(16));
        arena_reset(&g.arena);
        graph_map(graph, k_most_drawn, date_of, &g.arena, &g.map);
        g.narrow = 1;
    }
    const f32 room_after = work_count ? k_after : 190.0f, narrow = clamp((width - room_after) / max_of(g.map.width / g.narrow, 1.0f), 0.55f, 1.0f);
    if (const f32 by = narrow / g.narrow; by != 1) {
        g.narrow = narrow;
        g.map.width *= by;
        for (u32 i = 0; i < graph.count; ++i) g.map.x[i] *= by; // (below 0 stays below 0)
        for (u32 i = 0; i < g.map.day_count; ++i) {
            g.map.days[i].from *= by;
            g.map.days[i].to *= by;
        }
        for (u32 i = 0; i < g.map.line_count; ++i) {
            MapLine& l = g.map.lines[i];
            l.leaves *= by;
            l.back *= by;
            l.first *= by;
            l.last *= by;
        }
    }
    const u64 id = ui::make_id("branch_map");
    const ui::Signal s = ui::interact(id);
    ui::Style view;
    view.w = view.h = ui::grow();
    view.clip = true;
    ui::begin(view, id, "branch_map");
    char spoken[60];
    format(spoken, sizeof(spoken), "Mappa dei branch: %u linee", g.map.line_count);
    ui::access_describe(AccessRole::Group, ui::frame_str(spoken));

    const f32 k = ui::scale(), tall = gfx::rect_h(s.rect) / k - k_days, after = room_after;
    const f32 whole = g.map.width + after, above = static_cast<f32>(g.map.above) * k_level + 44, below = static_cast<f32>(g.map.below) * k_level + 44;
    if (s.pressed) {
        g.drags = true;
        g.grab_x = ui::input().mouse_x;
        g.grab_y = ui::input().mouse_y;
        g.was_x = g.x;
        g.was_y = g.y;
    }
    if (g.drags && s.held) {
        g.x = g.was_x + (ui::input().mouse_x - g.grab_x) / k;
        g.y = g.was_y + (ui::input().mouse_y - g.grab_y) / k;
        ui::track_mouse();
    } else g.drags = false;
    if (s.hovered && (ui::input().wheel != 0 || ui::input().wheel_x != 0)) { // the wheel goes back in time
        g.x += (ui::input().wheel - ui::input().wheel_x) * 90;
        app::request_frame();
    }
    g.x = clamp(g.x, 0.0f, max_of(whole - width, 0.0f));
    const f32 spare = max_of((above + below - tall) * 0.5f, 0.0f);
    g.y = clamp(g.y, -spare, spare);
    g.shown_x = g.drags ? g.x : static_cast<f32>(ui::glide(g.shown_x, g.x));
    const f32 left = (whole > width ? width - whole : 0.0f) + g.shown_x;
    const f32 middle = above + (tall - above - below) * 0.5f + g.y;

    // Which line is under the pointer.
    u32 hot = k_nowhere;
    if (s.hovered) {
        ui::track_mouse();
        const f32 x = (ui::input().mouse_x - s.rect.x0) / k - left, y = (ui::input().mouse_y - s.rect.y0) / k - middle;
        f32 best = 9;
        for (u32 i = 0; i < g.map.line_count; ++i)
            if (const f32 d = away_from(way_of(graph, g.map.lines[i]), x, y); d < best) {
                best = d;
                hot = g.map.lines[i].line;
            }
    }

    Look* look = static_cast<Look*>(ui::frame_alloc(sizeof(Look), alignof(Look)));
    ui::Style all;
    all.floating = true;
    all.w = all.h = ui::pct(100);
    ui::canvas(all, paint_map, look, 0, "map_lines");

    const auto name_at = [&](Str name, u32 of, f32 x, f32 y, bool sent) { // a branch, to press for what can be done with it
        ui::push_id(hash_str(name));
        const u64 one = ui::make_id("name");
        const ui::Signal on = ui::interact(one);
        const ui::Focus focus = ui::focusable(one);
        ui::Style place;
        place.floating = true;
        place.offset_x = left + x;
        place.offset_y = middle + y;
        place.ring = focus.visible ? ui::Ring::Outside : ui::Ring::None;
        ui::begin(place, one, "branch_name");
        ui::access_describe(AccessRole::Button, name);
        branch_plate(name, branch_color(r->color, graph.lines[of].color), sent, g.hot != k_nowhere && g.hot != of ? 0.35f : 1.0f);
        ui::end();
        if (on.hovered) {
            hot = of;
            ui::set_cursor(ui::Cursor::Hand);
        }
        const bool pressed = on.clicked || (focus.keys && ui::key_struck(Key::Enter));
        ui::pop_id();
        if (pressed && branch_named(r->past, name)) open_menu(name, on.rect);
    };
    // The names: of a branch that is alive after its end, of one that came back over it.
    for (u32 i = 0; i < g.map.line_count; ++i) {
        const MapLine& l = g.map.lines[i];
        const GraphLine& line = graph.lines[l.line];
        if (!line.name.len) continue;
        const f32 y = static_cast<f32>(l.level) * k_level;
        const bool ended = l.level && l.back > 0;
        const Branch* b = branch_named(r->past, line.name);
        name_at(line.name, l.line, !l.level ? max_of(-left + 16, min_of(l.first, l.last)) : ended ? l.first : l.last + 16, !l.level || ended ? y - 34 : y - 10,
                b && b->server && graph.commits[line.tip].sent);
    }
    // And of those with nothing of their own yet, or not any more: under the commit where they are, on the line of another.
    struct {
        f32 x0, x1, y;
    } taken[24];
    u32 taken_count = 0;
    for (u32 i = 0; i < graph.count; ++i) {
        const GraphCommit& c = graph.commits[i];
        if (!c.ref_count || g.map.x[i] < 0) continue;
        for (u32 n = 0; n < c.ref_count; ++n) {
            const GraphRef& ref = c.refs[n];
            const Branch* b = ref.kind == RefKind::Tag ? nullptr : branch_named(r->past, ref.name);
            if (!b || b->quiet || (ref.kind == RefKind::Remote && b->local) || taken_count == CELERE_ARRAY_COUNT(taken)) continue;
            bool named = false;
            for (u32 l = 0; l < g.map.line_count && !named; ++l) named = str_eq(graph.lines[g.map.lines[l].line].name, ref.name);
            if (named) continue;
            ui::TextStyle words;
            words.font = t.font_medium;
            words.size = 12;
            const f32 wide = ui::measure_text(ref.name, words).width / k + (b->server ? 43.0f : 16.0f), x = g.map.x[i] - 8;
            f32 y = static_cast<f32>(level_of(c.line)) * k_level + 14;
            for (u32 o = 0; o < taken_count; ++o)
                if (x < taken[o].x1 + 6 && x + wide + 6 > taken[o].x0 && taken[o].y == y) {
                    y += 24;
                    o = ~0u; // from the first again
                }
            taken[taken_count++] = {x, x + wide, y};
            name_at(ref.name, c.line, x, y, b->server);
        }
    }
    if (hot != k_nowhere && s.hovered) {
        ui::set_cursor(ui::Cursor::Hand);
        const f32 moved = std::fabs(ui::input().mouse_x - g.grab_x) + std::fabs(ui::input().mouse_y - g.grab_y);
        const Str name = graph.lines[hot].name;
        if (s.clicked && moved < 5 * k && branch_named(r->past, name)) open_menu(name, ui::Rect{ui::input().mouse_x, ui::input().mouse_y, ui::input().mouse_x + 1, ui::input().mouse_y + 6 * k});
    }
    const f32 tip = graph.lines[0].tip < graph.count ? g.map.x[graph.lines[0].tip] : -1;
    for (u32 i = 0; i < work_count && tip >= 0; ++i) {
        ui::Style place;
        place.floating = true;
        place.dir = ui::Dir::Row;
        place.gap = 7;
        place.cross = ui::Align::Baseline;
        place.offset_x = left + tip + 74;
        place.offset_y = middle + (static_cast<f32>(i) - static_cast<f32>(work_count - 1) * 0.5f) * 26 - 9;
        ui::begin(place, 0, "map_work");
        if (works[i].works) working_sign(branch_color(r->color, 0));
        ui::TextStyle words;
        words.font = t.font_medium;
        ui::text(works[i].name, words);
        ui::end();
    }
    ui::end();

    bool over = false;
    quiet_ones(r, width, &over);
    const u32 was = g.hot;
    if (hot != k_nowhere) g.hot = hot;
    const f32 fade = ui::animate(ui::make_id("map_fade"), 0, hot != k_nowhere && g.map.line_count > 1 ? 1.0f : 0.0f, 16.0f);
    if (hot == k_nowhere && fade <= 0) g.hot = k_nowhere;
    if (was != g.hot) app::request_frame();
    *look = {&graph, left, middle, {}, t.well, 0.78f * fade, work_count};
    for (u32 i = 0; i < k_line_colors; ++i) look->colors[i] = branch_color(r->color, i);

    if (ui::begin_popup(ui::make_id("branch_menu"), g.chosen_at, 200)) {
        if (const Branch* b = branch_named(r->past, g.chosen)) branch_menu(m, r, *b);
        ui::end_popup();
    }
}

void map_page_close() {
    if (g.arena.base) arena_destroy(&g.arena);
    g = State{};
}

} // namespace orbit
