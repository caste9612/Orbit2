#include "explorer.h"

#include "days_page.h"
#include "signs.h"

namespace orbit {
namespace {

constexpr f32 k_row = 24;
constexpr f32 k_step = 16; // for each folder one is in

char g_words[128] = "";
bool g_searching = false;

const char* change_name(Change c) {
    switch (c) {
    case Change::New: return "nuovo";
    case Change::Modified: return "modificato";
    case Change::Deleted: return "eliminato";
    case Change::Conflict: return "in conflitto";
    default: return "";
    }
}

ui::Color name_color(const FileRow& row) {
    const ui::Theme& t = ui::theme();
    if (row.ignored) return t.text_disabled;
    switch (row.change) {
    case Change::New: return added_color();
    case Change::Deleted: return gfx::mix(removed_color(), t.text_muted, 0.35f);
    case Change::Conflict: return t.error;
    case Change::Modified: return t.text;
    default: return row.folder ? gfx::mix(t.text, t.text_muted, 0.3f) : t.text_muted;
    }
}

void being_written() { // the pen, and the word for it
    ui::Style pair;
    pair.dir = ui::Dir::Row;
    pair.gap = 4;
    pair.cross = ui::Align::Center;
    ui::begin(pair, 0, "being_written");
    ui::icon(ui::Icon::Edit, added_color(), 13);
    ui::TextStyle word = ui::status_style();
    word.color = added_color();
    ui::text("scrive", word);
    ui::end();
}

void lit_line() { // on the left of a row, of what is being written
    ui::Style line;
    line.floating = true;
    line.w = ui::px(2);
    line.h = ui::pct(100);
    line.bg = added_color();
    ui::box(line, 0, "lit");
}

void small_text(Str words) {
    ui::TextStyle s = ui::status_style();
    s.ellipsis = true;
    ui::text(words, s);
}

void copy_path(const Repo& r, Str path, bool whole) {
    char text[1200];
    format(text, sizeof(text), "%s%s%s", whole ? r.folder : "", whole ? "\\" : "", path);
    if (whole)
        for (char* c = text; *c; ++c)
            if (*c == '/') *c = '\\';
    ui::clipboard_set(text);
}

void give_to_chat(Model* m, const Repo& r, Str path) { // named as Claude Code wants a file to be named
    if (!r.count) return;
    Chat& chat = m->chats[r.chats[r.current]];
    if (!chat.terminal || chat.ended) return;
    const bool spaces = std::memchr(path.ptr, ' ', path.len) != nullptr;
    const char* const mark = spaces ? "\"" : "";
    char text[600];
    format(text, sizeof(text), "%s%s%s%s ", chat.claude ? "@" : "", mark, path, mark);
    term::terminal_paste(chat.terminal, text);
}

void menu_of(Model* m, Repo* repo, Str path, bool folder, bool gone = false) {
    const Repo& r = *repo;
    if (!ui::begin_context_menu("menu")) return;
    const bool there = r.count && m->chats[r.chats[r.current]].terminal;
    if (!folder && ui::menu_item(ui::Icon::Edit, "&Apri", {}, {.enabled = !gone})) repo_show_file(m, repo, path, -1, true);
    if (ui::menu_item(ui::Icon::ArrowRight, "&Manda alla chat", {}, {.enabled = there})) give_to_chat(m, r, path);
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Copy, "&Copia il percorso")) copy_path(r, path, true);
    if (ui::menu_item("Copia il percorso nel &repository")) copy_path(r, path, false);
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Folder, folder ? "Mostra la car&tella in Windows" : "Mostra in Win&dows")) show_outside(r, path);
    ui::end_menu();
}

// ---- what the chats are writing ---------------------------------------------------------------------------

