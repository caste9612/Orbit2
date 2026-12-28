#include "page.h"

#include "html.h"
#include "link_path.h"
#include "signs.h"

namespace orbit {

using namespace edit;

namespace {
bool drawing(const Sheet& sheet) { return gfx::image_is_drawing(sheet.path) && !is_site(sheet); }
constexpr u32 k_longest_page = 2u << 20; // past it, it is a text: nobody reads that much, and it would take a while to lay out
}

bool page_can(const Sheet& sheet) {
    const Document& d = sheet.text;
    if (is_site(sheet)) return sheet.there;
    return sheet.path[0] && sheet.there && !sheet.picture && !d.loading && d.state == DocState::Ready && buffer_len(d.buffer) &&
           (drawing(sheet) || (sheet.whole && html_is(sheet.path)) || (d.language == Language::Markdown && buffer_len(d.buffer) <= k_longest_page));
}

bool page_shown(const Sheet& sheet) { return !sheet.writing && page_can(sheet); }

bool drawing_shown(const Sheet& sheet) { return page_shown(sheet) && drawing(sheet); }

bool html_shown(const Sheet& sheet) { return page_shown(sheet) && (html_is(sheet.path) || is_site(sheet)); }

void page_turn(Sheet* sheet, bool as_page) {
    if (as_page == page_shown(*sheet) || is_site(*sheet)) return;
    Document* d = &sheet->text;
    sheet->writing = !as_page;
    app::request_frame();
    if (as_page) {
        u32 sub = 0;
        sheet->page_line = d->line_l > 0 ? static_cast<i32>(document_line_at_row(*d, static_cast<u64>(max_of(0.0, d->shown_y) / static_cast<f64>(d->line_l)), &sub)) : 0;
        return;
    }
    const u32 line = sheet->paged ? min_of(ui::reader_line(sheet->page), d->buffer.line_count - 1) : 0;
    if (d->line_l <= 0) return ui::editor_go_to_line(d, line); // it has never been on the screen
    d->caret.at = d->caret.anchor = buffer_line_start(d->buffer, line);
    d->scroll_y = d->shown_y = static_cast<f64>(document_row_of_line(*d, line)) * static_cast<f64>(d->line_l);
}

ui::Reader* page_ready(Sheet* sheet) {
    Document* d = &sheet->text;
    if (!sheet->paged) {
        ui::reader_init(&sheet->page);
        sheet->paged = true;
        sheet->page_of = d->buffer.revision + 1;
    }
    if (sheet->page_of != d->buffer.revision) {
        ui::reader_set(&sheet->page, buffer_text(&d->buffer));
        sheet->page_of = d->buffer.revision;
    }
    return &sheet->page;
}

ui::ReaderSignal page_show(Sheet* sheet, const char* repository, const Lettering& text, ui::Color color, const ui::ReaderInput& in) {
    page_ready(sheet);
    if (sheet->page_line >= 0) ui::reader_show_line(&sheet->page, static_cast<u32>(sheet->page_line));
    if (sheet->page_heading[0]) ui::reader_show_heading(&sheet->page, sheet->page_heading);
    sheet->page_line = -1;
    sheet->page_heading[0] = 0;
    ui::ReaderLook look;
    look.font_mono = lettering_font(text);
    look.size = static_cast<f32>(text.size + 1);
    look.link = look.found = color;
    look.code = code_colors();
    look.marked = added_color();
    look.changes = &sheet->text;
    struct Whose {
        Sheet* sheet;
        const char* repository;
    } whose{sheet, repository};
    look.user = &whose;
    look.picture = [](void* user, Str source, i32 side) { // those of the repository; nothing is taken from the net
        const Whose& of = *static_cast<const Whose*>(user);
        LinkPath to;
        if (!link_path(of.sheet->path, source, &to) || !(is_picture(to.path) || gfx::image_is_drawing(to.path))) return ui::ReaderPicture{.failed = true};
        char path[1200];
        if (of.sheet->invented) format(path, sizeof(path), "%s", to.path);
        else format(path, sizeof(path), "%s/%s", of.repository, to.path);
        return app::page_picture(&of.sheet->pictures, path, side);
    };
    return ui::reader(&sheet->page, look, in);
}

} // namespace orbit
