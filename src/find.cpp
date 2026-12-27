#include "find.h"

#include "celere/term/select.h"

namespace orbit {
namespace {

constexpr u32 k_nowhere = ~0u, k_most_found = 20000;
constexpr u32 k_covered = 3; // rows, by the strip

struct Find {
    u32 slot = k_nowhere;
    bool opens = false;
    char words[200] = "", looked_for[200] = "";
    term::Place at; // the one the user is at: found again by its place when others come and go
    i32 step = 0;
    u32 count = 0, now = 0;
};
Find g;
term::Span g_found[k_most_found]; // no memory until something is found

} // namespace

void find_ask(u32 slot, Str words) {
    if (g.slot != slot) g.looked_for[0] = 0;
    g.slot = slot;
    g.opens = true;
    bool one_line = words.len > 0 && words.len < sizeof(g.words);
    for (usize i = 0; i < words.len; ++i) one_line = one_line && words.ptr[i] != '\n';
    if (one_line) format(g.words, sizeof(g.words), "%s", words);
    app::request_frame();
}

void find_close() {
    g.slot = k_nowhere;
    g.looked_for[0] = 0;
}

bool find_in(u32 slot) { return g.slot == slot; }

void find_step(i32 by) {
    g.step = by;
    app::request_frame();
}

void find_look(u32 slot, term::Terminal* t, ui::TerminalState* view, ui::TerminalDesc* look, ui::Color color) {
    if (g.slot != slot) return;
    const term::Screen* screen = term::terminal_lock(t); // (a third of a millisecond for all the lines there can be)
    g.count = min_of(term::find_all(screen, g.words, g_found, k_most_found), k_most_found);
    term::terminal_unlock(t);
    const bool others = !str_eq(g.words, g.looked_for);
    if (others) format(g.looked_for, sizeof(g.looked_for), "%s", g.words);
    if (!g.count) return;
    if (others) { // the last one that is in view or above it
        const f64 end = view->following ? 1e18 : view->line + view->wanted_rows;
        g.now = g.count - 1;
        while (g.now && static_cast<f64>(g_found[g.now].from.line) >= end) --g.now;
    } else {
        u32 first = 0, beyond = g.count; // where the one of before is now, or what is there in its place
        while (first < beyond) {
            const u32 middle = first + (beyond - first) / 2;
            if (term::place_before(g_found[middle].from, g.at)) first = middle + 1;
            else beyond = middle;
        }
        g.now = min_of(first, g.count - 1);
        if (g.step) g.now = (g.now + (g.step > 0 ? 1 : g.count - 1)) % g.count;
    }
    if (others || g.step) ui::terminal_show(view, g_found[g.now].from, k_covered);
    g.step = 0;
    g.at = g_found[g.now].from;
    ui::TerminalColors* colors = static_cast<ui::TerminalColors*>(ui::frame_alloc(sizeof(ui::TerminalColors)));
    *colors = ui::terminal_colors(ui::theme());
    colors->found = color;
    look->colors = colors;
    look->found = g_found;
    look->found_count = g.count;
    look->found_now = static_cast<i32>(g.now);
}

bool find_strip(u32 slot, f32 width) {
    if (g.slot != slot) return false;
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("find_strip");
    ui::interact(id); // what is under it is not touched
    ui::Style strip;
    strip.floating = true;
    strip.anchor_x = strip.pivot_x = 1;
    strip.offset_x = -18; // the bar of the lines stays free
    strip.offset_y = 8;
    strip.dir = ui::Dir::Row;
    strip.w = ui::px(clamp(width - 36, 150.0f, 340.0f));
    strip.h = ui::px(36);
    strip.pad = ui::Edges{5, 0, 5, 0};
    strip.gap = 2;
    strip.cross = ui::Align::Center;
    strip.bg = t.popup;
    strip.border = 1;
    strip.border_color = t.popup_border;
    ui::begin(strip, id, "find_strip");
    ui::push_id(id);
    const u64 field = ui::make_id("##find");
    if (g.opens) {
        ui::set_focus(field, true);
        g.opens = false;
    }
    ui::text_field("##find", g.words, sizeof(g.words), "Cerca");
    ui::access_describe(AccessRole::Edit, "Cerca nel terminale", Str(g.words));
    const Key ended = ui::field_ended();
    const bool wide = width > 300;
    if (ended == Key::Enter) {
        const ui::Input& in = ui::input();
        g.step = -1;
        for (u32 i = 0; i < in.key_count; ++i)
            if (in.keys[i].key == Key::Enter && (in.keys[i].mods & Mod_Shift)) g.step = 1;
        ui::set_focus(field);
        app::request_frame();
    }
    if (g.words[0] && wide) {
        ui::Style room;
        room.w = ui::px(84);
        room.pad = ui::pad(6, 0);
        room.cross = ui::Align::End;
        ui::begin(room, 0, "found");
        ui::TextStyle words = ui::status_style();
        if (!g.count) ui::text("nessuno", words);
        else ui::textf(words, "%u di %u%s", g.now + 1, g.count, g.count == k_most_found ? "+" : "");
        ui::end();
    }
    if (ui::icon_button(ui::Icon::ArrowUp, "up", {.enabled = g.count > 0})) find_step(-1);
    ui::tooltip("Prima (Invio)");
    if (ui::icon_button(ui::Icon::ArrowDown, "down", {.enabled = g.count > 0})) find_step(1);
    ui::tooltip("Dopo (Maiusc Invio)");
    const bool close = ui::icon_button(ui::Icon::Close, "close") || ended == Key::Escape;
    ui::pop_id();
    ui::end();
    if (close) find_close();
    return close;
}

} // namespace orbit