void touched_now(Model* m, Repo* r, ui::Color color) {
    bool any = false;
    for (u32 i = 0; i < r->count; ++i) {
        const Talk* talk = chat_talk(m->chats[r->chats[i]]);
        any = any || (talk && talk->count);
    }
    if (!any) return;
    const ui::Theme& t = ui::theme();
    ui::Style part;
    part.w = ui::grow();
    part.bg = t.surface;
    part.pad = ui::Edges{0, 0, 0, 7};
    ui::begin(part, 0, "touched");
    ui::Style title;
    title.pad = ui::Edges{14, 8, 0, 3};
    ui::begin(title, 0, "title");
    ui::caption("Toccati adesso");
    ui::end();
    for (u32 i = 0; i < r->count; ++i) {
        const Chat& chat = m->chats[r->chats[i]];
        const Talk* talk = chat_talk(chat);
        if (!talk || !talk->count) continue;
        ui::push_id(r->chats[i] + 1);
        ui::Style who;
        who.dir = ui::Dir::Row;
        who.w = ui::grow();
        who.h = ui::px(22);
        who.gap = 8;
        who.pad = ui::pad(14, 0);
        who.cross = ui::Align::Center;
        ui::begin(who, 0, "who");
        ui::TextStyle name;
        name.font = t.font_medium;
        name.ellipsis = true;
        ui::text(chat.name[0] ? Str(chat.name) : Str("Nuova chat"), name);
        if (chat_works(chat)) working_sign(color);
        ui::end();
        constexpr u32 k_shown = 5;
        for (u32 f = 0; f < min_of(talk->count, k_shown); ++f) {
            char inside[520];
            const bool here = path_inside(r->folder, talk->files[f].path, inside, sizeof(inside));
            const Str path = ui::frame_str(here ? inside : talk->files[f].path);
            usize at = path.len;
            while (at && path.ptr[at - 1] != '/' && path.ptr[at - 1] != '\\') --at;
            const Str file(path.ptr + at, path.len - at);
            FileChange since_asked;
            const FileChange* change = here && files_change_since(r->files, talk->began, path, &since_asked) ? &since_asked : nullptr;
            const bool lit = (talk->files[f].writing() && chat_works(chat)) || (here && file_lit(r->files, path));
            ui::push_id(f + 1);
            const u64 id = ui::make_id("file");
            const ui::Signal s = ui::interact(id);
            ui::Style row;
            row.dir = ui::Dir::Row;
            row.w = ui::grow();
            row.h = ui::px(k_row - 1);
            row.gap = 8;
            row.pad = ui::Edges{18, 0, 12, 0};
            row.cross = ui::Align::Center;
            row.bg = lit ? gfx::fade(added_color(), 0.13f) : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
            ui::begin(row, id, "touched_file");
            ui::access_describe(AccessRole::ListItem, file, lit ? "scrive" : change ? change_name(change->change) : "");
            if (lit) lit_line();
            file_sign(file);
            ui::TextStyle words;
            words.ellipsis = true;
            words.color = change && change->change == Change::New ? added_color() : t.text;
            ui::text(file, words);
            ui::spacer();
            if (lit) being_written();
            else if (change) line_counts(change->added, change->removed);
            ui::end();
            ui::tooltip(path);
            if (here) menu_of(m, r, path, false);
            if (s.clicked && here) {
                files_reveal(r->files, path);
                repo_show_file(m, r, path, -1, false);
            }
            ui::pop_id();
        }
        const u32 more = talk->count - min_of(talk->count, k_shown) + talk->others;
        if (more) {
            ui::Style rest;
            rest.pad = ui::Edges{42, 1, 0, 3};
            ui::begin(rest, 0, "more");
            if (more == 1) ui::text("e un altro", ui::status_style());
            else ui::textf(ui::status_style(), "e altri %u", more);
            ui::end();
        }
        ui::pop_id();
    }
    ui::end();
    ui::separator();
}

// ---- the files -------------------------------------------------------------------------------------------------

void paint_guides(void* user, gfx::DrawList* list, ui::Rect r) {
    const u32 depth = *static_cast<const u32*>(user);
    const f32 k = ui::scale(), wide = max_of(1.0f, static_cast<f32>(static_cast<i32>(k)));
    for (u32 i = 0; i < depth; ++i) {
        const f32 x = static_cast<f32>(static_cast<i32>(r.x0 + (18 + static_cast<f32>(i) * k_step) * k));
        gfx::draw_rect(list, ui::Rect{x, r.y0, x + wide, r.y1}, ui::theme().border_soft);
    }
}

