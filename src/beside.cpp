#include "beside.h"

#include "days_page.h"
#include "explorer.h"
#include "find.h"
#include "notes.h"
#include "signs.h"

namespace orbit {
namespace {

constexpr f32 k_header = 34;

Str file_name(const Sheet& sheet) {
    usize from = std::strlen(sheet.path);
    while (from && sheet.path[from - 1] != '/') --from;
    return sheet.path + from;
}

f32 tab_wants(const Sheet& sheet) { return min_of(ui::measure_text(file_name(sheet)).width / ui::scale() + 82, 260.0f); }

void sheet_tab(Repo* r, u32 which, f32 room) {
    const ui::Theme& t = ui::theme();
    Sheets* s = r->sheets;
    Sheet* sheet = s->items[which];
    const bool chosen = which == s->current && !r->days, notes = !which;
    const Str name = notes ? Str("Appunti") : file_name(*sheet);
    ui::push_id(notes ? 1 : ui::make_id(sheet->path));
    const u64 id = ui::make_id("sheet");
    const ui::Signal signal = ui::interact(id);
    const ui::Focus focus = ui::focusable(id);
    if (!notes) ui::tooltip(sheet->path);
    ui::Style tab;
    tab.dir = ui::Dir::Row;
    if (!notes) tab.w = ui::px(room);
    const bool closes = !notes && (chosen || room >= tab_wants(*sheet)); // where there is little room, it is for the name
    tab.h = ui::grow();
    tab.clip = true;
    tab.pad = ui::Edges{12, 0, notes ? 14.0f : closes ? 3.0f : 10.0f, 0};
    tab.gap = 7;
    tab.cross = ui::Align::Center;
    tab.bg = chosen ? t.well : gfx::fade(t.control, ui::animate(id, 0, signal.hovered ? 1.0f : 0.0f, 30.0f));
    tab.ring = focus.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(tab, id, "sheet_tab");
    ui::access_describe(AccessRole::Tab, name, sheet_unsaved(*sheet) ? "da salvare" : "", chosen ? Access_Selected : 0);
    if (notes) ui::icon(ui::Icon::Edit, chosen ? t.text : t.text_muted, 14);
    else file_sign(name);
    ui::TextStyle words;
    words.ellipsis = true;
    words.color = chosen ? t.text : sheet->passing ? t.text_disabled : t.text_muted; // one that is only looked at is lighter
    ui::text(name, words);
    if (closes) {
        ui::spacer();
        if (ui::icon_button(ui::Icon::Close, "close")) sheet_close(s, which);
        ui::tooltip("Chiude il file");
    }
    ui::end();
    ui::pop_id();
    ui::divider();
    if (signal.pressed || (focus.focused && ui::key_struck(Key::Enter))) {
        if (chosen && signal.pressed) sheet->passing = false; // pressed again: it is to stay
        r->days = false;
        sheet_show(s, which);
        s->take_focus = true;
    }
    if (!notes && signal.hovered && ui::input().pressed[2]) sheet_close(s, which);
}

// Between the notes and the files: how the repository has changed.
void days_tab(Repo* r) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("days_tab");
    const ui::Signal signal = ui::interact(id);
    const ui::Focus focus = ui::focusable(id);
    ui::Style tab;
    tab.dir = ui::Dir::Row;
    tab.h = ui::grow();
    tab.pad = ui::Edges{12, 0, 14, 0};
    tab.gap = 7;
    tab.cross = ui::Align::Center;
    tab.bg = r->days ? t.well : gfx::fade(t.control, ui::animate(id, 0, signal.hovered ? 1.0f : 0.0f, 30.0f));
    tab.ring = focus.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(tab, id, "days_tab");
    ui::access_describe(AccessRole::Tab, "Giorni", {}, r->days ? Access_Selected : 0);
    ui::icon(ui::Icon::Clock, r->days ? t.text : t.text_muted, 14);
    ui::TextStyle words;
    words.color = r->days ? t.text : t.text_muted;
    ui::text("Giorni", words);
    ui::end();
    ui::divider();
    if (signal.pressed || (focus.focused && ui::key_struck(Key::Enter))) {
        Sheet* sheet = sheet_now(r->sheets);
        if (!r->days && sheet->there) sheet_left(r->sheets, sheet);
        r->days = true;
        app::request_frame();
    }
}

// The file here and the one on the disk have gone different ways, or it cannot be written: the user chooses.
void trouble(Sheets* s, Sheet* sheet) {
    const edit::OnDisk disk = sheet->text.on_disk;
    if (sheet->text.saving || sheet->text.refreshing || (disk == edit::OnDisk::Same && !sheet->problem)) return;
    const ui::Theme& t = ui::theme();
    ui::Style strip;
    strip.dir = ui::Dir::Row;
    strip.w = ui::grow();
    strip.h = ui::px(k_header);
    strip.pad = ui::Edges{14, 0, 8, 0};
    strip.gap = 8;
    strip.cross = ui::Align::Center;
    strip.bg = gfx::mix(t.surface, t.control, 0.6f);
    ui::begin(strip, 0, "trouble");
    ui::Style mark; // it waits for the user, as a chat may
    mark.w = mark.h = ui::px(7);
    mark.bg = t.accent;
    ui::box(mark, 0, "waiting");
    ui::TextStyle words;
    words.ellipsis = true;
    if (disk == edit::OnDisk::Changed) {
        ui::text("\xC3\x88 cambiato anche sul disco", words);
        ui::spacer();
        if (ui::button("Tieni il mio")) sheet_save(s, sheet);
        if (ui::button("Prendi quello")) edit::document_refresh(&sheet->text);
    } else if (disk == edit::OnDisk::Gone) {
        ui::text("Il file non c'\xC3\xA8 pi\xC3\xB9", words);
        ui::spacer();
        if (ui::button("Rimettilo")) sheet_save(s, sheet);
    } else {
        ui::text(sheet->problem, words);
        ui::spacer();
        if (ui::button("Riprova")) sheet_save(s, sheet);
    }
    ui::end();
}

// What there is in place of the text.
void no_text(const Repo& r, const Sheet& sheet) {
    ui::Style page;
    page.w = page.h = ui::grow();
    page.main = page.cross = ui::Align::Center;
    page.gap = 14;
    page.bg = ui::theme().well;
    ui::begin(page, 0, "no_text");
    ui::TextStyle words;
    words.color = ui::theme().text_muted;
    if (sheet.there && sheet.text.state == edit::DocState::Failed) { // (while it is read, nothing: it is a moment)
        ui::text(sheet.text.failure, words);
        if (ui::button(ui::Icon::Folder, "Mostra in Windows")) show_outside(r, sheet.path);
    }
    ui::end();
}

void picture_page(const Repo& r, Sheet* sheet) {
    ui::Style page;
    page.w = page.h = ui::grow();
    page.bg = ui::theme().well;
    page.main = page.cross = ui::Align::Center;
    page.gap = 14;
    app::begin_picture_view("picture", sheet->text.path, {}, &sheet->look, page);
    if (sheet->look.failed) {
        ui::TextStyle words;
        words.color = ui::theme().text_muted;
        ui::text(sheet->text.failure, words);
        if (ui::button(ui::Icon::Folder, "Mostra in Windows")) show_outside(r, sheet->path);
    }
    app::end_picture_view();
}

void begin_foot() {
    ui::separator();
    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.h = ui::px(27);
    foot.pad = ui::Edges{12, 0, 5, 0};
    foot.gap = 8;
    foot.cross = ui::Align::Center;
    foot.bg = ui::theme().bg;
    ui::begin(foot, 0, "beside_footer");
}

bool selects(const Sheet& notes) { return notes.text.caret.at != notes.text.caret.anchor; }

// "Manda a «Tema chiaro»", with the arrow in the color of the repository.
bool send_button(const Repo& r, const Sheet& notes, Str to, bool something) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("send");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    const bool can = to.len && something;
    ui::Style plate;
    plate.dir = ui::Dir::Row;
    plate.h = ui::px(21);
    plate.pad = ui::Edges{7, 0, 9, 0};
    plate.gap = 7;
    plate.cross = ui::Align::Center;
    plate.radius = t.radius;
    if (can) plate.bg = gfx::mix(t.control, t.control_hover, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    plate.ring = f.visible ? ui::Ring::Outside : ui::Ring::None;
    ui::begin(plate, id, "send");
    ui::icon(ui::Icon::ArrowRight, can ? repo_color(r.color) : t.text_disabled, 13);
    ui::TextStyle words;
    words.ellipsis = true;
    words.size = 12.5f;
    words.color = can ? t.text : t.text_disabled;
    const char* const text = !to.len ? "Nessuna chat pronta" : selects(notes) ? "Manda la selezione a \xC2\xAB%s\xC2\xBB" : "Manda a \xC2\xAB%s\xC2\xBB";
    if (to.len) ui::textf(words, text, to);
    else ui::text(text, words);
    ui::access_describe(AccessRole::Button, "Manda alla chat", to, can ? 0 : Access_Disabled);
    ui::end();
    if (can) ui::tooltip("Lo scrive nella chat. L'Invio lo dai tu");
    return can && (s.clicked || (f.focused && ui::key_struck(Key::Enter)));
}

} // namespace

