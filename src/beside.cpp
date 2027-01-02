#include "beside.h"

#include "commands.h"
#include "explorer.h"
#include "find.h"
#include "html.h"
#include "notes.h"
#include "page.h"
#include "past_page.h"
#include "signs.h"
#include "site_address.h"

namespace orbit {
namespace {

constexpr f32 k_header = 34;
constexpr f32 k_foot = 27;

Str file_name(const Sheet& sheet) {
    if (is_site(sheet)) return site_name(sheet.path);
    usize from = std::strlen(sheet.path);
    while (from && sheet.path[from - 1] != '/') --from;
    return sheet.path + from;
}

f32 tab_wants(const Sheet& sheet) { return min_of(ui::measure_text(file_name(sheet)).width / ui::scale() + 82, 260.0f); }

constexpr f32 k_small_tab = 38, k_least_named = 76; // its sign and no name; the first letters of its name

void sheet_tab(Repo* r, u32 which, f32 room, bool in_words) {
    const ui::Theme& t = ui::theme();
    Sheets* s = r->sheets;
    Sheet* sheet = s->items[which];
    const bool chosen = which == s->current, notes = !which;
    const Str name = notes ? Str("Scratchpad") : file_name(*sheet);
    const bool site = is_site(*sheet);
    ui::push_id(notes ? 1 : ui::make_id(site ? site_origin(sheet->path) : Str(sheet->path)));
    const u64 id = ui::make_id("sheet");
    const ui::Signal signal = ui::interact(id);
    const ui::Focus focus = ui::focusable(id);
    if (!notes) ui::tooltip(sheet->path);
    else if (!in_words) ui::tooltip(name);
    if (!notes && ui::begin_context_menu("menu")) {
        if (ui::menu_item(ui::Icon::Close, "&Chiudi", ui::keys_text(k_close.keys))) repo_close_sheet(r, which);
        if (ui::menu_item("Chiudi gli &altri", {}, {.enabled = s->count > 2})) {
            sheet_show(s, which);
            for (u32 i = 1; i < s->count; ++i)
                if (i != which) sheet_close(s, i);
        }
        ui::menu_separator();
        if (site && ui::menu_item(ui::Icon::Copy, "C&opia l'indirizzo")) ui::clipboard_set(sheet->path);
        if (!site && ui::menu_item(ui::Icon::File, "Mostra nell'al&bero")) {
            if (r->git) r->beside = true; // the file stays where it is
            r->git = r->git_file = false;
            files_reveal(r->files, sheet->path);
        }
        if (!site && ui::menu_item(ui::Icon::Copy, "C&opia il percorso")) copy_path(*r, sheet->path, true);
        if (!site && ui::menu_item(ui::Icon::Folder, "Mostra in Win&dows")) show_outside(*r, sheet->path);
        ui::end_menu();
    }
    ui::Style tab;
    tab.dir = ui::Dir::Row;
    if (!notes) tab.w = ui::px(room);
    const bool closes = !notes && (chosen || room >= tab_wants(*sheet)); // where there is little room, it is for the name
    tab.h = ui::grow();
    tab.clip = true;
    tab.pad = ui::Edges{12, 0, notes && in_words ? 14.0f : closes ? 3.0f : 10.0f, 0};
    tab.gap = 7;
    tab.cross = ui::Align::Baseline;
    tab.bg = chosen ? t.well : gfx::fade(t.control, ui::animate(id, 0, signal.hovered ? 1.0f : 0.0f, 30.0f));
    tab.ring = focus.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(tab, id, "sheet_tab");
    ui::access_describe(AccessRole::TabItem, name, sheet_unsaved(*sheet) ? "da salvare" : "", chosen ? Access_Selected : 0);
    if (notes) ui::icon(ui::Icon::Edit, chosen ? t.text : t.text_muted, 14);
    else if (site) ui::icon(ui::Icon::Globe, chosen ? t.text : t.text_muted, 14);
    else file_sign(name);
    ui::TextStyle words;
    words.ellipsis = !notes;
    words.color = chosen ? t.text : sheet->passing ? t.text_disabled : t.text_muted; // one that is only looked at is lighter
    if (in_words) ui::text(name, words);
    if (closes) {
        ui::spacer();
        if (ui::icon_button(ui::Icon::Close, "close")) repo_close_sheet(r, which);
        ui::tooltip("Chiude il file");
    }
    ui::end();
    ui::pop_id();
    ui::divider();
    if (signal.pressed || signal.clicked || (focus.keys && ui::key_struck(Key::Enter))) {
        if (chosen && signal.pressed) sheet->passing = false; // pressed again: it is to stay
        sheet_show(s, which);
        s->take_focus = true;
    }
    if (!notes && signal.hovered && ui::input().pressed[2]) repo_close_sheet(r, which);
}

// Over the history, a file of those that have changed: the way back to it, and its name.
bool back_to_history() {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("history");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::Style tab;
    tab.dir = ui::Dir::Row;
    tab.h = ui::grow();
    tab.pad = ui::Edges{12, 0, 14, 0};
    tab.gap = 7;
    tab.cross = ui::Align::Baseline;
    tab.bg = gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    tab.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(tab, id, "to_history");
    ui::access_describe(AccessRole::Button, "History");
    ui::icon(ui::Icon::ArrowLeft, t.text_muted, 14);
    ui::TextStyle words;
    words.color = gfx::mix(t.text_muted, t.text, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    ui::text("History", words);
    ui::end();
    ui::tooltip(with_keys("Torna alla History", k_close));
    ui::divider();
    return s.clicked || (f.keys && ui::key_struck(Key::Enter));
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
    strip.pad = ui::Edges{12, 0, 8, 0}; // as the tabs over it, and the foot
    strip.gap = 8;
    strip.cross = ui::Align::Baseline;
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
    app::begin_picture_view("picture", sheet->invented ? sheet->path : sheet->text.path, {}, &sheet->look, page);
    if (sheet->look.failed) {
        ui::TextStyle words;
        words.color = ui::theme().text_muted;
        ui::text(sheet->text.failure, words);
        if (ui::button(ui::Icon::Folder, "Mostra in Windows")) show_outside(r, sheet->path);
    }
    app::end_picture_view();
}

void picture_size(const Sheet& sheet) { ui::textf(ui::status_style(), "%d \xC3\x97 %d", sheet.look.file_width, sheet.look.file_height); }

void begin_foot() {
    ui::separator();
    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.h = ui::px(k_foot);
    foot.pad = ui::Edges{12, 0, 5, 0};
    foot.gap = 8;
    foot.cross = ui::Align::Baseline;
    foot.bg = ui::theme().bg;
    ui::begin(foot, 0, "beside_footer");
}

// Between what is before the caret and what is after it, with one space on each side and not two.
Str as_a_word(const edit::Document& d, Str text) {
    Scratch scratch;
    const u32 from = min_of(d.caret.at, d.caret.anchor), to = max_of(d.caret.at, d.caret.anchor);
    const Str before = edit::buffer_range(d.buffer, from ? from - 1 : 0, from, scratch.arena);
    const Str after = edit::buffer_range(d.buffer, to, min_of(to + 1, edit::buffer_len(d.buffer)), scratch.arena);
    const auto blank = [](Str s) { return s.len && (s.ptr[0] == ' ' || s.ptr[0] == '\n' || s.ptr[0] == '\t'); };
    if (text.len && text.ptr[text.len - 1] == ' ' && after.len && after.ptr[0] == ' ') --text.len;
    if (!before.len || blank(before) || before.ptr[0] == '(') return text;
    char* apart = static_cast<char*>(ui::frame_alloc(text.len + 2, 1));
    return Str(apart, format(apart, text.len + 2, " %s", text));
}

bool selects(const Sheet& notes) { return notes.text.caret.at != notes.text.caret.anchor; }

bool for_people(const Sheet& sheet) { return edit::habits_of(sheet.text.language).lists; }

// Of the right button, on the text declared just before.
void text_menu(Sheets* s, Sheet* of, BesideSignal* out) {
    const Sheet& sheet = *of;
    if (!ui::begin_context_menu("text_menu")) return;
    const bool some = selects(sheet), notes = !sheet.path[0];
    const auto row = [s](ui::Icon icon, Str label, ui::Keys keys, ui::EditorCommand command, bool enabled = true) {
        if (!ui::menu_item(icon, label, ui::keys_text(keys), {.enabled = enabled})) return;
        s->command = command;
        s->take_focus = true;
        app::request_frame();
    };
    row(ui::Icon::None, "&Taglia", {Key::X, Mod_Ctrl}, ui::EditorCommand::Cut, some);
    row(ui::Icon::Copy, "&Copia", {Key::C, Mod_Ctrl}, ui::EditorCommand::Copy, some);
    row(ui::Icon::None, "&Incolla", {Key::V, Mod_Ctrl}, ui::EditorCommand::Paste);
    ui::menu_separator();
    if (!notes) row(ui::Icon::None, "Co&mmenta", {Key::Slash, Mod_Ctrl}, ui::EditorCommand::Comment);
    row(ui::Icon::None, "&Duplica", {Key::D, Mod_Ctrl}, ui::EditorCommand::Duplicate);
    row(ui::Icon::ArrowUp, "Sposta &su", {Key::Up, Mod_Ctrl | Mod_Shift}, ui::EditorCommand::LineUp);
    row(ui::Icon::ArrowDown, "Sposta &gi\xC3\xB9", {Key::Down, Mod_Ctrl | Mod_Shift}, ui::EditorCommand::LineDown);
    if (edit::Hunk piece; !notes && edit::document_hunk(sheet.text, edit::buffer_line_of(sheet.text.buffer, sheet.text.caret.at), &piece)) {
        ui::menu_separator();
        if (ui::menu_item(ui::Icon::Undo, "Re&vert")) sheet_revert(s, of, piece);
    }
    ui::menu_separator();
    out->find = ui::menu_item(ui::Icon::Search, "C&erca", ui::keys_text({Key::F, Mod_Ctrl}));
    out->replace = ui::menu_item(ui::Icon::Edit, "S&ostituisci", ui::keys_text({Key::H, Mod_Ctrl}));
    if (!notes) out->line = ui::menu_item(ui::Icon::None, "Vai alla &riga", ui::keys_text({Key::G, Mod_Ctrl}));
    if (!notes && !for_people(sheet)) {
        ui::menu_separator();
        out->wrap = ui::menu_item(ui::Icon::None, "Righe lunghe a ca&po", ui::keys_text(k_wrap.keys), {.checked = s->wrap});
    }
    ui::end_menu();
}

// The same, on a page.
void page_menu(Sheets* s, const Sheet& sheet, BesideSignal* out) {
    if (!ui::begin_context_menu("page_menu")) return;
    const auto row = [s](ui::Icon icon, Str label, ui::Keys keys, ui::EditorCommand command, bool enabled = true) {
        if (!ui::menu_item(icon, label, ui::keys_text(keys), {.enabled = enabled})) return;
        s->command = command;
        s->take_focus = true;
        app::request_frame();
    };
    row(ui::Icon::Copy, "&Copia", {Key::C, Mod_Ctrl}, ui::EditorCommand::Copy, ui::reader_selected(sheet.page).len != 0);
    row(ui::Icon::None, "Seleziona &tutto", {Key::A, Mod_Ctrl}, ui::EditorCommand::SelectAll);
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Edit, "&Scrivi", ui::keys_text(k_read.keys))) out->turn = -1;
    ui::end_menu();
}

// And on one that the browser shows: what is copied is what was chosen in it, or the link that was pointed at.
void html_menu(BesideSignal* out, bool site) {
    if (!ui::begin_context_menu("html_menu")) return;
    const web::Pointed at = html_pointed();
    if (ui::menu_item(ui::Icon::Aim, "&Indica nello Scratchpad")) html_point_there();
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Copy, "&Copia", ui::keys_text({Key::C, Mod_Ctrl}), {.enabled = at.selection.len != 0})) ui::clipboard_set(at.selection);
    if (at.link.len && ui::menu_item(ui::Icon::None, "Copia il &collegamento")) ui::clipboard_set(at.link);
    if (ui::menu_item(ui::Icon::None, "Seleziona &tutto", ui::keys_text({Key::A, Mod_Ctrl}))) html_select_all();
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Refresh, "Rica&rica", ui::keys_text(k_again.keys))) html_again();
    if (!site && ui::menu_item(ui::Icon::Edit, "&Scrivi", ui::keys_text(k_read.keys))) out->turn = -1;
    out->outside = ui::menu_item(ui::Icon::None, "Apri nel &browser");
    ui::end_menu();
}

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
    plate.cross = ui::Align::Baseline;
    plate.radius = t.radius;
    if (can) plate.bg = gfx::mix(t.control, t.control_hover, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    plate.ring = f.visible ? ui::Ring::Outside : ui::Ring::None;
    ui::begin(plate, id, "send");
    ui::icon(ui::Icon::ArrowRight, can ? ui::group_color(r.color) : t.text_disabled, 13);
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
    return can && (s.clicked || (f.keys && ui::key_struck(Key::Enter)));
}

} // namespace