template <bool Open> void paint_arrow(void*, gfx::DrawList* list, ui::Rect r) { // thin and grey: it does not compete with the names
    const f32 k = ui::scale(), x = (r.x0 + r.x1) * 0.5f, y = (r.y0 + r.y1) * 0.5f, a = 3.5f * k, b = 1.75f * k, wide = max_of(1.0f, 1.1f * k);
    const ui::Color ink = gfx::fade(ui::theme().text_muted, 0.85f);
    if (Open) {
        gfx::draw_line(list, x - a, y - b, x, y + b, wide, ink);
        gfx::draw_line(list, x, y + b, x + a, y - b, wide, ink);
    } else {
        gfx::draw_line(list, x - b, y - a, x + b, y, wide, ink);
        gfx::draw_line(list, x + b, y, x - b, y + a, wide, ink);
    }
}

void folder_title(const FileRow& f) { // where the files under it are: it opens nothing
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(k_row);
    row.gap = 7;
    row.pad = ui::Edges{14, 0, 12, 0};
    row.cross = ui::Align::Center;
    ui::begin(row, 0, "folder_title");
    ui::icon(ui::Icon::FolderOpen, ui::theme().text_muted);
    ui::TextStyle name;
    name.ellipsis = true;
    name.color = gfx::mix(ui::theme().text, ui::theme().text_muted, 0.3f);
    ui::text(f.name, name);
    ui::end();
}

void file_row(Model* m, Repo* r, const FileRow& f, bool found, bool tree_focused) {
    if (f.title) {
        folder_title(f);
        return;
    }
    const ui::Theme& t = ui::theme();
    ui::push_id(ui::make_id(f.path));
    const u64 id = ui::make_id("row");
    const ui::Signal s = ui::interact(id);
    const bool chosen = str_eq(files_chosen(r->files), f.path), lit = !f.folder && file_lit(r->files, f.path);
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(k_row);
    row.gap = 7;
    row.pad = ui::Edges{found ? 14.0f : 11.0f + static_cast<f32>(f.depth) * k_step, 0, 12, 0};
    row.cross = ui::Align::Center;
    row.bg = lit ? gfx::fade(added_color(), chosen ? 0.22f : 0.13f) : chosen ? t.selection : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    if (chosen && tree_focused) row.ring = ui::Ring::Inside;
    ui::begin(row, id, "file_row");
    ui::access_describe(AccessRole::ListItem, f.name, lit ? "scrive" : change_name(f.change),
                        static_cast<u16>((chosen ? Access_Selected : 0) | (f.folder ? f.open ? Access_Expanded : Access_Collapsed : 0)));
    if (f.depth && !found) {
        u32* depth = static_cast<u32*>(ui::frame_alloc(sizeof(u32), alignof(u32)));
        *depth = f.depth;
        ui::Style guides;
        guides.floating = true;
        guides.w = guides.h = ui::pct(100);
        ui::canvas(guides, paint_guides, depth, 0, "guides");
    }
    if (lit) lit_line();
    if (!found) {
        ui::Style arrow;
        arrow.w = arrow.h = ui::px(12);
        if (f.folder) ui::canvas(arrow, f.open ? paint_arrow<true> : paint_arrow<false>, nullptr, 0, "arrow");
        else ui::box(arrow);
    }
    if (f.folder) ui::icon(f.open ? ui::Icon::FolderOpen : ui::Icon::Folder, gfx::fade(t.text_muted, f.ignored ? 0.5f : 1.0f));
    else file_sign(f.name, f.ignored);
    ui::TextStyle name;
    name.ellipsis = true;
    name.color = name_color(f);
    ui::text(f.name, name);
    if (found && f.path.len > f.name.len) small_text(ui::frame_str(Str(f.path.ptr, f.path.len - f.name.len - 1)));
    ui::spacer();
    if (lit) being_written();
    else if (f.folder && f.changed_below && !f.open) ui::status_dot(ui::TagKind::Ok);
    else if (f.change == Change::Deleted || f.change == Change::Conflict) small_text(change_name(f.change));
    else if (!f.folder && f.change != Change::None) {
        if (f.added || f.removed) line_counts(f.added, f.removed);
        else small_text(change_name(f.change)); // a picture, an empty file
    }
    ui::end();
    if (found) ui::tooltip(f.path);
    menu_of(m, r, f.path, f.folder, f.change == Change::Deleted);
    ui::pop_id();
    if (s.pressed) {
        files_choose(r->files, f.path);
        ui::set_focus(ui::make_id("tree"));
    }
    if (s.clicked && f.folder) {
        folder_toggle(r->files, f.path);
    } else if (s.clicked && f.change != Change::Deleted) { // once, to have a look; twice, it stays
        static u64 before = 0;
        static f64 when = 0;
        const bool twice = before == id && ui::now() - when < 0.5;
        before = id;
        when = ui::now();
        repo_show_file(m, r, f.path, -1, twice);
        if (found && twice) files_reveal(r->files, f.path);
    }
}

