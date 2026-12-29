#include "arranging.h"

#include "commands.h"
#include "signs.h"

namespace orbit {
namespace {

struct Drawing {
    Arrangement a;
    ui::Color color;
};

void paint_drawing(void* user, gfx::DrawList* list, ui::Rect r) {
    const Drawing& d = *static_cast<const Drawing*>(user);
    const f32 line = max_of(1.0f, static_cast<f32>(static_cast<i32>(ui::scale()))), gap = 2 * line;
    const f32 left = static_cast<f32>(static_cast<i32>(r.x0)), top = static_cast<f32>(static_cast<i32>(r.y0));
    const f32 width = gfx::rect_w(r) + gap, height = gfx::rect_h(r) + gap;
    const auto cut = [](f32 all, u32 i, u32 of) { return static_cast<f32>(static_cast<i32>(all * static_cast<f32>(i) / static_cast<f32>(of) + 0.5f)); };
    for (u32 c = 0; c < d.a.columns; ++c) {
        const f32 x0 = left + cut(width, c, d.a.columns), x1 = left + cut(width, c + 1, d.a.columns) - gap;
        for (u32 i = 0; i < d.a.in_column[c]; ++i)
            gfx::draw_rect(list, {x0, top + cut(height, i, d.a.in_column[c]), x1, top + cut(height, i + 1, d.a.in_column[c]) - gap}, d.color);
    }
}

void drawing(const Arrangement& a, ui::Color color, f32 width, f32 height) {
    Drawing* kept = static_cast<Drawing*>(ui::frame_alloc(sizeof(Drawing), alignof(Drawing)));
    *kept = {a, color};
    ui::Style place;
    place.w = ui::px(width);
    place.h = ui::px(height);
    ui::canvas(place, paint_drawing, kept, 0, "arrangement");
}

// One of the list: a drawing and its name.
bool row(const Arrangement& a, Str name, bool chosen) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id(name);
    const ui::Signal s = ui::interact(id);
    const ui::PopupItem item = ui::popup_item(id, s.hovered);
    ui::Style line;
    line.dir = ui::Dir::Row;
    line.w = ui::grow();
    line.h = ui::px(34);
    line.gap = 12;
    line.pad = ui::pad(12, 0);
    line.cross = ui::Align::Center;
    line.bg = item.highlighted ? t.control_hover : ui::Color{};
    ui::begin(line, id, "arrangement_row");
    ui::access_describe(AccessRole::MenuItem, name, {}, chosen ? Access_Checked : 0);
    drawing(a, chosen ? t.text : t.text_muted, 28, 18);
    ui::text(name);
    ui::spacer();
    if (chosen) ui::icon(ui::Icon::Check, t.text);
    ui::end();
    return s.clicked || item.chosen;
}

u32 wanted_now(const Repo& r, u32 count) { return r.columns ? min_of(r.columns, count) : 0; }

} // namespace

void arrange_as(Model* m, Repo* r, u32 count, u32 columns) {
    r->one = false;
    r->columns = columns && columns >= count ? k_beside_all : columns; // and those that will be opened too
    r->arranged = true;
    repo_sizes_forget(r);
    m->changed = true;
    app::request_frame();
}

void arrange_next(Model* m, Repo* r, u32 count) { // as it comes, all beside, fewer columns, one above the other
    const u32 now = wanted_now(*r, count);
    arrange_as(m, r, count, now == 0 ? count : now - 1);
}

void arrange_button(Model* m, Repo* r, u32 count, const Arrangement& now) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("arrange"), list = ui::make_id("arrange_list");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    const bool open = ui::popup_is_open(list);
    if (!open) ui::tooltip(with_keys("Layout delle chat", k_arrange));
    ui::Style button;
    button.w = button.h = ui::px(28);
    button.main = button.cross = ui::Align::Center;
    button.radius = t.radius;
    button.bg = open ? t.control_active : gfx::fade(t.control_hover, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    button.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(button, id, "arrange");
    ui::access_describe(AccessRole::Button, "Layout delle chat");
    drawing(now, s.hovered || open ? t.text : t.text_muted, 16, 12);
    ui::end();
    if (s.clicked || (f.keys && ui::key_struck(Key::Enter))) open ? ui::close_popup() : ui::open_popup(list);
    if (!ui::begin_popup(list, ui::last_rect(id), 220)) return;
    const u32 is = wanted_now(*r, count);
    u32 to = is;
    if (row(arrange(count, 1200, 800, count), "Affiancate", is == count)) to = count;
    for (u32 c = count - 1; c > 1; --c) {
        const char* const names[] = {"Su due colonne", "Su tre colonne", "Su quattro colonne", "Su cinque colonne"};
        if (row(arrange(count, 1200, 800, c), names[c - 2], is == c)) to = c;
    }
    if (row(arrange(count, 1200, 800, 1), "Una sopra l'altra", is == 1)) to = 1;
    ui::separator();
    if (row(arrange(count, 1200, 800), "Secondo lo spazio", is == 0)) to = 0;
    ui::end_popup();
    if (to == is) return;
    ui::close_popup();
    arrange_as(m, r, count, to);
}

} // namespace orbit
