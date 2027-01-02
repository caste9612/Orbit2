#include "found.h"

#include "explorer.h"
#include "inside.h"
#include "signs.h"

namespace orbit {
namespace {

constexpr f32 k_row = 24, k_numbers = 40;
constexpr const char* k_list = "Trovati##found";

struct Row {
    u32 file = 0;
    i32 line = -1; // among all the lines found; -1: the file itself
};

struct Chosen {
    char path[520] = "";
    i32 line = -1; // of the file; -1: its name
};
Chosen g_chosen;
ui::ListState g_rows;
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

void turn(FoundFile* file) {
    file->closed = !file->closed;
    app::request_frame();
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

void row_of(Model* m, Repo* r, Found* f, u32 at, Row row) {
    FoundFile& file = f->files[row.file];
    const bool line = row.line >= 0;
    const Str name = path_name(file.path), in = path_folder(file.path);
    const u64 id = hash_bytes(&row.line, sizeof(row.line), hash_str(file.path));
    const ui::ListRow s = ui::list_row(at, {.id = id, .pad = line ? ui::Edges{} : ui::Edges{11, 0, 12, 0}, .gap = 7, .cross = ui::Align::Baseline, .cut = false,
                                            .name = line ? f->lines[row.line].text : name, .access = static_cast<u16>(line ? 0 : file.closed ? Access_Collapsed : Access_Expanded), .kind = "found_row"});
    if (s.toggled) turn(&file);
    if (line) {
        const FoundLine& l = f->lines[row.line];
        LineOf* look = static_cast<LineOf*>(ui::frame_alloc(sizeof(LineOf), alignof(LineOf)));
        *look = LineOf{l.text, l.line + 1, l.from, l.to, ui::group_color(r->color)};
        ui::Style all;
        all.w = all.h = ui::grow();
        ui::canvas(all, paint_line, look, 0, "found_line");
        return;
    }
    ui::push_id(id);
    file_menu(m, r, file.path);
    ui::pop_id();
    folder_arrow(!file.closed);
    file_sign(name);
    ui::TextStyle words;
    words.ellipsis = true;
    ui::text(name, words);
    if (in.len) {
        ui::TextStyle folder = ui::status_style();
        folder.ellipsis = true;
        ui::text(in, folder);
    }
    ui::spacer();
    ui::textf(ui::status_style(), "%u", file.count);
}

// Right and Left on the name of a file open and close it; Left on a line goes to the name it is under.
void sideways(Found* f, const Row* rows) {
    const i32 at = g_rows.selected;
    if (!g_rows.keys || at < 0) return;
    FoundFile& file = f->files[rows[at].file];
    const bool left = ui::key_struck(Key::Left);
    if (rows[at].line >= 0) {
        while (left && rows[g_rows.selected].line >= 0) --g_rows.selected;
    } else if (file.closed ? ui::key_struck(Key::Right) : left) {
        turn(&file);
    }
}

} // namespace

Str found_count() { return g_count; }
u64 found_id() { return ui::make_id(k_list); }

void found_list(Model* m, Repo* r, Str words, bool enter, bool down) {
    Found* f = inside_search(r->folder, words, files_written(r->files));
    g_count[0] = 0;
    if (f && f->line_count) format(g_count, sizeof(g_count), "%s%u in %u file", f->more ? "pi\xC3\xB9 di " : "", f->line_count, f->file_count);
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
            else ui::set_focus(found_id());
        }
    }
    i32 at = -1;
    for (u32 i = 0; i < count && at < 0; ++i)
        if (is_chosen(*f, rows[i])) at = static_cast<i32>(i);
    g_rows.selected = at;
    ui::begin_list(k_list, count, k_row, &g_rows, {.w = ui::grow(), .h = ui::grow()}, {.hover = ui::theme().control});
    const bool walked = g_rows.selected != at;
    if (rows) sideways(f, rows);
    for (u32 i = g_rows.first; rows && i < g_rows.last; ++i) row_of(m, r, f, i, rows[i]);
    ui::list_under();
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
    ui::end_list();
    if (!rows) return;
    if (g_rows.selected != at) choose(*f, rows[g_rows.selected]);
    if (walked) show(m, r, *f, rows[g_rows.selected], false); // one goes through them and sees each
    if (const i32 on = g_rows.entered >= 0 ? g_rows.entered : g_rows.clicked; on >= 0) {
        const Row row = rows[on];
        if (row.line < 0) turn(&f->files[row.file]);
        else show(m, r, *f, row, g_rows.entered >= 0 || g_rows.clicked_twice);
        if (row.line >= 0 && g_rows.entered >= 0) r->sheets->take_focus = true;
    }
}

} // namespace orbit
