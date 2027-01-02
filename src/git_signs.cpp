#include "git_signs.h"

#include "celere/core/utf8.h"

#include <cmath>

namespace orbit {
namespace {

constexpr u32 k_blue = 0x5C9BDE, k_pink = 0xC94F8C, k_teal = 0x2DB3A3, k_violet = 0x8A5FD0;
// Beside each of the colors a repository may have (signs.cpp), three that are told from it and from one another, also by who
// sees colors in another way: tried with a program that measures it, side by side in this order.
constexpr u32 k_others[][3] = {{k_pink, k_teal, k_violet}, {k_pink, k_blue, k_violet}, {k_pink, k_blue, k_violet}, {k_teal, k_pink, k_blue},
                               {k_teal, k_violet, k_blue}, {k_blue, k_violet, k_teal}, {k_pink, k_teal, k_violet}, {k_pink, k_teal, k_violet}};

bool light() {
    const ui::Color c = ui::theme().bg;
    return c.r + c.g + c.b > 384;
}

void copy_letter(Str word, char* out, usize room, usize* n) { // its first one, whatever its alphabet
    usize size = 1;
    while (size < word.len && utf8_inside(word.ptr[size])) ++size;
    if (*n + size >= room) return;
    for (usize i = 0; i < size; ++i) out[(*n)++] = size == 1 && word.ptr[0] >= 'a' && word.ptr[0] <= 'z' ? static_cast<char>(word.ptr[0] - 32) : word.ptr[i];
    out[*n] = 0;
}

struct WhoLook {
    Who who;
    ui::Color color, ground;
    bool full;
};

struct SignLook {
    ui::Color color;
    f32 added = 0, removed = 0;
    ui::Color other;
};

SignLook* kept(const SignLook& look) {
    SignLook* out = static_cast<SignLook*>(ui::frame_alloc(sizeof(SignLook), alignof(SignLook)));
    *out = look;
    return out;
}

void paint_cloud(void* user, gfx::DrawList* list, ui::Rect r) {
    constexpr f32 k_edge[][2] = {{4.60f, 12.50f}, {3.33f, 12.28f}, {2.28f, 11.53f}, {1.66f, 10.39f}, {1.59f, 9.10f}, {2.09f, 7.91f}, {3.06f, 7.05f}, {4.30f, 6.70f},
                                 {4.73f, 5.51f}, {5.53f, 4.52f}, {6.59f, 3.84f}, {7.82f, 3.54f}, {9.08f, 3.64f}, {10.24f, 4.15f}, {11.18f, 5.00f}, {11.80f, 6.10f},
                                 {13.17f, 6.50f}, {14.23f, 7.46f}, {14.76f, 8.78f}, {14.68f, 10.21f}, {13.98f, 11.45f}, {12.81f, 12.27f}, {11.40f, 12.50f}, {4.60f, 12.50f}};
    const f32 k = gfx::rect_h(r) / 16.0f;
    const ui::Color color = static_cast<const SignLook*>(user)->color;
    for (usize i = 0; i + 1 < CELERE_ARRAY_COUNT(k_edge); ++i)
        gfx::draw_line(list, r.x0 + k_edge[i][0] * k, r.y0 + k_edge[i][1] * k, r.x0 + k_edge[i + 1][0] * k, r.y0 + k_edge[i + 1][1] * k, 1.4f * k, color);
}

void paint_map(void* user, gfx::DrawList* list, ui::Rect r) { // a line, and one that leaves it
    const f32 k = gfx::rect_h(r) / 16.0f;
    const ui::Color color = static_cast<const SignLook*>(user)->color;
    const auto line = [&](f32 ax, f32 ay, f32 bx, f32 by) { gfx::draw_line(list, r.x0 + ax * k, r.y0 + ay * k, r.x0 + bx * k, r.y0 + by * k, 1.4f * k, color); };
    const auto ring = [&](f32 x, f32 y) { gfx::draw_rect(list, ui::Rect{r.x0 + (x - 2) * k, r.y0 + (y - 2) * k, r.x0 + (x + 2) * k, r.y0 + (y + 2) * k}, color, 2 * k); };
    line(1.5f, 10.5f, 14.5f, 10.5f);
    line(4, 10.5f, 7.5f, 5);
    line(7.5f, 5, 12, 5);
    ring(13, 5);
    ring(9.5f, 10.5f);
}

void paint_bar(void* user, gfx::DrawList* list, ui::Rect r) {
    const SignLook& look = *static_cast<const SignLook*>(user);
    const f32 k = ui::scale(), all = look.added + look.removed, longest = clamp(std::sqrt(all) * 2.2f, 5.0f, 46.0f) * k;
    const f32 part = static_cast<f32>(static_cast<i32>(longest * look.added / all + 0.5f)), gap = look.added > 0 && look.removed > 0 ? max_of(1.0f, static_cast<f32>(static_cast<i32>(k))) : 0.0f;
    const f32 x = static_cast<f32>(static_cast<i32>(r.x0));
    if (part > 0) gfx::draw_rect(list, ui::Rect{x, r.y0, x + part, r.y1}, look.color, k);
    if (look.removed > 0) gfx::draw_rect(list, ui::Rect{x + part + gap, r.y0, x + max_of(longest, part + gap + k), r.y1}, look.other, k);
}

void one_sign(ui::CanvasFn paint, const SignLook& look, f32 w, f32 h, const char* kind) {
    ui::Style place;
    place.w = ui::px(w);
    place.h = ui::px(h);
    ui::canvas(place, paint, kept(look), 0, kind);
}

} // namespace

ui::Color branch_color(u32 repo, u32 which) {
    if (!which) return ui::group_color(repo);
    const ui::Color c = gfx::hex(k_others[repo % CELERE_ARRAY_COUNT(k_others)][(which - 1) % 3]);
    return light() ? gfx::mix(c, gfx::hex(0x000000), 0.3f) : c;
}

Who who_made(const GraphCommit& c) {
    Who who;
    who.claude = c.claude;
    Str first, last;
    for (usize i = 0; i < c.author.len;) {
        while (i < c.author.len && c.author.ptr[i] == ' ') ++i;
        const usize from = i;
        while (i < c.author.len && c.author.ptr[i] != ' ') ++i;
        if (i == from) continue;
        last = Str(c.author.ptr + from, i - from);
        if (!first.len) first = last;
    }
    usize n = 0;
    if (first.len) copy_letter(first, who.initials, sizeof(who.initials), &n);
    if (last.ptr != first.ptr) copy_letter(last, who.initials, sizeof(who.initials), &n);
    return who;
}

void paint_who(gfx::DrawList* list, f32 x, f32 y, f32 radius, const Who& who, ui::Color color, ui::Color ground, bool full) {
    const f32 k = ui::scale();
    const ui::Rect round{x - radius, y - radius, x + radius, y + radius};
    gfx::draw_rect(list, round, color, radius);
    const f32 edge = 2 * k;
    if (!full) gfx::draw_rect(list, ui::Rect{round.x0 + edge, round.y0 + edge, round.x1 - edge, round.y1 - edge}, ground, radius - edge);
    if (radius < 7 * k) return; // no room for more than a point
    const ui::Color ink = full ? (light() ? gfx::hex(0xFFFFFF) : gfx::hex(0x0E0E10)) : color;
    if (who.claude) {
        const f32 r = radius * 0.55f, across = r * 0.866f, half = r * 0.5f, thick = 1.7f * k;
        gfx::draw_line(list, x, y - r, x, y + r, thick, ink);
        gfx::draw_line(list, x - across, y - half, x + across, y + half, thick, ink);
        gfx::draw_line(list, x - across, y + half, x + across, y - half, thick, ink);
        return;
    }
    ui::TextStyle letters;
    letters.font = ui::theme().font_medium;
    letters.size = 9;
    letters.color = ink;
    const gfx::TextMetrics m = ui::measure_text(who.initials, letters);
    ui::paint_text(list, who.initials, x - m.width * 0.5f, y - m.height * 0.5f, letters);
}

void who_sign(const GraphCommit& c, ui::Color color, bool full) {
    WhoLook* look = static_cast<WhoLook*>(ui::frame_alloc(sizeof(WhoLook), alignof(WhoLook)));
    *look = {who_made(c), color, ui::theme().bg, full};
    ui::Style place;
    place.w = place.h = ui::px(20);
    ui::canvas(place, [](void* user, gfx::DrawList* list, ui::Rect r) {
        const WhoLook& l = *static_cast<const WhoLook*>(user);
        paint_who(list, (r.x0 + r.x1) * 0.5f, (r.y0 + r.y1) * 0.5f, gfx::rect_h(r) * 0.5f, l.who, l.color, l.ground, l.full);
    }, look, 0, "who");
}

void cloud_sign(ui::Color color, f32 size) { one_sign(paint_cloud, {color}, size, size, "cloud"); }
void map_sign(ui::Color color) { one_sign(paint_map, {color}, 15, 15, "map_sign"); }

void fold_sign(ui::Color color, f32 open) {
    one_sign([](void* user, gfx::DrawList* list, ui::Rect r) {
        const SignLook& look = *static_cast<const SignLook*>(user);
        const f32 k = ui::scale(), x = (r.x0 + r.x1) * 0.5f, y = (r.y0 + r.y1) * 0.5f, a = look.added * 1.570796f, c = std::cos(a), s = std::sin(a);
        const auto turned = [&](f32 ax, f32 ay, f32 bx, f32 by) {
            gfx::draw_line(list, x + (ax * c - ay * s) * k, y + (ax * s + ay * c) * k, x + (bx * c - by * s) * k, y + (bx * s + by * c) * k, 1.4f * k, look.color);
        };
        turned(-2, -4, 2, 0);
        turned(2, 0, -2, 4);
    }, {color, open}, 13, 13, "fold_sign");
}

void change_bar(u32 added, u32 removed, f32 faint) {
    if (!added && !removed) return;
    const ui::Color ground = ui::theme().well;
    one_sign(paint_bar, {gfx::mix(ground, added_color(), 0.72f * faint), static_cast<f32>(added), static_cast<f32>(removed), gfx::mix(ground, removed_color(), 0.72f * faint)}, 46, 6, "change_bar");
}

void branch_plate(Str name, ui::Color color, bool server, f32 faint) {
    const ui::Theme& t = ui::theme();
    const ui::Color ink = gfx::fade(light() ? t.text : gfx::hex(0xFFFFFF), faint);
    ui::Style plate;
    plate.dir = ui::Dir::Row;
    plate.h = ui::px(20);
    plate.pad = ui::Edges{8, 0, 8, 0};
    plate.gap = 6;
    plate.cross = ui::Align::Baseline;
    plate.radius = t.radius;
    plate.bg = gfx::mix(t.well, color, (light() ? 0.3f : 0.46f) * faint);
    ui::begin(plate, 0, "branch_plate");
    ui::TextStyle words;
    words.font = t.font_medium;
    words.size = 12;
    words.color = ink;
    ui::text(name, words);
    if (server) cloud_sign(ink);
    ui::end();
}

void tag_plate(Str name, f32 faint) {
    const ui::Theme& t = ui::theme();
    ui::Style plate;
    plate.dir = ui::Dir::Row;
    plate.h = ui::px(20);
    plate.pad = ui::Edges{7, 0, 7, 0};
    plate.cross = ui::Align::Baseline;
    plate.radius = t.radius;
    plate.border = 1;
    plate.border_color = gfx::fade(t.border_hot, faint);
    ui::begin(plate, 0, "tag_plate");
    ui::TextStyle words;
    words.size = 12;
    words.color = gfx::fade(gfx::mix(t.text, t.text_muted, 0.5f), faint);
    ui::text(name, words);
    ui::end();
}

} // namespace orbit
