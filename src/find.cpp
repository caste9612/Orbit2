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
    bool replacing = false, to_with = false; // the second row; the keyboard goes there
    char with[256] = "";
};
Find g;

// The line to go to. While its number is written the text is already there; left with Esc, it comes back to where it was.
struct Line {
    edit::Document* of = nullptr; // none: it is closed
    char number[12] = "", gone[12] = "";
    edit::Caret caret;
    f64 scroll = 0;
    bool opens = false;
};
Line g_line;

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

// The one that is selected becomes the other text, and one goes to the next. None is: to the next, and it is seen before it is changed.
void replace_one(edit::Document* d) {
    const i32 at = one_at(*d);
    if (at < 0) {
        find_step(1);
        return;
    }
    edit::finder_replace(g.finder, d, at, g.with);
    g.from = d->caret.at;
    g.jumps = true; // as soon as the places are known again
    app::request_frame();
}

void replace_all(edit::Document* d) {
    const u32 count = g.valid ? edit::finder_replace_all(g.finder, d, g.with) : 0;
    if (!count) return;
    char said[64];
    format(said, sizeof(said), count == 1 ? "Uno cambiato" : "%u cambiati", count);
    ui::toast(said);
    app::request_frame();
}

// "Aa": a capital letter is another letter. Lit when it is on.
void case_switch() {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("case");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::tooltip("Maiuscole e minuscole sono diverse");
    ui::Style box;
    box.w = box.h = ui::px(26);
    box.main = ui::Align::Center;
    box.cross = ui::Align::Center;
    box.bg = g.finder.match_case ? t.control_active : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    box.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(box, id, "case");
    ui::access_describe(AccessRole::CheckBox, "Maiuscole e minuscole", {}, g.finder.match_case ? Access_Checked : 0);
    ui::TextStyle letters;
    letters.color = g.finder.match_case ? t.text : t.text_muted;
    ui::text("Aa", letters);
    ui::end();
    if (!s.clicked && !(f.keys && ui::key_struck(Key::Enter))) return;
    g.finder.match_case = !g.finder.match_case;
    app::request_frame();
}

ui::Style strip_style() {
    ui::Style strip;
    strip.dir = ui::Dir::Row;
    strip.w = ui::grow();
    strip.h = ui::px(k_strip);
    strip.pad = ui::Edges{8, 0, 3, 0};
    strip.gap = 2;
    strip.cross = ui::Align::Baseline;
    strip.bg = ui::theme().surface;
    return strip;
}

} // namespace

void line_open(edit::Document* d) {
    g.open = false;
    g_line = Line();
    g_line.of = d;
    g_line.caret = d->caret;
    g_line.scroll = d->scroll_y;
    g_line.opens = true;
    app::request_frame();
}

bool line_strip(edit::Document* d, bool* leaves) {
    if (g_line.of != d) g_line.of = nullptr; // another sheet has come in front
    if (!g_line.of) return false;
    ui::begin(strip_style(), 0, "line_strip");
    ui::push_id(ui::make_id("line"));
    const u64 field = ui::make_id("##line");
    if (g_line.opens) ui::set_focus(field, true);
    ui::Style place;
    place.w = ui::px(90);
    ui::begin(place, 0, "line_field");
    ui::text_field("##line", g_line.number, sizeof(g_line.number), "Riga");
    ui::access_describe(AccessRole::Edit, "Vai alla riga", Str(g_line.number));
    const Key ended = ui::field_ended();
    ui::end();
    const bool here = ui::focus() == field || g_line.opens;
    g_line.opens = false;
    char all[32];
    format(all, sizeof(all), "di %u", d->buffer.line_count);
    ui::Style room;
    room.pad = ui::pad(6, 0);
    ui::begin(room, 0, "lines");
    ui::text(ui::frame_str(all), ui::status_style());
    ui::end();
    ui::spacer();
    const bool closed = ui::icon_button(ui::Icon::Close, "close");
    ui::pop_id();
    if (ended != Key::Escape && !str_eq(g_line.number, g_line.gone)) {
        format(g_line.gone, sizeof(g_line.gone), "%s", g_line.number);
        u32 line = 0;
        for (const char* c = g_line.number; *c; ++c)
            if (*c >= '0' && *c <= '9') line = min_of(line * 10 + static_cast<u32>(*c - '0'), d->buffer.line_count);
        if (line) ui::editor_go_to_line(d, line - 1);
        app::request_frame();
    }
    ui::end();
    if (ended == Key::Escape) { // as it was
        d->caret = g_line.caret;
        d->scroll_y = g_line.scroll;
    }
    *leaves = ended == Key::Enter || ended == Key::Escape || closed;
    if (*leaves || !here) g_line.of = nullptr; // a click elsewhere: one has come to where one wanted
    return here && !*leaves;
}

