#include "theme_page.h"

#include "signs.h"

#include "celere/core/text.h"

#include <cmath>

namespace orbit {
namespace {

constexpr const char* k_part_names[] = {"Terminali e file", "Pannelli", "Barre", "Testo", "Testo accanto", "Ti aspetta"};
static_assert(CELERE_ARRAY_COUNT(k_part_names) == k_parts);

struct State {
    LookChoice before; // as it was when the page was opened
    LookPart part = LookPart::Ground;
    char hex[12] = "";
    u32 hex_of = ~0u; // the colour those letters are of
};
State g;

ui::Color of(const Palette& p, LookPart part) { return gfx::hex(p.of[static_cast<u32>(part)]); }
ui::Color waits_ink(const Palette& p) {
    const u32 waits = p.of[static_cast<u32>(LookPart::Waits)];
    return colors_apart(waits, 0x1A1204) >= colors_apart(waits, 0xFFFFFF) ? gfx::hex(0x1A1204) : gfx::hex(0xFFFFFF);
}
bool same_look(const LookChoice& a, const LookChoice& b) { return a.mine == b.mine && (a.mine || a.ready == b.ready) && a.has_mine == b.has_mine && a.own == b.own; }

// ---- a small window ----

void paint_tile(void* user, gfx::DrawList* list, ui::Rect r) {
    const Palette& p = *static_cast<const Palette*>(user);
    const f32 w = gfx::rect_w(r), h = gfx::rect_h(r);
    const auto part = [&](f32 x0, f32 y0, f32 x1, f32 y1, ui::Color color) {
        const auto whole = [](f32 v) { return std::floor(v + 0.5f); };
        gfx::draw_rect(list, ui::Rect{whole(r.x0 + w * x0), whole(r.y0 + h * y0), whole(r.x0 + w * x1), whole(r.y0 + h * y1)}, color);
    };
    const ui::Color text = of(p, LookPart::Text), muted = of(p, LookPart::Muted);
    part(0, 0, 1, 1, of(p, LookPart::Ground));
    part(0, 0, 0.3f, 1, of(p, LookPart::Panel));
    part(0, 0, 1, 0.2f, of(p, LookPart::Bar));
    part(0.07f, 0.34f, 0.22f, 0.39f, text);
    part(0.07f, 0.5f, 0.2f, 0.55f, muted);
    part(0.07f, 0.66f, 0.24f, 0.71f, muted);
    part(0.38f, 0.34f, 0.72f, 0.39f, text);
    part(0.38f, 0.5f, 0.6f, 0.55f, muted);
    part(0.38f, 0.72f, 0.58f, 0.85f, of(p, LookPart::Waits));
}

bool tile(Str name, const Palette& p, bool chosen) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id(name);
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::Style all;
    all.gap = 6;
    all.w = ui::grow();
    ui::begin(all, id, "theme");
    ui::access_describe(AccessRole::RadioButton, name, {}, static_cast<u16>(chosen ? Access_Selected : 0));
    ui::Style frame;
    frame.w = ui::grow();
    frame.pad = ui::pad(2, 2);
    frame.border = 1;
    frame.border_color = chosen ? t.text : gfx::mix(t.border, t.border_hot, s.hovered ? 1.0f : 0.0f);
    frame.radius = t.radius;
    frame.ring = f.visible ? ui::Ring::Outside : ui::Ring::None;
    ui::begin(frame, 0, "theme_frame");
    Palette* const kept = static_cast<Palette*>(ui::frame_alloc(sizeof(Palette), alignof(Palette)));
    *kept = p;
    ui::Style picture;
    picture.w = ui::grow();
    picture.h = ui::px(52);
    ui::canvas(picture, paint_tile, kept, 0, "theme_picture");
    ui::end();
    ui::TextStyle words;
    words.color = chosen ? t.text : t.text_muted;
    if (chosen) words.font = t.font_medium;
    words.ellipsis = true;
    ui::text(name, words);
    ui::end();
    return s.clicked || (f.keys && (ui::key_struck(Key::Enter) || ui::key_struck(Key::Space)));
}

// ---- the one to click ----

// Opens a box that is a part: a click chooses it.
void begin_part(LookPart part, ui::Style style, const Palette& p) {
    const u64 id = ui::make_id(k_part_names[static_cast<u32>(part)]);
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    const bool chosen = g.part == part;
    if (chosen || s.hovered) {
        style.border = 1;
        style.border_color = gfx::fade(of(p, LookPart::Text), chosen ? 1.0f : 0.4f);
    }
    if (f.visible) style.ring = ui::Ring::Inside;
    ui::begin(style, id, "theme_part");
    ui::access_describe(AccessRole::RadioButton, k_part_names[static_cast<u32>(part)], {}, static_cast<u16>(chosen ? Access_Selected : 0));
    if (s.clicked || (f.keys && (ui::key_struck(Key::Enter) || ui::key_struck(Key::Space)))) {
        g.part = part;
        g.hex_of = ~0u;
        app::request_frame();
    }
}

void words_of(LookPart part, Str words, const Palette& p) {
    ui::Style place;
    place.pad = ui::pad(5, 3);
    begin_part(part, place, p);
    ui::TextStyle style;
    style.color = of(p, part);
    ui::text(words, style);
    ui::end();
}
void plain(Str words, ui::Color color) {
    ui::TextStyle style;
    style.color = color;
    ui::text(words, style);
}

void little_window(const Palette& p) {
    ui::Style window;
    window.w = window.h = ui::grow();
    window.border = 1;
    window.border_color = ui::theme().border;
    window.clip = true;
    ui::begin(window, 0, "little_window");
    ui::Style bar;
    bar.dir = ui::Dir::Row;
    bar.w = ui::grow();
    bar.h = ui::px(32);
    bar.pad = ui::pad(12, 0);
    bar.gap = 14;
    bar.cross = ui::Align::Center;
    bar.bg = of(p, LookPart::Bar);
    begin_part(LookPart::Bar, bar, p);
    orbit_sign(12, of(p, LookPart::Text));
    plain("Ledge", of(p, LookPart::Text));
    plain("Stilo", of(p, LookPart::Muted));
    ui::end();
    ui::Style body;
    body.dir = ui::Dir::Row;
    body.w = body.h = ui::grow();
    ui::begin(body, 0, "little_body");
    ui::Style panel;
    panel.w = ui::px(92);
    panel.h = ui::grow();
    panel.pad = ui::pad(12, 10);
    panel.gap = 7;
    panel.bg = of(p, LookPart::Panel);
    begin_part(LookPart::Panel, panel, p);
    plain("docs", of(p, LookPart::Text));
    plain("src", of(p, LookPart::Text));
    plain("tema.cpp", of(p, LookPart::Muted));
    ui::end();
    ui::Style ground;
    ground.w = ground.h = ui::grow();
    ground.pad = ui::pad(9, 9);
    ground.gap = 3;
    ground.bg = of(p, LookPart::Ground);
    begin_part(LookPart::Ground, ground, p);
    ui::Style plate;
    plate.pad = ui::pad(7, 2);
    plate.bg = of(p, LookPart::Waits);
    plate.radius = ui::theme().radius;
    begin_part(LookPart::Waits, plate, p);
    plain("ti aspetta", waits_ink(p));
    ui::end();
    words_of(LookPart::Text, "Il tema chiaro \xC3\xA8 pronto.", p);
    words_of(LookPart::Muted, "2 file, 12 min", p);
    ui::end();
    ui::end();
    ui::end();
}

// ---- the colours to choose from ----

struct Grid {
    u32 colors[k_tones][k_hues];
    i32 column, row; // the one in use, or -1
    ui::Color mark;
};
void paint_grid(void* user, gfx::DrawList* list, ui::Rect r) {
    const Grid& d = *static_cast<const Grid*>(user);
    const f32 w = gfx::rect_w(r) / static_cast<f32>(k_hues), h = gfx::rect_h(r) / static_cast<f32>(k_tones), gap = std::floor(ui::scale() + 0.5f);
    const auto place = [&](u32 column, u32 row) {
        return ui::Rect{std::floor(r.x0 + w * static_cast<f32>(column)), std::floor(r.y0 + h * static_cast<f32>(row)), std::floor(r.x0 + w * static_cast<f32>(column + 1)) - gap,
                        std::floor(r.y0 + h * static_cast<f32>(row + 1)) - gap};
    };
    if (d.column >= 0) {
        const ui::Rect p = place(static_cast<u32>(d.column), static_cast<u32>(d.row));
        gfx::draw_rect(list, ui::Rect{p.x0 - 2 * gap, p.y0 - 2 * gap, p.x1 + 2 * gap, p.y1 + 2 * gap}, d.mark);
    }
    for (u32 row = 0; row < k_tones; ++row)
        for (u32 column = 0; column < k_hues; ++column) gfx::draw_rect(list, place(column, row), gfx::hex(d.colors[row][column]));
}

bool grid(u32* color, bool light) {
    Grid* const d = static_cast<Grid*>(ui::frame_alloc(sizeof(Grid), alignof(Grid)));
    d->column = d->row = -1;
    d->mark = ui::theme().text;
    for (u32 row = 0; row < k_tones; ++row)
        for (u32 column = 0; column < k_hues; ++column) {
            d->colors[row][column] = suggested(g.part, light, column, row);
            if (d->colors[row][column] != *color || d->column >= 0) continue;
            d->column = static_cast<i32>(column);
            d->row = static_cast<i32>(row);
        }
    const u64 id = ui::make_id("colours");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    i32 column = d->column, row = d->row;
    if (s.pressed || s.held) {
        const ui::Input& in = ui::input();
        const ui::Rect r = s.rect;
        column = static_cast<i32>(clamp((in.mouse_x - r.x0) / max_of(gfx::rect_w(r), 1.0f), 0.0f, 0.999f) * static_cast<f32>(k_hues));
        row = static_cast<i32>(clamp((in.mouse_y - r.y0) / max_of(gfx::rect_h(r), 1.0f), 0.0f, 0.999f) * static_cast<f32>(k_tones));
    } else if (f.keys) {
        const i32 across = (ui::key_pressed(Key::Right) ? 1 : 0) - (ui::key_pressed(Key::Left) ? 1 : 0), down = (ui::key_pressed(Key::Down) ? 1 : 0) - (ui::key_pressed(Key::Up) ? 1 : 0);
        if (across || down) {
            column = clamp(d->column < 0 ? 0 : d->column + across, 0, static_cast<i32>(k_hues) - 1);
            row = clamp(d->row < 0 ? static_cast<i32>(k_tones) / 2 : d->row + down, 0, static_cast<i32>(k_tones) - 1);
        }
    }
    ui::Style place;
    place.w = ui::px(20.0f * static_cast<f32>(k_hues));
    place.h = ui::px(20.0f * static_cast<f32>(k_tones));
    place.ring = f.visible ? ui::Ring::Outside : ui::Ring::None;
    ui::canvas(place, paint_grid, d, id, "colours");
    ui::access_describe(AccessRole::Group, "Colori da scegliere");
    if (column < 0 || (column == d->column && row == d->row)) return false;
    *color = d->colors[row][column];
    return true;
}

bool letters(u32* color) {
    if (g.hex_of != *color) {
        format(g.hex, sizeof(g.hex), "%06x", *color);
        g.hex_of = *color;
    }
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.gap = 8;
    row.cross = ui::Align::Center;
    ui::begin(row, 0, "letters");
    ui::Style square;
    square.w = square.h = ui::px(24);
    square.bg = gfx::hex(*color);
    square.border = 1;
    square.border_color = ui::theme().border;
    square.radius = ui::theme().radius;
    ui::box(square);
    ui::Style place;
    place.w = ui::px(84);
    ui::begin(place, 0, "hex");
    ui::text_field("##hex", g.hex, sizeof(g.hex), "esadecimale");
    ui::end();
    ui::end();
    u32 written = 0;
    if (!color_read(g.hex, &written) || written == *color || str_trim(g.hex).len < 6) return false; // (three letters may be the first half of six)
    *color = g.hex_of = written;
    return true;
}

void how_it_reads(const Palette& p) {
    LookPart worst;
    const Reads reads = palette_reads(p, &worst);
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.gap = 7;
    row.cross = ui::Align::Center;
    ui::begin(row, 0, "reads");
    ui::icon(reads == Reads::Well ? ui::Icon::Check : ui::Icon::Warning, reads == Reads::Well ? added_color() : reads == Reads::Not ? removed_color() : ui::theme().text, 14);
    Scratch scratch;
    if (reads == Reads::Well) ui::text("Si legge bene");
    else ui::text(ui::frame_str(push_strf(scratch.arena, "\xC2\xAB%s\xC2\xBB %s", k_part_names[static_cast<u32>(worst)], reads == Reads::Hardly ? "si legge a fatica" : "non si legge")));
    ui::end();
}

} // namespace

