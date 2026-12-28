#include "commit_page.h"

#include "explorer.h"
#include "signs.h"

#include <cstring>

namespace orbit {
namespace {

constexpr f32 k_row = 25;

char g_chosen[520] = ""; // the row one is on
u64 g_from = 0;          // who had the keyboard before
u64 g_list = 0;
bool g_opens = false;    // the keyboard is to go to the message

struct TickLook {
    f32 on = 0, hot = 0;
};

void paint_tick(void* user, gfx::DrawList* list, ui::Rect r) {
    const TickLook& look = *static_cast<const TickLook*>(user);
    const ui::Theme& t = ui::theme();
    const f32 k = ui::scale(), size = 14 * k, wide = max_of(1.0f, static_cast<f32>(static_cast<i32>(k)));
    const f32 x = static_cast<f32>(static_cast<i32>(r.x0 + 14 * k)), y = static_cast<f32>(static_cast<i32>((r.y0 + r.y1 - size) * 0.5f));
    const ui::Rect box{x, y, x + size, y + size};
    gfx::draw_rect(list, box, gfx::mix(gfx::mix(t.border_hot, t.text_muted, look.hot), t.text, look.on), 2 * k);
    gfx::draw_rect(list, ui::Rect{box.x0 + wide, box.y0 + wide, box.x1 - wide, box.y1 - wide}, gfx::mix(t.well, t.text, look.on), k);
    if (look.on <= 0) return;
    const ui::Color ink = gfx::fade(t.bg, look.on);
    gfx::draw_line(list, x + 3.4f * k, y + 7.3f * k, x + 5.9f * k, y + 9.8f * k, 1.6f * k, ink);
    gfx::draw_line(list, x + 5.9f * k, y + 9.8f * k, x + 10.6f * k, y + 4.4f * k, 1.6f * k, ink);
}

// The box at the beginning of a row, with all the room on its left to be pressed in. Clicked.
bool tick(Str name, bool on, bool can) {
    const u64 id = ui::make_id("tick");
    ui::begin_disabled(!can);
    const ui::Signal s = ui::interact(id);
    TickLook* look = static_cast<TickLook*>(ui::frame_alloc(sizeof(TickLook), alignof(TickLook)));
    *look = {ui::animate(id, 0, on ? 1.0f : 0.0f, 40.0f), ui::animate(id, 1, s.hovered ? 1.0f : 0.0f, 30.0f)};
    ui::Style place;
    place.w = ui::px(30);
    place.h = ui::pct(100);
    ui::begin(place, id, "tick");
    ui::access_describe(AccessRole::CheckBox, name, {}, on ? Access_Checked : 0);
    ui::Style mark;
    mark.w = mark.h = ui::pct(100);
    ui::canvas(mark, paint_tick, look, 0, "mark");
    ui::end();
    if (s.hovered) ui::set_cursor(ui::Cursor::Hand);
    ui::end_disabled();
    return s.clicked;
}

void chat_row(const Model& m, i32 which, ui::Color color) {
    const Commit& c = commit_now();
    bool all = true;
    for (u32 i = 0; i < c.count; ++i)
        if (c.files[i].chat == which) all &= c.files[i].on || c.files[i].change == Change::Conflict;
    const Chat* chat = which >= 0 ? &m.chats[which] : nullptr;
    const Str words = chat ? chat_name(*chat) : Str("Altri file");
    const u64 id = ui::make_id("chat");
    const ui::Signal s = ui::interact(id);
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(k_row);
    row.gap = 8;
    row.pad = ui::Edges{14, 0, 12, 0};
    row.cross = ui::Align::Baseline;
    row.bg = gfx::fade(ui::theme().control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    ui::begin(row, id, "commit_chat");
    ui::access_describe(AccessRole::CheckBox, words, {}, all ? Access_Checked : 0);
    ui::TextStyle name;
    name.font = ui::theme().font_medium;
    name.ellipsis = true;
    ui::text(words, name);
    if (chat && chat_works(*chat)) working_sign(color);
    ui::spacer();
    if (s.hovered) ui::text(all ? "nessuno" : "tutti", ui::status_style()); // what a click would do
    ui::end();
    if (s.clicked) commit_tick_chat(which, !all);
}

void show(Model* m, Repo* r, const CommitFile& f) {
    format(g_chosen, sizeof(g_chosen), "%s", f.path);
    if (f.change != Change::Deleted) repo_show_change(m, r, f.path);
}

void file_row(Model* m, Repo* r, const CommitFile& f, ui::Color color, bool list_focused) {
    const ui::Theme& t = ui::theme();
    usize at = f.path.len;
    while (at && f.path.ptr[at - 1] != '/') --at;
    const Str file(f.path.ptr + at, f.path.len - at);
    // Two things side by side: the tick, and the file, which opens.
    const u64 id = ui::make_id("file");
    const ui::Signal s = ui::interact(id);
    const bool over = s.hovered || ui::interact(ui::make_id("tick")).hovered;
    const bool chosen = str_eq(g_chosen, f.path), writes = is_written(*m, *r, f.path);
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(k_row);
    row.bg = chosen ? t.selection : gfx::fade(t.control, ui::animate(id, 0, over ? 1.0f : 0.0f, 30.0f));
    if (chosen && list_focused) row.ring = ui::Ring::Inside;
    ui::begin(row, 0, "commit_row");
    if (chosen) {
        ui::Style line;
        line.floating = true;
        line.w = ui::px(2);
        line.h = ui::pct(100);
        line.bg = color;
        ui::box(line, 0, "chosen");
    }
    const bool can = f.change != Change::Conflict;
    if (tick(file, f.on, can)) commit_tick(f.path, !f.on);
    ui::Style rest;
    rest.dir = ui::Dir::Row;
    rest.w = ui::grow();
    rest.h = ui::pct(100);
    rest.gap = 8;
    rest.pad = ui::Edges{8, 0, 12, 0};
    rest.cross = ui::Align::Baseline;
    ui::begin(rest, id, "commit_file");
    ui::access_describe(AccessRole::ListItem, file, {}, chosen ? Access_Selected : 0);
    ui::TextStyle name;
    name.ellipsis = true;
    name.color = f.change == Change::New ? added_color() : f.change == Change::Deleted ? gfx::mix(removed_color(), t.text_muted, 0.35f) : f.change == Change::Conflict ? t.error : t.text;
    ui::text(file, name);
    ui::TextStyle small = ui::status_style();
    small.ellipsis = true;
    if (files_has_twin(r->files, file)) ui::text(last_folders(f.path), small);
    ui::spacer();
    if (writes) being_written();
    else if (f.change == Change::Deleted) ui::text("eliminato", small);
    else if (!can) ui::text("in conflitto", small);
    else if (f.added || f.removed) line_counts(f.added, f.removed);
    else ui::text(f.change == Change::New ? "nuovo" : "modificato", small);
    ui::end();
    ui::tooltip(f.path);
    if (f.change != Change::Deleted) file_menu(m, r, f.path);
    ui::end();
    if (s.pressed) ui::set_focus(g_list);
    if (s.clicked) show(m, r, f);
}

void keys(Model* m, Repo* r) {
    const Commit& c = commit_now();
    i32 at = -1;
    for (u32 i = 0; i < c.row_count && at < 0; ++i)
        if (c.rows[i].file >= 0 && str_eq(c.files[c.rows[i].file].path, g_chosen)) at = static_cast<i32>(i);
    i32 to = at;
    const i32 last = static_cast<i32>(c.row_count) - 1;
    const bool down = ui::key_pressed(Key::Down), up = ui::key_pressed(Key::Up);
    if (down) to = min_of(at + 1, last);
    if (up) to = max_of(at - 1, 0);
    if (ui::key_pressed(Key::Home)) to = 0;
    if (ui::key_pressed(Key::End)) to = last;
    if (to >= 0 && to <= last && c.rows[to].file < 0) to = up && to ? to - 1 : to + 1; // (a name is over a file, always)
    if (to >= 0 && to <= last && to != at) {
        format(g_chosen, sizeof(g_chosen), "%s", c.files[c.rows[to].file].path);
        ui::scroll_to("commit_files", static_cast<f64>(to) * k_row, static_cast<f64>(to + 1) * k_row);
        app::request_frame();
        return;
    }
    if (at < 0) return;
    const CommitFile& f = c.files[c.rows[at].file];
    if (ui::key_struck(Key::Space) && f.change != Change::Conflict) commit_tick(f.path, !f.on);
    else if (ui::key_struck(Key::Enter)) show(m, r, f);
}

} // namespace

void commit_open(const Repo& r) {
    if (commit_on(r)) {
        commit_end();
        return;
    }
    commit_begin(r);
    g_from = ui::focus();
    format(g_chosen, sizeof(g_chosen), "%s", r.beside && !r.days && r.sheets ? Str(sheet_now(r.sheets)->path) : Str()); // the one that is in front
    g_opens = true;
}

void commit_page(Model* m, Repo* r, ui::Color color) {
    const Commit& c = commit_now();
    const ui::Theme& t = ui::theme();
    const bool busy = c.work != CommitWork::None;
    const u64 field = ui::make_id("##message");
    g_list = ui::make_id("commit_list");
    bool leaves = (ui::focus() == field || ui::focus() == g_list) && ui::key_struck(Key::Escape); // asked first: the field takes it for itself

    ui::Style title;
    title.dir = ui::Dir::Row;
    title.w = ui::grow();
    title.h = ui::px(34);
    title.gap = 8;
    title.pad = ui::Edges{14, 0, 4, 0};
    title.cross = ui::Align::Baseline;
    title.bg = gfx::mix(t.bg, color, 0.12f);
    ui::begin(title, 0, "commit_title");
    ui::icon(ui::Icon::Check, color, 14);
    ui::TextStyle words;
    words.ellipsis = true;
    words.font = t.font_medium;
    ui::text("Da registrare", words);
    ui::spacer();
    if (ui::icon_button(ui::Icon::Close, "all_files")) leaves = true;
    ui::tooltip("Torna a tutti i file");
    ui::end();
    ui::separator();

    const ui::Focus focus = ui::focusable(g_list);
    ui::Style all;
    all.w = all.h = ui::grow();
    all.pad = ui::Edges{0, 5, 0, 5};
    ui::begin(all, g_list, "commit_list");
    ui::access_describe(AccessRole::List, "Da registrare");
    if (focus.keys) keys(m, r);
    ui::begin_scroll("commit_files", {.w = ui::grow(), .h = ui::grow()});
    const ui::ListClip clip = ui::begin_list_clip(c.row_count, k_row);
    for (u32 i = clip.first; i < clip.last; ++i) {
        const CommitRow& row = c.rows[i];
        ui::push_id(row.file < 0 ? hash_bytes(&row.chat, sizeof(row.chat)) : hash_str(c.files[row.file].path));
        if (row.file < 0) chat_row(*m, row.chat, color);
        else file_row(m, r, c.files[row.file], color, focus.visible);
        ui::pop_id();
    }
    ui::end_list_clip(clip);
    ui::end_scroll();
    ui::end();

    ui::separator();
    ui::Style foot;
    foot.w = ui::grow();
    foot.pad = ui::pad(12, 11);
    foot.gap = 9;
    foot.bg = t.surface;
    ui::begin(foot, 0, "commit_foot");
    if (c.problem[0]) { // over the message: the button stays where it is, to be pressed again
        ui::TextStyle why = ui::status_style();
        why.color = t.error;
        why.wrap = true;
        ui::text(c.problem, why);
    }
    if (g_opens && c.known) { // what it proposes is all chosen: one writes over it
        g_opens = false;
        ui::field_focus(field, 0, static_cast<u32>(std::strlen(c.message)));
    }
    usize capacity = 0;
    char* message = commit_message(&capacity);
    ui::begin_disabled(busy);
    ui::text_field("##message", message, capacity, "Che cosa cambia");
    ui::access_describe(AccessRole::Edit, "Messaggio", Str(message));
    bool go = ui::field_ended() == Key::Enter;
    ui::end_disabled();
    ui::tooltip(message); // (it may be longer than the room)
    ui::Style wide;
    wide.dir = ui::Dir::Column;
    wide.w = ui::grow();
    wide.cross = ui::Align::Stretch;
    ui::begin(wide, 0, "commit_go");
    char label[60];
    if (busy) format(label, sizeof(label), "Registro\xE2\x80\xA6");
    else if (c.ticked == 1) format(label, sizeof(label), "Registra un file");
    else if (c.ticked) format(label, sizeof(label), "Registra %u file", c.ticked);
    else format(label, sizeof(label), "Registra");
    if (ui::button(ui::Icon::Check, label, ui::ButtonKind::Secondary, commit_can())) go = true;
    ui::end();
    ui::end();
    if (go) commit_go(*m, *r);
    if (leaves && !busy) {
        commit_end();
        if (ui::focus() == field || ui::focus() == g_list) ui::set_focus(g_from);
    }
}

} // namespace orbit