void keys(Model* m, Repo* r, const FileRow* rows, u32 count) {
    const bool down = ui::key_pressed(Key::Down) || ui::key_pressed(Key::PageDown) || ui::key_pressed(Key::Home);
    u32 at = count;
    for (u32 i = 0; i < count && at == count; ++i)
        if (str_eq(rows[i].path, files_chosen(r->files))) at = i;
    u32 to = at;
    if (ui::key_pressed(Key::Down)) to = at == count ? 0 : at + 1;
    if (ui::key_pressed(Key::Up)) to = at == count || !at ? 0 : at - 1;
    if (ui::key_pressed(Key::PageDown)) to = at == count ? 0 : at + 15;
    if (ui::key_pressed(Key::PageUp)) to = at == count || at < 15 ? 0 : at - 15;
    if (ui::key_pressed(Key::Home)) to = 0;
    if (ui::key_pressed(Key::End)) to = count - 1;
    if (at < count) {
        const FileRow& f = rows[at];
        if (f.folder && ((ui::key_struck(Key::Right) && !f.open) || (ui::key_struck(Key::Left) && f.open) || ui::key_struck(Key::Enter))) folder_toggle(r->files, f.path);
        else if (!f.folder && f.change != Change::Deleted && ui::key_struck(Key::Enter)) {
            repo_show_file(m, r, f.path, -1, true);
            r->sheets->take_focus = true;
        }
        else if (ui::key_pressed(Key::Left))
            for (u32 i = at; i; --i)
                if (rows[i - 1].depth < f.depth) {
                    to = i - 1;
                    break;
                }
    }
    to = min_of(to, count - 1);
    if (rows[to].title) to = down || !to ? to + 1 : to - 1; // (there is always a file under a title)
    if (at == to || (at == count && to == count)) return;
    files_choose(r->files, rows[to].path);
    ui::scroll_to("files", static_cast<f64>(to) * k_row, static_cast<f64>(to + 1) * k_row);
}

void tree(Model* m, Repo* r) {
    const FileRow* rows = nullptr;
    const u32 count = files_rows(r->files, &rows);
    const u64 id = ui::make_id("tree");
    const ui::Focus focus = ui::focusable(id);
    ui::Style all;
    all.w = all.h = ui::grow();
    ui::begin(all, id, "tree");
    ui::access_describe(AccessRole::List, "File");
    if (focus.focused && count) keys(m, r, rows, count);
    u32 wanted = 0;
    if (files_take_reveal(r->files, &wanted)) ui::scroll_to("files", static_cast<f64>(wanted) * k_row - 60, static_cast<f64>(wanted + 1) * k_row + 60);
    ui::begin_scroll("files", {.w = ui::grow(), .h = ui::grow()});
    const ui::ListClip clip = ui::begin_list_clip(count, k_row);
    for (u32 i = clip.first; i < clip.last; ++i) file_row(m, r, rows[i], g_searching && g_words[0], focus.visible);
    ui::end_list_clip(clip);
    if (!count && !files_reading(r->files)) {
        ui::Style none;
        none.pad = ui::Edges{14, 8, 14, 0};
        ui::begin(none, 0, "none");
        small_text(g_searching && g_words[0] ? files_in_git(r->files) ? "Nessun file con questo nome" : "Si cerca solo in un repository git" : "La cartella \xC3\xA8 vuota");
        ui::end();
    }
    ui::end_scroll();
    ui::end();
}

} // namespace

void show_outside(const Repo& r, Str path) {
    static char what[1200];
    static JobHandle job;
    if (app::unattended() || !job_done(job)) return;
    format(what, sizeof(what), "%s/%s", r.folder, path);
    job = job_start([](void*) { os::shell_show(what); }, nullptr);
}

