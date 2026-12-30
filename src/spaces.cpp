#include "spaces.h"

#include <cmath>

namespace orbit {
namespace {

struct Edge {
    ui::Color ground, line, lit; // `lit`: while the keyboard is in there, if there is nothing else to say
    f32 thick = 1;
};

// The keyboard is on something that is in there: a list, a field, a terminal.
bool keyboard_in(const ui::Rect& r) {
    const ui::Rect on = ui::last_rect(ui::focus());
    const f32 x = (on.x0 + on.x1) * 0.5f, y = (on.y0 + on.y1) * 0.5f;
    return ui::focus() && ui::window_active() && gfx::rect_h(on) > 0 && gfx::rect_contains(r, x, y);
}

// The corners of what is in it are square: they are covered with the ground, by a frame that is round inside and stands in the
// room around.
void paint_edge(void* user, gfx::DrawList* list, ui::Rect r) {
    const Edge& e = *static_cast<const Edge*>(user);
    const f32 k = ui::scale(), round = std::round(k_corner * k), out = std::ceil(round * 0.45f); // (0,42 of it is as far as a corner goes)
    gfx::Quad* const around = gfx::draw_quad(list);
    around->rect = {r.x0 - out, r.y0 - out, r.x1 + out, r.y1 + out};
    for (f32& radius : around->radii) radius = round + out;
    around->border = out;
    around->border_color = e.ground;
    gfx::Quad* const line = gfx::draw_quad(list);
    line->rect = r;
    for (f32& radius : line->radii) radius = round;
    line->border = max_of(1.0f, std::round(e.thick * k));
    line->border_color = e.thick <= 1 && keyboard_in(r) ? e.lit : e.line;
}

} // namespace

ui::Color ground() {
    const ui::Theme& t = ui::theme();
    const bool light = t.bg.r + t.bg.g + t.bg.b > 380;
    return light ? gfx::mix(t.surface, t.text, 0.13f) : gfx::mix(t.well, gfx::hex(0), 0.55f);
}

void section_begin(const char* kind, f32 width, f32 height) {
    ui::Style all;
    all.w = width > 0 ? ui::px(width) : ui::grow();
    all.h = height > 0 ? ui::px(height) : ui::grow();
    all.bg = ui::theme().bg;
    ui::begin(all, 0, kind);
}

void section_edge(ui::Color border) {
    const ui::Theme& t = ui::theme();
    Edge* const edge = static_cast<Edge*>(ui::frame_alloc(sizeof(Edge), alignof(Edge)));
    *edge = {ground(), border.a > 0 ? border : t.border_soft, gfx::mix(t.border, t.text_muted, 0.35f), border.a > 0 ? 1.5f : 1.0f};
    ui::Style over;
    over.floating = true;
    over.w = over.h = ui::pct(100);
    ui::canvas(over, paint_edge, edge, 0, "edge");
}

void section_end(ui::Color border) {
    section_edge(border);
    ui::end();
}

} // namespace orbit