Str beside_take(Repo* r, Arena* arena) {
    Sheet* notes = r->sheets ? r->sheets->items[0] : nullptr;
    if (!notes || !notes->there || notes->text.state != edit::DocState::Ready || notes->text.loading) return {};
    edit::Document* d = &notes->text;
    if (selects(*notes)) return edit::buffer_range(d->buffer, min_of(d->caret.at, d->caret.anchor), max_of(d->caret.at, d->caret.anchor), arena);
    return piece_text(*d, piece_at(d, edit::buffer_line_of(d->buffer, d->caret.at)), arena);
}

bool beside_on_notes(const Repo& r) {
    const Sheets* s = r.sheets;
    if (!repo_sheet(r) || s->current || !s->items[0]->there || s->items[0]->text.state != edit::DocState::Ready || s->items[0]->text.loading) return false;
    ui::push_id(ui::make_id(r.folder));
    ui::Rect all = ui::last_rect(ui::make_id("beside"));
    ui::pop_id();
    all.y0 += k_header * ui::scale(); // on the text, and not on what is above and below it
    all.y1 -= k_foot * ui::scale();
    return gfx::rect_contains(all, ui::input().mouse_x, ui::input().mouse_y);
}

// The notes, and the files that are open: that in front has its whole name, and the others share what is left. Where that is
// little the notes say their name only in front; where it is less, the files there is no room for are in a menu.
void sheet_tabs(Repo* r, f32 width) {
    Sheets* s = r->sheets;
    const u32 count = s->count;
    const bool on_notes = !s->current;
    f32* wants = static_cast<f32*>(ui::frame_alloc(sizeof(f32) * count, alignof(f32)));
    for (u32 i = 1; i < count; ++i) wants[i - 1] = tab_wants(*s->items[i]);
    f32 room = width - 34 - 92 - static_cast<f32>(count);
    const bool in_words = (s->current ? wants[s->current - 1] : 0) + static_cast<f32>(count - 1 - (s->current ? 1 : 0)) * k_least_named <= room;
    if (!in_words) room += on_notes ? 0.0f : 54.0f;
    const int files = static_cast<int>(count) - 1;
    const ui::TabsFit fit = ui::tabs_fit(wants, files, static_cast<int>(s->current) - 1, room, k_small_tab, 40, static_cast<int>(s->first_tab));
    s->first_tab = static_cast<u32>(fit.first);
    const f32 each = fit.each < k_least_named ? min_of(fit.each, k_small_tab) : fit.each;
    sheet_tab(r, 0, 0, in_words || on_notes);
    const u32 from = 1 + s->first_tab, past = from + static_cast<u32>(fit.shown);
    for (u32 i = from; i < past; ++i) {
        const f32 its = i == s->current ? fit.front : min_of(wants[i - 1], each);
        sheet_tab(r, i, its, i == s->current || its > k_small_tab);
    }
    if (fit.shown == files) return;
    char more[8];
    format(more, sizeof(more), "+%d", files - fit.shown);
    if (!ui::begin_menu(ui::frame_str(more))) return;
    for (u32 i = 1; i < count; ++i) {
        if (i >= from && i < past) continue;
        ui::push_id(static_cast<u64>(i));
        if (ui::menu_item(s->items[i]->path)) {
            sheet_show(s, i);
            s->take_focus = true;
        }
        ui::pop_id();
    }
    ui::end_menu();
}