Str beside_take(Repo* r, Arena* arena) {
    Sheet* notes = r->sheets ? r->sheets->items[0] : nullptr;
    if (!notes || !notes->there || notes->text.state != edit::DocState::Ready || notes->text.loading) return {};
    edit::Document* d = &notes->text;
    if (selects(*notes)) return edit::buffer_range(d->buffer, min_of(d->caret.at, d->caret.anchor), max_of(d->caret.at, d->caret.anchor), arena);
    return piece_text(*d, piece_at(d, edit::buffer_line_of(d->buffer, d->caret.at)), arena);
}

BesideSignal beside(Repo* r, f32 width, Str to, const Lettering& text) {
    const ui::Theme& t = ui::theme();
    Sheets* s = r->sheets;
    BesideSignal out;
    ui::push_id(ui::make_id(r->folder));
    ui::Style panel;
    panel.w = ui::px(width);
    panel.h = ui::grow();
    panel.bg = t.well;
    panel.clip = true;
    ui::begin(panel, 0, "beside");

    ui::Style head;
    head.dir = ui::Dir::Row;
    head.w = ui::grow();
    head.h = ui::px(k_header);
    head.pad = ui::Edges{0, 0, 3, 0};
    head.cross = ui::Align::Center;
    head.bg = t.surface;
    ui::begin(head, 0, "beside_header");
    const u32 count = s->count;
    const bool in_git = r->files && files_in_git(r->files);
    // The one in front has its whole name, and the others share what is left: each what it wants, if there is room for all.
    const f32 room = width - 34 - 92 - (in_git ? 82.0f : 0.0f) - static_cast<f32>(count);
    f32 wanted = 0;
    for (u32 i = 1; i < count; ++i) wanted += tab_wants(*s->items[i]);
    const u32 others = count - 1 - (s->current ? 1 : 0);
    const f32 front = s->current ? min_of(tab_wants(*sheet_now(s)), max_of(others ? room * 0.6f : room, 40.0f)) : 0;
    const f32 each = others ? max_of((room - front) / static_cast<f32>(others), 40.0f) : 0;
    for (u32 i = 0; i < count; ++i) {
        const f32 wants = i ? tab_wants(*s->items[i]) : 0;
        sheet_tab(r, i, i == s->current ? front : wanted <= room ? wants : min_of(wants, each));
        if (!i && in_git) days_tab(r);
    }
    ui::spacer();
    if (ui::icon_button(ui::Icon::Close, "close")) out.close = true;
    ui::tooltip("Chiude appunti e file (Ctrl Maiusc E)");
    ui::end();
    if (r->days && in_git) {
        days_page(r, width);
        ui::end();
        ui::pop_id();
        return out;
    }

    Sheet* sheet = sheet_now(s);
    edit::Document* d = &sheet->text;
    const bool notes = !sheet->path[0];
    if (sheet->there) trouble(s, sheet);
    bool here = false, something = false;
    if (sheet->picture) {
        picture_page(*r, sheet);
        s->take_focus = false;
    } else if (!sheet->there || d->loading || d->state != edit::DocState::Ready) {
        no_text(*r, *sheet);
        if (sheet->there && d->state == edit::DocState::Failed) s->take_focus = false;
    } else {
        ui::EditorLook look;
        look.font = lettering_font(text);
        look.font_medium = lettering_heavier(text);
        look.size = static_cast<f32>(text.size + (notes ? 1 : 0));
        look.line = static_cast<f32>(static_cast<i32>(look.size * 1.6f + 0.01f));
        ui::EditorInput in;
        if (!s->wanted[0]) { // else it is for the one that is about to be in front
            in.take_focus = s->take_focus;
            s->take_focus = false;
        }
        if (notes) {
            look.numbers = look.current_line = false;
            look.hint = "Prepara qui i prompt. Una riga vuota li divide, un titolo con # li tiene insieme.";
            in.wrap = true;
            const Piece piece = piece_at(d, edit::buffer_line_of(d->buffer, d->caret.at));
            Scratch scratch;
            something = selects(*sheet) || piece_text(*d, piece, scratch.arena).len;
            if (!selects(*sheet)) { // the lines that would go
                in.block_from = piece.from;
                in.block_to = piece.to;
                in.block = repo_color(r->color);
            }
        } else {
            in.wrap = edit::habits_of(d->language).lists; // what is written for people
            look.marked = added_color();
            look.cut = removed_color();
        }
        find_look(d, &look, &in, repo_color(r->color));
        bool found = false;
        const bool looking = find_strip(d, width, &found);
        in.take_focus = in.take_focus || found; // the keyboard goes back to the text, where one has come to
        const ui::EditorSignal signal = ui::editor(d, look, in);
        here = (signal.focused || looking || found) && ui::window_active();
        if (signal.zoom != 0) out.larger = signal.zoom > 0 ? 1 : -1;
    }
    if (sheet->here && !here) sheet_left(s, sheet); // to a chat, to another program: it is saved, and they find it
    sheet->here = here;
    out.in_notes = here && notes;
    out.in_file = here && !notes;

    begin_foot();
    if (notes) {
        out.send = send_button(*r, *sheet, to, something);
        ui::spacer();
        if (here && something && to.len && width > 380) ui::text("Ctrl Invio", ui::status_style());
    } else {
        ui::TextStyle where = ui::status_style();
        where.ellipsis = true;
        ui::text(sheet->path, where);
        const FileChange* change = r->files && files_in_git(r->files) ? files_change(r->files, sheet->path) : nullptr;
        if (change && change->change == Change::New) {
            ui::TextStyle fresh = ui::status_style();
            fresh.color = added_color();
            ui::text("nuovo", fresh);
        } else if (change) {
            line_counts(change->added, change->removed);
        }
        if (sheet->hunk_count && sheet->there && d->state == edit::DocState::Ready && !d->loading) { // from one to the other
            if (ui::icon_button(ui::Icon::ArrowUp, "change_before")) out.change = -1;
            ui::tooltip("Le righe cambiate prima (Maiusc F7)");
            if (ui::icon_button(ui::Icon::ArrowDown, "change_after")) out.change = 1;
            ui::tooltip("Le righe cambiate dopo (F7)");
        }
        ui::spacer();
        if (sheet_unsaved(*sheet)) ui::text("da salvare", ui::status_style());
        if (sheet->there && d->state == edit::DocState::Ready && !d->loading) {
            u32 line = 0, column = 0;
            ui::editor_position(*d, &line, &column);
            char number[32]; // a name, and not a quantity: no gap in it
            format(number, sizeof(number), "Riga %u", line);
            ui::text(ui::frame_str(number), ui::status_style());
        } else if (sheet->look.file_width) {
            ui::textf(ui::status_style(), "%d \xC3\x97 %d", sheet->look.file_width, sheet->look.file_height);
        }
    }
    if (sheet->there && d->state == edit::DocState::Ready) {
        out.find = ui::icon_button(ui::Icon::Search, "find_in_it");
        ui::tooltip(notes ? "Cerca negli appunti (Ctrl F)" : "Cerca nel file (Ctrl F)");
    }
    ui::end();
    ui::end();
    ui::pop_id();
    return out;
}

} // namespace orbit