void theme_use(const LookChoice& look) {
    ui::Theme t = app::theme();
    palette_apply(look_colors(look), &t);
    app::set_theme(t);
}

bool theme_page(LookChoice* look, bool turned) {
    if (turned) {
        g = State{};
        g.before = *look;
    }
    const LookChoice was = *look;
    const ui::Theme& t = ui::theme();
    ui::Style page;
    page.w = page.h = ui::grow();
    page.gap = 12;
    ui::begin(page, 0, "look");
    ui::Style all;
    all.w = all.h = ui::grow();
    all.gap = 16;
    if (const f32 tall = gfx::rect_h(ui::last_rect(ui::make_id("##look"))) / ui::scale(); tall > 0 && tall < 315) all.pad = ui::Edges{0, 0, 14, 0}; // it scrolls: its bar is not over the colours
    ui::begin_scroll("##look", all);
    ui::Style tiles;
    tiles.dir = ui::Dir::Row;
    tiles.w = ui::grow();
    tiles.gap = 10;
    ui::begin(tiles, 0, "themes");
    for (u32 i = 0; i < k_ready_palettes; ++i)
        if (tile(k_ready[i].name, k_ready[i].colors, !look->mine && look->ready == i)) {
            look->mine = false;
            look->ready = i;
        }
    if (look->has_mine && tile("Il mio", look->own, look->mine)) look->mine = true;
    ui::end();

    const Palette& p = look_colors(*look);
    ui::Style both;
    both.dir = ui::Dir::Row;
    both.w = ui::grow();
    both.h = ui::px(216);
    both.gap = 20;
    ui::begin(both, 0, "one_colour");
    little_window(p);
    ui::Style right;
    right.h = ui::grow();
    right.gap = 10;
    ui::begin(right, 0, "colour");
    ui::Style head;
    head.dir = ui::Dir::Row;
    head.w = ui::px(20.0f * static_cast<f32>(k_hues));
    head.cross = ui::Align::Center;
    ui::begin(head, 0, "head");
    ui::TextStyle name;
    name.font = t.font_medium;
    ui::text(k_part_names[static_cast<u32>(g.part)], name);
    ui::spacer();
    u32 color = p.of[static_cast<u32>(g.part)];
    bool changed = letters(&color);
    ui::end();
    changed = grid(&color, palette_light(p)) || changed;
    ui::text("Un clic nella finestrella sceglie che cosa colorare", ui::status_style());
    ui::end();
    ui::end();
    ui::end_scroll();
    if (changed) look_change(look, g.part, color);

    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.h = ui::px(t.control_height);
    foot.cross = ui::Align::Center;
    ui::begin(foot, 0, "foot");
    if (t.contrast) ui::text("In Windows \xC3\xA8 acceso un tema a contrasto: si vedono i suoi colori", ui::status_style());
    else how_it_reads(look_colors(*look));
    if (!t.contrast && palette_light(look_colors(*look))) { // what Claude writes has colours of its own
        ui::Style between;
        between.w = ui::px(18);
        ui::box(between);
        ui::text("Nelle chat scrivi /theme, e scegli quello chiaro", ui::status_style());
    }
    ui::spacer();
    if (ui::button("Com'era", ui::ButtonKind::Ghost, !same_look(*look, g.before))) {
        *look = g.before;
        g.hex_of = ~0u;
    }
    ui::end();
    ui::end();
    return !same_look(*look, was);
}

} // namespace orbit
