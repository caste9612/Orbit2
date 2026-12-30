#include "spaces.h"

#include <cmath>

namespace orbit {
namespace {

struct Edge {
    ui::Color ground, line, lit; // `lit`: while the keyboard is in there, if there is nothing else to say
    f32 thick = 1;
    u64 section = 0;
};

enum Side : u64 { Top, Bottom, Left, Right };
struct Strip { // one side of the edge
    Edge edge;
    Side side;
};

u64 g_section = 0; // the one that is open

// The keyboard is on something that is in there: a list, a field, a terminal.
bool keyboard_in(const ui::Rect& r) {
    const ui::Rect on = ui::last_rect(ui::focus());
    const f32 x = (on.x0 + on.x1) * 0.5f, y = (on.y0 + on.y1) * 0.5f;
    return ui::focus() && ui::window_active() && gfx::rect_h(on) > 0 && gfx::rect_contains(r, x, y);
}

// The corners of what is in it are square: they are covered with the ground, by a frame that is round inside and stands in the
// room around. Of all the frame, a strip shows what is within it.
void paint_edge(void* user, gfx::DrawList* list, ui::Rect r) {
    const Strip& strip = *static_cast<const Strip*>(user);
    const Edge& e = strip.edge;
    constexpr f32 k_away = 1000; // where the other sides are does not matter: they are not in this strip
    if (strip.side == Top) r.y1 += k_away;
    if (strip.side == Bottom) r.y0 -= k_away;
    if (strip.side == Left) r.x1 += k_away;
    if (strip.side == Right) r.x0 -= k_away;
    const f32 k = ui::scale(), round = std::round(k_corner * k), out = std::ceil(round * 0.45f); // (0,42 of it is as far as a corner goes)
    const bool stands = strip.side == Left || strip.side == Right;
    gfx::draw_push_clip(list, stands ? ui::Rect{r.x0 - out, r.y0 + round, r.x1 + out, r.y1 - round} : r); // the corners are of the other two
    gfx::Quad* const around = gfx::draw_quad(list);
    around->rect = {r.x0 - out, r.y0 - out, r.x1 + out, r.y1 + out};
    for (f32& radius : around->radii) radius = round + out;
    around->border = out;
    around->border_color = e.ground;
    gfx::Quad* const line = gfx::draw_quad(list);
    line->rect = r;
    for (f32& radius : line->radii) radius = round;
    line->border = max_of(1.0f, std::round(e.thick * k));
    line->border_color = e.thick <= 1 && keyboard_in(ui::last_rect(e.section)) ? e.lit : e.line;
    gfx::draw_pop_clip(list);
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
    g_section = ui::make_id(kind);
    ui::begin(all, g_section, kind);
}

// Four strips, and not one box over it all: a web page is cut out wherever there is something above it (web::view_box).
void section_edge(u64 id, ui::Color border) {
    const ui::Theme& t = ui::theme();
    const Edge edge{ground(), border.a > 0 ? border : t.border_soft, gfx::mix(t.border, t.text_muted, 0.35f), border.a > 0 ? 1.5f : 1.0f, id};
    constexpr Side k_sides[] = {Top, Bottom, Left, Right};
    for (const Side side : k_sides) {
        Strip* const strip = static_cast<Strip*>(ui::frame_alloc(sizeof(Strip), alignof(Strip)));
        *strip = {edge, side};
        const bool lies = side == Top || side == Bottom;
        ui::Style over;
        over.floating = true;
        over.w = lies ? ui::pct(100) : ui::px(2);
        over.h = lies ? ui::px(k_corner) : ui::pct(100);
        if (side == Bottom) over.anchor_y = over.pivot_y = 1;
        if (side == Right) over.anchor_x = over.pivot_x = 1;
        ui::canvas(over, paint_edge, strip, 0, "edge");
    }
}

void section_end(ui::Color border) {
    section_edge(g_section, border);
    ui::end();
}

} // namespace orbit
