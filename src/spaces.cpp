#include "spaces.h"

#include <cmath>
#include <cstdlib>

namespace orbit {
namespace {

f32 asked(const char* name, f32 otherwise) {
    const char* const text = app::option(name);
    return text ? static_cast<f32>(std::atof(text)) : otherwise;
}

struct Edge {
    ui::Color ground, line;
    f32 thick = 1;
};

// The corners of what is in it are square: they are covered with the ground, by a frame that is round inside and stands in the room around.
void paint_edge(void* user, gfx::DrawList* list, ui::Rect r) {
    const Edge& e = *static_cast<const Edge*>(user);
    const f32 k = ui::scale(), round = std::round(corner() * k), out = std::ceil(round * 0.45f);
    gfx::Quad* const around = gfx::draw_quad(list);
    around->rect = {r.x0 - out, r.y0 - out, r.x1 + out, r.y1 + out};
    for (f32& radius : around->radii) radius = round + out;
    around->border = out;
    around->border_color = e.ground;
    gfx::Quad* const line = gfx::draw_quad(list);
    line->rect = r;
    for (f32& radius : line->radii) radius = round;
    line->border = max_of(1.0f, std::round(e.thick * k));
    line->border_color = e.line;
}

} // namespace

f32 spaces() {
    static const f32 kept = asked("--spaces", 0);
    return kept;
}
f32 border_width() { return spaces() > 0 ? spaces() : 1; }
f32 corner() {
    static const f32 kept = asked("--corner", 8);
    return kept;
}
bool loose() {
    static const bool kept = app::option("--loose") != nullptr;
    return kept && spaces() > 0;
}

ui::Color ground() {
    const ui::Theme& t = ui::theme();
    const bool light = t.bg.r + t.bg.g + t.bg.b > 380;
    return light ? gfx::mix(t.surface, t.text, 0.13f) : gfx::mix(t.well, gfx::hex(0x000000), 0.55f);
}

void section_begin(f32 width, const char* kind) {
    ui::Style all;
    all.w = width > 0 ? ui::px(width) : ui::grow();
    all.h = ui::grow();
    ui::begin(all, 0, kind);
}

void section_edge(ui::Color border, f32 thick) {
    if (spaces() <= 0) return;
    Edge* const edge = static_cast<Edge*>(ui::frame_alloc(sizeof(Edge), alignof(Edge)));
    *edge = {ground(), border.a > 0 ? border : ui::theme().border_soft, thick};
    ui::Style over;
    over.floating = true;
    over.w = over.h = ui::pct(100);
    ui::canvas(over, paint_edge, edge, 0, "edge");
}

void section_end(ui::Color border, f32 thick) {
    section_edge(border, thick);
    ui::end();
}

} // namespace orbit