void find_open(edit::Document* d, bool replacing) {
    g_line.of = nullptr;
    g.replacing = replacing;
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
    // The fields one under the other, and beside each what can be done with it: so Tab goes from what is looked for to what is
    // to take its place, and not through the arrows.
    ui::Style both;
    both.dir = ui::Dir::Row;
    both.w = ui::grow();
    both.bg = ui::theme().surface;
    ui::begin(both, 0, "find_strip");
    ui::push_id(ui::make_id("find"));
    ui::Style column;
    const bool roomy = width > 345; // else the switch of the capital letters is in the second row
    column.w = ui::px(clamp(width - (roomy ? 256.0f : width > 300 ? 228.0f : 144.0f), 90.0f, 280.0f));
    ui::begin(column, 0, "fields");
    ui::Style place = strip_style();
    place.pad = ui::Edges{8, 0, 0, 0};
    ui::begin(place, 0, "find_field");
    const u64 field = ui::make_id("##find"), other = ui::make_id("##with");
    if (g.opens) ui::set_focus(field, true); // what is there is selected: another word takes its place
    g.opens = false;
    ui::text_field("##find", g.finder.needle, sizeof(g.finder.needle), "Cerca");
    ui::access_describe(AccessRole::Edit, "Cerca nel testo", Str(g.finder.needle));
    const Key ended = ui::field_ended();
    ui::end();
    Key done = Key::Unknown;
    if (g.replacing) {
        ui::begin(place, 0, "replace_field");
        if (g.to_with) ui::set_focus(other, true);
        ui::text_field("##with", g.with, sizeof(g.with), roomy ? "Sostituisci con" : "Con");
        ui::access_describe(AccessRole::Edit, "Sostituisci con", Str(g.with));
        done = ui::field_ended();
        ui::end();
    }
    g.to_with = false;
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
    const bool any = g.valid && g.finder.count && g.finder.needle[0];
    if (done == Key::Enter) {
        if (any) replace_one(d);
        ui::set_focus(other);
    }

    column.w = ui::grow();
    ui::begin(column, 0, "actions");
    ui::begin(strip_style(), 0, "find_actions");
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
    if (ui::icon_button(ui::Icon::ArrowUp, "up", {.enabled = any})) find_step(-1);
    ui::tooltip("Prima (Maiusc Invio)");
    if (ui::icon_button(ui::Icon::ArrowDown, "down", {.enabled = any})) find_step(1);
    ui::tooltip("Dopo (Invio)");
    ui::spacer();
    if (roomy) case_switch();
    if (ui::icon_button(ui::Icon::Edit, "replacing")) {
        g.replacing = !g.replacing;
        g.to_with = g.replacing;
        app::request_frame();
    }
    ui::tooltip("Sostituisci (Ctrl H)");
    *closed = ui::icon_button(ui::Icon::Close, "close") || ended == Key::Escape || done == Key::Escape;
    ui::end();
    if (g.replacing) {
        ui::begin(strip_style(), 0, "replace_actions");
        if (ui::button("Uno", ui::ButtonKind::Ghost, any)) replace_one(d);
        ui::tooltip("Cambia questo e vai al prossimo (Invio)");
        if (ui::button("Tutti", ui::ButtonKind::Ghost, any)) replace_all(d);
        if (!roomy) {
            ui::spacer();
            case_switch();
        }
        ui::end();
    }
    ui::end();
    const bool here = ui::focus() == field || (g.replacing && ui::focus() == other);
    ui::pop_id();
    ui::end();
    if (*closed) g.open = false;
    return here && !*closed;
}

void find_close() {
    edit::finder_destroy(&g.finder);
    edit::finder_destroy(&g.everywhere);
    g_line = Line();
    g.open = false;
}

} // namespace orbit