void explorer(Model* m) {
    const ui::Theme& t = ui::theme();
    Repo* r = &m->repos[m->current];
    if (!r->files) return;
    const ui::Color color = repo_color(r->color);
    ui::push_id(ui::make_id(r->folder)); // each repository where it was left
    ui::Style panel;
    panel.w = ui::px(m->explorer);
    panel.h = ui::grow();
    panel.bg = t.bg;
    panel.clip = true;
    ui::begin(panel, 0, "explorer");

    ui::Style head;
    head.dir = ui::Dir::Row;
    head.w = ui::grow();
    head.h = ui::px(34);
    head.pad = ui::Edges{14, 0, 4, 0};
    head.cross = ui::Align::Center;
    ui::begin(head, 0, "explorer_header");
    if (g_searching) {
        const u64 field = ui::make_id("##find");
        const bool leave = ui::focus() == field && ui::key_struck(Key::Escape); // asked first: the field takes it for itself
        ui::text_field("##find", g_words, sizeof(g_words), "Cerca un file");
        if (leave) {
            g_searching = false;
            g_words[0] = 0;
        }
    } else {
        ui::TextStyle name;
        name.font = t.font_medium;
        name.size = 13.5f;
        name.color = color;
        name.ellipsis = true;
        ui::text(r->name, name);
        ui::spacer();
    }
    if (ui::icon_button(g_searching ? ui::Icon::Close : ui::Icon::Search, "find")) {
        g_searching = !g_searching;
        g_words[0] = 0;
        if (g_searching) ui::set_focus(ui::make_id("##find"));
    }
    ui::tooltip(g_searching ? "Torna ai file" : "Cerca un file per nome");
    if (!g_searching) {
        if (ui::icon_button(ui::Icon::Collapse, "close_all")) folders_close(r->files);
        ui::tooltip("Chiude tutte le cartelle");
    }
    ui::end();
    ui::separator();
    files_find(r->files, g_searching ? Str(g_words) : Str());

    const Day* const day = files_day(r->files);
    if (!g_searching && day) { // only what that day has touched, and the way back
        char name[40];
        day_name(day->date, name);
        ui::Style title;
        title.dir = ui::Dir::Row;
        title.w = ui::grow();
        title.pad = ui::Edges{14, 0, 4, 0};
        title.h = ui::px(34);
        title.cross = ui::Align::Center;
        title.bg = gfx::mix(t.bg, color, 0.12f);
        ui::begin(title, 0, "day_title");
        ui::icon(ui::Icon::Clock, color, 14);
        ui::Style gap;
        gap.w = ui::px(8);
        ui::box(gap);
        ui::TextStyle words;
        words.ellipsis = true;
        words.font = t.font_medium;
        ui::text(ui::frame_str(name), words);
        ui::spacer();
        if (ui::icon_button(ui::Icon::Close, "all_files")) files_show_day(r->files, 0);
        ui::tooltip("Torna a tutti i file");
        ui::end();
        ui::separator();
    } else if (!g_searching) {
        touched_now(m, r, color);
        ui::Style title;
        title.pad = ui::Edges{14, 8, 0, 4};
        ui::begin(title, 0, "title");
        ui::caption("File");
        ui::end();
    }
    tree(m, r);

    const GitNews& news = files_news(r->files);
    if (files_in_git(r->files)) {
        ui::separator();
        ui::Style foot;
        foot.dir = ui::Dir::Row;
        foot.w = ui::grow();
        foot.h = ui::px(27);
        foot.pad = ui::Edges{14, 0, 12, 0};
        foot.gap = 8;
        foot.cross = ui::Align::Center;
        ui::begin(foot, 0, "explorer_footer");
        const u32 changed = day ? day->count : news.count;
        if (!changed) ui::text("Niente di cambiato", ui::status_style());
        else if (changed == 1) ui::text("Un file cambiato", ui::status_style());
        else ui::textf(ui::status_style(), "%u file cambiati", changed);
        ui::spacer();
        if (day) line_counts(day->added, day->removed);
        else if (!news.partial) line_counts(news.added, news.removed);
        ui::end();
    }
    ui::end();
    ui::pop_id();
}

} // namespace orbit
