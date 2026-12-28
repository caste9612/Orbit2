#include "lettering.h"

#include "signs.h"

#include <cmath>

namespace orbit {
namespace {

constexpr u32 k_most_fonts = 200;
constexpr f32 k_row = 34;
constexpr const char* k_of_the_theme = "Cascadia Mono"; // with nothing chosen, where it is installed

struct Fonts {
    Arena arena;
    Str* names = nullptr; // the job's until it is done
    u32 count = 0;
    JobHandle reading;
    bool going = false, ready = false, opens = false;
    bool of_files = false; // the page in front
    ui::ListState rows;
};
Fonts g;

void read_fonts(void*) {
    g.arena = arena_create(CELERE_MB(1));
    g.count = min_of(gfx::text_fonts_fixed(&g.arena, &g.names), k_most_fonts);
}

gfx::FontId font_of(Str family, i32 weight = 400) {
    char list[128];
    format(list, sizeof(list), "%s, Cascadia Mono, Consolas", family);
    return app::font(list, weight);
}

void one_font(u32 at) {
    const Str name = g.names[at];
    const ui::ListRow row = ui::list_row(at, {.pad = ui::pad(12, 0), .cross = ui::Align::Baseline, .cut = false, .name = name, .kind = "font"});
    ui::TextStyle words;
    words.font = font_of(name);
    words.size = 14;
    words.ellipsis = true;
    words.color = row.selected ? ui::theme().text : ui::theme().text_muted;
    ui::text(name, words);
}

// What there is to be compared: signs that look like each other, and what a terminal has in it (a prompt, a drawing made
// of lines), or a file (a title, a piece of code).
void sample(const Lettering& l, bool of_files) {
    const ui::Theme& t = ui::theme();
    ui::Style well;
    well.w = well.h = ui::grow();
    well.bg = t.well;
    well.pad = ui::pad(14, 12);
    well.clip = true;
    ui::begin(well, 0, "sample");
    ui::TextStyle words;
    words.size = static_cast<f32>(l.size);
    if (of_files) {
        words.font = lettering_heavier(l);
        ui::text("# Tema chiaro", words);
    }
    words.font = lettering_font(l);
    ui::text(of_files ? Str("Aggiungi un tema chiaro alla barra.\n\nif (i.tema == Scelta::Chiaro) {\n    return tema_chiaro();\n}") : Str("> Aggiungi un tema chiaro\n\n\xE2\x97\x8F Write(src/tema.cpp)\n  Wrote 24 lines"), words);
    ui::text("\nil1I|  O0o  {}[]()  ;:.,\n\xC3\xA0\xC3\xA8\xC3\xA9\xC3\xAC\xC3\xB2\xC3\xB9  =>  !=  ->  &&", words);
    if (!of_files) ui::text("\xE2\x94\x8C\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x90\n\xE2\x94\x94\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x98", words);
    ui::end();
}

} // namespace

gfx::FontId lettering_font(const Lettering& l) { return l.family[0] ? font_of(l.family) : ui::theme().font_mono; }

gfx::FontId lettering_heavier(const Lettering& l) { return font_of(l.family[0] ? Str(l.family) : Str(k_of_the_theme), 600); }

bool lettering_zoom(Lettering* l, i32 by) {
    const u32 size = by ? static_cast<u32>(clamp(static_cast<i32>(l->size) + by, static_cast<i32>(k_smallest_text), static_cast<i32>(k_largest_text))) : k_text_size;
    if (size == l->size) return false;
    l->size = size;
    app::request_frame();
    return true;
}

void settings_ask(bool of_files) {
    g.opens = true;
    g.of_files = of_files;
    app::request_frame();
    if (g.going || g.ready) return;
    g.going = true;
    g.reading = job_start(read_fonts, nullptr);
}

bool settings_dialog(Lettering* terminals, Lettering* files, f32 height) {
    const bool arrive = g.going && job_done(g.reading);
    if (arrive) {
        g.going = false;
        g.ready = true;
    }
    if (g.opens) ui::open_dialog("settings");
    if (!ui::begin_dialog("settings", "Impostazioni", {.width = 620, .can_leave = true})) {
        g.opens = false;
        return false;
    }
    ui::Style pages;
    pages.dir = ui::Dir::Row;
    pages.w = ui::grow();
    pages.h = ui::px(28);
    pages.gap = 18;
    ui::begin(pages, 0, "pages");
    bool turned = g.opens || arrive; // the one in use is to be in view
    const Str k_pages[] = {"Terminali", "File e appunti"};
    for (u32 i = 0; i < 2; ++i)
        if (page_tab(k_pages[i], g.of_files == (i == 1), ui::theme().text) && g.of_files != (i == 1)) {
            g.of_files = i == 1;
            turned = true;
        }
    if (ui::key_struck(Key::Tab, Mod_Ctrl) || ui::key_struck(Key::Tab, Mod_Ctrl | Mod_Shift)) {
        g.of_files = !g.of_files;
        turned = true;
    }
    ui::end();
    Lettering* l = g.of_files ? files : terminals;
    const Lettering before = *l;
    if (ui::key_pressed(Key::Plus, Mod_Ctrl)) lettering_zoom(l, 1); // (the shortcuts of the window are silent behind a dialog)
    if (ui::key_pressed(Key::Minus, Mod_Ctrl)) lettering_zoom(l, -1);
    if (ui::key_struck(Key::Num0, Mod_Ctrl)) lettering_zoom(l, 0);
    const Str chosen = l->family[0] ? Str(l->family) : Str(k_of_the_theme);
    i32 at = -1;
    for (u32 i = 0; g.ready && i < g.count; ++i)
        if (str_eq(g.names[i], chosen)) at = static_cast<i32>(i);

    ui::Style both;
    both.dir = ui::Dir::Row;
    both.w = ui::grow();
    both.h = ui::px(k_row * clamp(std::floor((height - 230) / k_row), 3.0f, 9.0f));
    both.gap = 12;
    ui::begin(both, 0, "both");
    ui::Style list;
    list.w = ui::px(236);
    list.h = ui::grow();
    list.bg = ui::theme().well;
    constexpr const char* k_list = "Caratteri##fonts";
    if (turned || !ui::focus()) ui::set_focus(ui::make_id(k_list)); // a click on something else takes it away: the arrows stay of the list
    if (at >= 0 && turned) ui::scroll_to(k_list, static_cast<f64>(at) * k_row, static_cast<f64>(at + 1) * k_row);
    g.rows.selected = at;
    ui::begin_list(k_list, g.ready ? g.count : 0, k_row, &g.rows, list, {.hover = ui::theme().control});
    for (u32 i = g.rows.first; i < g.rows.last; ++i) one_font(i); // (a font is opened when it is seen)
    ui::end_list();
    const i32 to = g.rows.selected;
    sample(*l, g.of_files);
    ui::end();
    if (to >= 0 && to != at) format(l->family, sizeof(l->family), "%s", str_eq(g.names[to], k_of_the_theme) ? Str() : g.names[to]);

    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.gap = 6;
    foot.cross = ui::Align::Baseline;
    ui::begin(foot, 0, "size");
    if (ui::icon_button(ui::Icon::Remove, "smaller", {.enabled = l->size > k_smallest_text})) lettering_zoom(l, -1);
    ui::tooltip("Pi\xC3\xB9 piccolo (Ctrl \xE2\x88\x92)");
    ui::TextStyle number;
    number.font = ui::theme().font_mono;
    ui::textf(number, "%2u", l->size);
    if (ui::icon_button(ui::Icon::Add, "larger", {.enabled = l->size < k_largest_text})) lettering_zoom(l, 1);
    ui::tooltip("Pi\xC3\xB9 grande (Ctrl +)");
    ui::spacer();
    if (ui::button("Come all'inizio", ui::ButtonKind::Ghost, l->family[0] || l->size != k_text_size)) *l = Lettering{};
    if (ui::dialog_key(Key::Enter) || g.rows.entered >= 0) ui::close_dialog(); // as good a way as Esc: what has been chosen is already so
    ui::end();
    ui::end_dialog();
    g.opens = false;
    return l->size != before.size || !str_eq(l->family, before.family);
}

void lettering_close() {
    if (g.going) job_wait(g.reading);
    g.going = false;
    if (g.arena.base) arena_destroy(&g.arena);
    g.ready = false;
}

void lettering_invent(const char* const* families, u32 count) {
    g.arena = arena_create(CELERE_MB(1));
    g.names = push_array<Str>(&g.arena, count);
    for (u32 i = 0; i < count; ++i) g.names[i] = Str(families[i]);
    g.count = count;
    g.ready = true;
}

} // namespace orbit
