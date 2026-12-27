#include "found.h"

#include "explorer.h"
#include "inside.h"
#include "signs.h"

namespace orbit {
namespace {

constexpr f32 k_row = 24, k_numbers = 40;

struct Row {
    u32 file = 0;
    i32 line = -1; // among all the lines found; -1: the file itself
};

struct Chosen {
    char path[520] = "";
    i32 line = -1; // of the file; -1: its name
};
Chosen g_chosen;
char g_count[64] = "";

bool is_chosen(const Found& f, Row row) {
    return str_eq(g_chosen.path, f.files[row.file].path) && g_chosen.line == (row.line < 0 ? -1 : static_cast<i32>(f.lines[row.line].line));
}
void choose(const Found& f, Row row) {
    format(g_chosen.path, sizeof(g_chosen.path), "%s", f.files[row.file].path);
    g_chosen.line = row.line < 0 ? -1 : static_cast<i32>(f.lines[row.line].line);
}

void show(Model* m, Repo* r, const Found& f, Row row, bool stays) {
    if (row.line < 0) return;
    const FoundLine& l = f.lines[row.line];
    repo_show_file(m, r, f.files[row.file].path, static_cast<i32>(l.line), stays, {l.column, l.column + (l.to - l.from)});
}

struct LineOf { // for the canvas
    Str text;
    u32 number, from, to;
    ui::Color lit;
};

void paint_line(void* user, gfx::DrawList* list, ui::Rect r) {
    const LineOf& l = *static_cast<const LineOf*>(user);
    const ui::Theme& t = ui::theme();
    const f32 k = ui::scale();
    ui::TextStyle code;
    code.font = t.font_mono;
    code.size = 12.5f;
    code.color = gfx::mix(t.text, t.text_muted, 0.45f);
    char number[16];
    format(number, sizeof(number), "%u", l.number);
    ui::TextStyle count = code;
    count.color = t.text_disabled;
    count.size = 11.5f;
    const auto size = ui::measure_text(number, count);
    ui::paint_text(list, ui::frame_str(number), r.x0 + k_numbers * k - size.width, static_cast<f32>(static_cast<i32>((r.y0 + r.y1 - size.height) * 0.5f)), count);
    const f32 x = r.x0 + (k_numbers + 10) * k, high = ui::measure_text("Ag", code).height, y = static_cast<f32>(static_cast<i32>((r.y0 + r.y1 - high) * 0.5f));
    if (l.to > l.from) {
        const f32 before = ui::measure_text(Str(l.text.ptr, l.from), code).width, wide = ui::measure_text(Str(l.text.ptr + l.from, l.to - l.from), code).width;
        gfx::draw_rect(list, ui::Rect{x + before - k, r.y0 + 4 * k, x + before + wide + k, r.y1 - 4 * k}, gfx::fade(l.lit, 0.28f));
    }
    const ui::TextSpan spans[] = {{l.from, {}, {}}, {l.to, {}, t.text}};
    ui::paint_text_spans(list, l.text, x, y, code, spans, 2);
}

void row_of(Model* m, Repo* r, Found* f, Row row, bool focused) {
    const ui::Theme& t = ui::theme();
    FoundFile& file = f->files[row.file];
    ui::push_id(row.line < 0 ? ui::make_id(file.path) : static_cast<u64>(row.line) + 1);
    const u64 id = ui::make_id("row");
    const ui::Signal s = ui::interact(id);
    const bool chosen = is_chosen(*f, row);
    ui::Style box;
    box.dir = ui::Dir::Row;
    box.w = ui::grow();
    box.h = ui::px(k_row);
    box.gap = 7;
    box.pad = row.line < 0 ? ui::Edges{11, 0, 12, 0} : ui::Edges{};
    box.cross = ui::Align::Baseline;
    box.clip = true;
    box.bg = chosen ? t.selection : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    if (chosen && focused) box.ring = ui::Ring::Inside;
    ui::begin(box, id, "found_row");
    if (row.line < 0) {
        usize at = file.path.len;
        while (at && file.path.ptr[at - 1] != '/') --at;
        const Str name(file.path.ptr + at, file.path.len - at);
        ui::access_describe(AccessRole::ListItem, name, {}, static_cast<u16>((chosen ? Access_Selected : 0) | (file.closed ? Access_Collapsed : Access_Expanded)));
        folder_arrow(!file.closed);
        file_sign(name);
        ui::TextStyle words;
        words.ellipsis = true;
        ui::text(name, words);
        if (at > 1) {
            ui::TextStyle folder = ui::status_style();
            folder.ellipsis = true;
            ui::text(Str(file.path.ptr, at - 1), folder);
        }
        ui::spacer();
        ui::textf(ui::status_style(), "%u", file.count);
    } else {
        const FoundLine& l = f->lines[row.line];
        ui::access_describe(AccessRole::ListItem, l.text, {}, static_cast<u16>(chosen ? Access_Selected : 0));
        LineOf* line = static_cast<LineOf*>(ui::frame_alloc(sizeof(LineOf), alignof(LineOf)));
        *line = LineOf{l.text, l.line + 1, l.from, l.to, repo_color(r->color)};
        ui::Style all;
        all.w = all.h = ui::grow();
        ui::canvas(all, paint_line, line, 0, "found_line");
    }
    ui::end();
    if (row.line < 0) file_menu(m, r, file.path);
    ui::pop_id();
    if (s.pressed) {
        choose(*f, row);
        ui::set_focus(ui::make_id("found"));
    }
    if (!s.clicked) return;
    if (row.line < 0) {
        file.closed = !file.closed;
        app::request_frame();
    } else {
        show(m, r, *f, row, clicked_twice(id));
    }
}

void keys(Model* m, Repo* r, Found* f, const Row* rows, u32 count) {
    u32 at = count;
    for (u32 i = 0; i < count && at == count; ++i)
        if (is_chosen(*f, rows[i])) at = i;
    u32 to = at;
    if (ui::key_pressed(Key::Down)) to = at == count ? 0 : at + 1;
    if (ui::key_pressed(Key::Up)) to = at == count || !at ? 0 : at - 1;
    if (ui::key_pressed(Key::PageDown)) to = at == count ? 0 : at + 15;
    if (ui::key_pressed(Key::PageUp)) to = at == count || at < 15 ? 0 : at - 15;
    if (ui::key_pressed(Key::Home)) to = 0;
    if (ui::key_pressed(Key::End)) to = count - 1;
    if (at < count) {
        FoundFile& file = f->files[rows[at].file];
        const bool name = rows[at].line < 0;
        if (name && ((ui::key_struck(Key::Right) && file.closed) || (ui::key_struck(Key::Left) && !file.closed) || ui::key_struck(Key::Enter))) {
            file.closed = !file.closed;
            app::request_frame();
        } else if (!name && ui::key_struck(Key::Enter)) {
            show(m, r, *f, rows[at], true);
            r->sheets->take_focus = true;
        } else if (!name && ui::key_struck(Key::Left)) {
            while (to && rows[to].line >= 0) --to;
        }
    }
    if (to == at) return; // (also when what is chosen is not among the rows)
    to = min_of(to, count - 1);
    if (at == to) return;
    choose(*f, rows[to]);
    show(m, r, *f, rows[to], false); // one goes through them and sees each
    ui::scroll_to("found_rows", static_cast<f64>(to) * k_row, static_cast<f64>(to + 1) * k_row);
}

} // namespace

Str found_count() { return g_count; }

void found_list(Model* m, Repo* r, Str words, bool enter, bool down) {
    Found* f = inside_search(r->folder, words, files_written(r->files));
    g_count[0] = 0;
    if (f && f->line_count) format(g_count, sizeof(g_count), "%s%u in %u file", f->more ? "pi\xC3\xB9 di " : "", f->line_count, f->file_count);
    const u64 id = ui::make_id("found");
    const ui::Focus focus = ui::focusable(id);
    ui::Style all;
    all.w = all.h = ui::grow();
    ui::begin(all, id, "found");
    ui::access_describe(AccessRole::List, "Trovati");
    Row* rows = nullptr;
    u32 count = 0;
    if (f && f->file_count) {
        rows = static_cast<Row*>(ui::frame_alloc((f->file_count + f->line_count) * sizeof(Row), alignof(Row)));
        for (u32 i = 0; i < f->file_count; ++i) {
            rows[count++] = Row{i, -1};
            for (u32 k = 0; k < f->files[i].count && !f->files[i].closed; ++k) rows[count++] = Row{i, static_cast<i32>(f->files[i].first + k)};
        }
        if (enter || down) { // the first line: under the name of its file, if that is open
            const u32 first = count > 1 && rows[1].line >= 0 ? 1 : 0;
            choose(*f, rows[first]);
            show(m, r, *f, rows[first], enter);
            if (enter) repo_sheets(m, r)->take_focus = true;
            else ui::set_focus(id);
        } else if (focus.focused) {
            keys(m, r, f, rows, count);
        }
    }
    ui::begin_scroll("found_rows", {.w = ui::grow(), .h = ui::grow()});
    const ui::ListClip clip = ui::begin_list_clip(count, k_row);
    for (u32 i = clip.first; rows && i < clip.last; ++i) row_of(m, r, f, rows[i], focus.visible);
    ui::end_list_clip(clip);
    if (!count && words.len) {
        const bool in_git = files_in_git(r->files);
        if (!in_git || words.len < 2 || (f && !inside_searching())) {
            ui::Style none;
            none.pad = ui::Edges{14, 8, 14, 0};
            ui::begin(none, 0, "none");
            ui::text(!in_git ? "Si cerca solo in un repository git" : words.len < 2 ? "Almeno due lettere" : "Non c'\xC3\xA8 in nessun file", ui::status_style());
            ui::end();
        }
    }
    ui::end_scroll();
    ui::end();
}

} // namespace orbit