BesideSignal beside(Model* m, Repo* r, f32 width, Str to, const Lettering& text, bool alone) {
    const ui::Theme& t = ui::theme();
    Sheets* s = r->sheets;
    BesideSignal out;
    ui::push_id(ui::make_id(r->folder));
    ui::Style panel;
    panel.w = ui::px(width);
    panel.h = ui::grow();
    panel.bg = t.well;
    panel.clip = true;
    ui::begin(panel, ui::make_id("beside"), "beside");

    const bool history = repo_history(*r);
    if (!history || alone) { // (alone: there is no panel on its left to say where one is, nor to go away from there)
        ui::Style head;
        head.dir = ui::Dir::Row;
        head.w = ui::grow();
        head.h = ui::px(k_header);
        head.pad = ui::Edges{history ? 14.0f : 0.0f, 0, 3, 0};
        head.cross = ui::Align::Baseline;
        head.bg = t.surface;
        ui::begin(head, 0, "beside_header");
        if (history) {
            ui::TextStyle words;
            words.font = t.font_medium;
            ui::text("Git", words);
        } else if (r->git) {
            if (back_to_history()) out.history = true;
            sheet_tab(r, s->current, min_of(tab_wants(*sheet_now(s)), max_of(width - 130, 80.0f)), true);
        } else {
            sheet_tabs(r, width);
        }
        ui::spacer();
        if (history || !r->git) {
            if (ui::icon_button(ui::Icon::Close, "close")) out.close = true;
            ui::tooltip(history ? with_keys("Chiude Git", k_git) : with_keys("Chiude", k_beside));
        }
        ui::end();
    }
    if (history) {
        past_page(m, r, width);
        ui::end();
        ui::pop_id();
        return out;
    }

    Sheet* sheet = sheet_now(s);
    edit::Document* d = &sheet->text;
    const bool notes = !sheet->path[0], page = page_shown(*sheet), drawing = drawing_shown(*sheet);
    if (sheet->there) trouble(s, sheet);
    bool here = false, something = false;
    if (sheet->picture || drawing) {
        if (drawing && !(sheet->drawn == d->stamp)) { // written here, or by somebody else: drawn again
            sheet->drawn = d->stamp;
            app::picture_view_close(&sheet->look);
        }
        picture_page(*r, sheet);
        if (drawing && sheet->look.failed) page_turn(sheet, false); // there is its text, to see why
        s->take_focus = false;
    } else if (!sheet->there || d->loading || d->state != edit::DocState::Ready) {
        no_text(*r, *sheet);
        if (sheet->there && d->state == edit::DocState::Failed) s->take_focus = false;
    } else if (html_shown(*sheet)) {
        find_look_html();
        bool found = false;
        const bool looking = find_strip({d, nullptr, true}, width, &found);
        const HtmlSignal signal = html_show(sheet, r->folder, ui::group_color(r->color), found || (s->take_focus && !s->wanted[0]));
        if (!s->wanted[0]) s->take_focus = false;
        html_menu(&out, is_site(*sheet));
        here = (signal.focused || looking || found) && ui::window_active();
        out.link = signal.link;
        out.note = signal.note;
    } else if (page) {
        ui::ReaderInput in;
        in.name = d->name;
        in.copy = s->command == ui::EditorCommand::Copy;
        in.select_all = s->command == ui::EditorCommand::SelectAll;
        s->command = ui::EditorCommand::None;
        if (!s->wanted[0]) {
            in.take_focus = s->take_focus;
            s->take_focus = false;
        }
        find_look(page_ready(sheet));
        bool found = false;
        const bool looking = find_strip({d, &sheet->page}, width, &found);
        in.take_focus = in.take_focus || found;
        const ui::ReaderSignal signal = page_show(sheet, r->folder, text, ui::group_color(r->color), in);
        page_menu(s, *sheet, &out);
        here = (signal.focused || looking || found) && ui::window_active();
        if (signal.link.len) out.link = ui::frame_str(signal.link);
        if (signal.zoom != 0) out.larger = signal.zoom > 0 ? 1 : -1;
    } else {
        ui::EditorLook look;
        look.font = lettering_font(text);
        look.font_medium = lettering_heavier(text);
        look.size = static_cast<f32>(text.size + (notes ? 1 : 0));
        look.code = code_colors();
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
            if (s->insert.len && s->insert_at_pointer) {
                in.caret_at_pointer = true;
                s->insert_at_pointer = false;
                app::request_frame();
            } else if (s->insert.len) {
                in.insert = as_a_word(*d, s->insert);
                in.take_focus = true;
                s->insert = {};
            }
        } else {
            in.wrap = s->wrap || for_people(*sheet);
            look.marked = added_color();
            look.cut = removed_color();
            look.gone = s->with_gone;
            in.hunk_button = "Revert";
            in.hunk_icon = ui::Icon::Undo;
        }
        find_look(d, &look, &in, ui::group_color(r->color));
        bool found = false;
        bool looking = find_strip({d}, width, &found), gone = false;
        looking = line_strip(d, &gone) || looking;
        found = found || gone;
        in.take_focus = in.take_focus || found; // the keyboard goes back to the text, where one has come to
        if (notes) { // what would go: looked at now, as what has been found is selected and a line that is gone to has the caret
            const Piece piece = piece_at(d, edit::buffer_line_of(d->buffer, d->caret.at));
            Scratch scratch;
            something = selects(*sheet) || piece_text(*d, piece, scratch.arena).len;
            if (!selects(*sheet)) {
                in.block_from = piece.from;
                in.block_to = piece.to;
                in.block = ui::group_color(r->color);
            }
        }
        in.command = s->command;
        s->command = ui::EditorCommand::None;
        const ui::EditorSignal signal = ui::editor(d, look, in);
        text_menu(s, sheet, &out);
        if (signal.hunk_asked) sheet_revert(s, sheet, signal.hunk);
        here = (signal.focused || looking || found) && ui::window_active();
        out.paste_other = notes && signal.paste_other;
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
        if (here && something && to.len && width > 380) ui::text(ui::keys_text(k_send.keys), ui::status_style());
    } else {
        ui::TextStyle where = ui::status_style();
        where.ellipsis = true;
        const bool site = is_site(*sheet);
        ui::text(site ? Str(sheet->path + (site_origin(sheet->path).len - site_name(sheet->path).len)) : Str(sheet->path), where);
        const FileChange* change = r->files && files_in_git(r->files) ? files_change(r->files, sheet->path) : nullptr;
        if (change && change->change == Change::New) {
            ui::TextStyle fresh = ui::status_style();
            fresh.color = added_color();
            ui::text("nuovo", fresh);
        } else if (change) {
            u32 added = change->added, removed = change->removed;
            if (files_day(r->files) && sheet->lines.count) { // the lines that are lit are those of that day and of what came after it
                added = removed = 0;
                for (u32 i = 0; i < sheet->lines.count; ++i) {
                    added += sheet->lines.hunks[i].added;
                    removed += sheet->lines.hunks[i].removed;
                }
            }
            line_counts(added, removed);
        }
        if (sheet->lines.count && sheet->there && d->state == edit::DocState::Ready && !d->loading) { // from one to the other
            if (ui::icon_button(ui::Icon::ArrowUp, "change_before")) out.change = -1;
            ui::tooltip(with_keys("Le righe cambiate prima", k_change_before));
            if (ui::icon_button(ui::Icon::ArrowDown, "change_after")) out.change = 1;
            ui::tooltip(with_keys("Le righe cambiate dopo", k_change_next));
        }
        ui::spacer();
        if (sheet_unsaved(*sheet)) ui::text("da salvare", ui::status_style());
        if (drawing && sheet->look.file_width) picture_size(*sheet);
        if (site) {
            if (ui::icon_button(ui::Icon::ArrowLeft, "back")) html_back();
            ui::tooltip("Alla pagina di prima");
            if (ui::icon_button(ui::Icon::Refresh, "again")) html_again();
            ui::tooltip(with_keys("Ricarica", k_again));
        }
        if (html_shown(*sheet)) {
            if (ui::icon_button(ui::Icon::Aim, "point", {.active = html_pointing()})) html_point(!html_pointing());
            ui::tooltip("Indica un punto della pagina: va nello Scratchpad");
        }
        if (page_can(*sheet) && !site) {
            const bool drawn = gfx::image_is_drawing(sheet->path) || html_is(sheet->path);
            if (ui::button(page ? ui::Icon::Edit : ui::Icon::Eye, page ? "Scrivi" : drawn ? "Guarda" : "Leggi", ui::ButtonKind::Ghost)) out.turn = page ? -1 : 1;
            ui::tooltip(with_keys(page ? "Il testo com'\xC3\xA8 scritto" : html_is(sheet->path) ? "La pagina, come in un browser" : drawn ? "Il disegno" : "Come una pagina", k_read));
        } else if (!site && sheet->there && d->state == edit::DocState::Ready && !d->loading) {
            u32 line = 0, column = 0;
            ui::editor_position(*d, &line, &column);
            char number[32]; // a name, and not a quantity: no gap in it
            format(number, sizeof(number), "Riga %u", line);
            ui::text(ui::frame_str(number), ui::status_style());
        } else if (sheet->look.file_width) {
            picture_size(*sheet);
        }
    }
    if (sheet->there && d->state == edit::DocState::Ready) {
        out.find = ui::icon_button(ui::Icon::Search, "find_in_it") || out.find;
        ui::tooltip(with_keys(notes ? "Cerca nello Scratchpad" : "Cerca nel file", k_find));
    }
    ui::end();
    if (s->would_take) takes_veil(ui::group_color(r->color));
    ui::end();
    ui::pop_id();
    return out;
}

} // namespace orbit
