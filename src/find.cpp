#include "find.h"

namespace orbit {
namespace {

constexpr f32 k_strip = 34;

struct Find {
    edit::Finder finder;
    edit::Finder everywhere;      // find_light
    edit::Document* of = nullptr; // the text it was opened on
    char typed[256] = "";         // what the last jump was for
    bool open = false, opens = false;
    bool jumps = false;           // something else has been written: to the first one from where one was
    u32 from = 0;
    i32 step = 0;
    bool valid = false;           // the places are those of this very text
};
Find g;

u32 selected_from(const edit::Document& d) { return min_of(d.caret.at, d.caret.anchor); }
u32 selected_to(const edit::Document& d) { return max_of(d.caret.at, d.caret.anchor); }

i32 one_at(const edit::Document& d) { // the place that is selected, if what is selected is one
    if (!g.valid || !g.finder.count || selected_to(d) - selected_from(d) != g.finder.needle_len) return -1;
    const i32 at = edit::finder_step(g.finder, selected_from(d), 1);
    return at >= 0 && g.finder.hits[at] == selected_from(d) ? at : -1;
}

void go_to(edit::Document* d, i32 which) {
    if (which < 0) return;
    ui::editor_select(d, g.finder.hits[which], g.finder.hits[which] + g.finder.needle_len);
    app::request_frame(); // what is around the text goes by where one is
}

} // namespace

void find_open(edit::Document* d) {
    g.opens = g.open = true;
    g.of = d;
    g.from = selected_from(*d);
    const u32 length = selected_to(*d) - selected_from(*d);
    if (length && length < sizeof(g.finder.needle) && edit::buffer_line_of(d->buffer, selected_from(*d)) == edit::buffer_line_of(d->buffer, selected_to(*d))) {
        Scratch scratch;
        format(g.finder.needle, sizeof(g.finder.needle), "%s", edit::buffer_range(d->buffer, selected_from(*d), selected_to(*d), scratch.arena));
        format(g.typed, sizeof(g.typed), "%s", g.finder.needle); // it is there already
    }
    app::request_frame();
}

bool find_is_open() { return g.open; }

void find_step(i32 by) {
    g.step = by;
    app::request_frame();
}

void find_light(Str words) { format(g.everywhere.needle, sizeof(g.everywhere.needle), "%s", words); }

void find_look(edit::Document* d, ui::EditorLook* look, ui::EditorInput* in, ui::Color color) {
    g.valid = edit::finder_update(&g.finder, g.open ? d : nullptr);
    if (edit::finder_update(&g.everywhere, !g.open && g.everywhere.needle[0] ? d : nullptr)) {
        look->found = color;
        in->finder = &g.everywhere;
        in->current_hit = -1; // (it is the one that is selected)
    }
    if (!g.open) return;
    if (g.of != d) { // another sheet: the places are lit there too, and one goes when one asks
        g.of = d;
        g.from = selected_from(*d);
    }
    if (g.valid && (g.jumps || g.step)) {
        if (g.jumps) go_to(d, edit::finder_step(g.finder, g.from, 1));
        else go_to(d, edit::finder_step(g.finder, g.step > 0 && one_at(*d) >= 0 ? selected_from(*d) + 1 : selected_from(*d), g.step));
        g.jumps = false;
        g.step = 0;
    }
    if (!g.finder.needle[0]) g.jumps = false, g.step = 0;
    look->found = color;
    in->finder = g.valid ? &g.finder : nullptr;
    in->current_hit = one_at(*d);
}

bool find_strip(edit::Document* d, f32 width, bool* closed) {
    if (!g.open) return false;
    const ui::Theme& t = ui::theme();
    ui::Style strip;
    strip.dir = ui::Dir::Row;
    strip.w = ui::grow();
    strip.h = ui::px(k_strip);
    strip.pad = ui::Edges{8, 0, 3, 0};
    strip.gap = 2;
    strip.cross = ui::Align::Baseline;
    strip.bg = t.surface;
    ui::begin(strip, 0, "find_strip");
    ui::push_id(ui::make_id("find"));
    ui::Style place;
    place.w = ui::px(clamp(width - (width > 300 ? 200.0f : 116.0f), 90.0f, 280.0f));
    ui::begin(place, 0, "find_field");
    const u64 field = ui::make_id("##find");
    if (g.opens) ui::set_focus(field, true); // what is there is selected: another word takes its place
    g.opens = false;
    ui::text_field("##find", g.finder.needle, sizeof(g.finder.needle), "Cerca");
    ui::access_describe(AccessRole::Edit, "Cerca nel testo", Str(g.finder.needle));
    const Key ended = ui::field_ended();
    ui::end();
    if (ended != Key::Escape && !str_eq(g.typed, g.finder.needle)) {
        format(g.typed, sizeof(g.typed), "%s", g.finder.needle);
        g.jumps = true;
        app::request_frame();
    }
    if (ended == Key::Enter) {
        i32 by = 1;
        const ui::Input& in = ui::input();
        for (u32 i = 0; i < in.key_count; ++i)
            if (in.keys[i].key == Key::Enter && (in.keys[i].mods & Mod_Shift)) by = -1;
        find_step(by);
        ui::set_focus(field);
    }
    if (g.finder.needle[0] && g.valid && width > 300) {
        ui::Style room;
        room.w = ui::px(84);
        room.pad = ui::pad(6, 0);
        room.cross = ui::Align::End;
        ui::begin(room, 0, "found");
        const i32 at = one_at(*d);
        const ui::TextStyle words = ui::status_style();
        if (!g.finder.total) ui::text("nessuno", words);
        else if (at >= 0) ui::textf(words, "%d di %u", at + 1, g.finder.total);
        else ui::textf(words, "%u", g.finder.total);
        ui::end();
    }
    const bool any = g.valid && g.finder.count;
    if (ui::icon_button(ui::Icon::ArrowUp, "up", {.enabled = any})) find_step(-1);
    ui::tooltip("Prima (Maiusc Invio)");
    if (ui::icon_button(ui::Icon::ArrowDown, "down", {.enabled = any})) find_step(1);
    ui::tooltip("Dopo (Invio)");
    ui::spacer();
    *closed = ui::icon_button(ui::Icon::Close, "close") || ended == Key::Escape;
    const bool here = ui::focus() == field;
    ui::pop_id();
    ui::end();
    if (*closed) g.open = false;
    return here && !*closed;
}

void find_close() {
    edit::finder_destroy(&g.finder);
    edit::finder_destroy(&g.everywhere);
    g.open = false;
}

} // namespace orbit
