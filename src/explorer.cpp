#include "explorer.h"

#include "clock.h"
#include "commands.h"
#include "commit_page.h"
#include "find.h"
#include "found.h"
#include "git_signs.h"
#include "inside.h"
#include "paste.h"
#include "signs.h"
#include "tree_work.h"

namespace orbit {
namespace {

constexpr f32 k_row = 24;
constexpr f32 k_step = 16; // for each folder one is in

char g_words[128] = "";
bool g_searching = false, g_search_opens = false;
u64 g_commits_of = 0;             // the repository whose files to commit were there at the last frame
u64 g_search_from = 0;           // who had the keyboard before the search: it goes back there
struct RowsShown {
    const char* id;
    bool on_shelf;
    ui::ListState list;
};
constexpr const char *k_tree = "File##tree", *k_shelf = "Shelf##shelf_rows";
RowsShown g_tree{k_tree, false, {}}, g_shelf{k_shelf, true, {}};
bool g_takes = false, g_has = false; // the keyboard is to come to the rows; it is in here
int g_where = 0; // 0: among the names; 1: inside the files

// The name of a file that is being written in its row: of a new one, or another for one that is there.
struct Naming {
    bool on = false, opens = false; // `opens`: until its row is there
    bool seen = false;              // in this frame
    bool folder = false;
    char repository[600] = "";
    char path[520] = ""; // of what changes its name; empty: something new...
    char in[520] = "";   // ...in this folder. For both, where it is
    char text[260] = "";
};
Naming g_naming;

struct Throwing { // the question before a file goes to the bin
    bool on = false, opens = false, folder = false;
    char repository[600] = "";
    char path[520] = "";
};
Throwing g_throwing;
char g_taken[520] = "";

// What is being dragged, and where it would go if it were let go now.
struct Moving {
    char path[520] = "";
    enum class To : u8 { Nowhere, Shelf, Group, Tree } to = To::Nowhere;
    char group[64] = "";
    u64 shown = 0; // the group that is lit
};
Moving g_moving;
bool is_moving() { return g_moving.path[0] != 0; }

struct GroupNaming { // the name of a group of the shelf, written over its title
    bool on = false, opens = false, seen = false;
    char repository[600] = "", was[64] = "", text[64] = "";
};
GroupNaming g_group;

void stop_naming(Model* m) {
    for (u32 i = 0; i < m->count; ++i)
        if (m->repos[i].files && str_eq(m->repos[i].folder, g_naming.repository)) files_ask_none(m->repos[i].files);
    g_naming.on = false;
    app::request_frame();
}

void start_naming(Model* m, Repo* r, Str path, Str in, bool folder) {
    if (g_naming.on) stop_naming(m);
    if (path.len >= sizeof(g_naming.path) || in.len >= sizeof(g_naming.in)) return;
    g_naming.on = g_naming.opens = true;
    g_naming.folder = folder;
    format(g_naming.repository, sizeof(g_naming.repository), "%s", r->folder);
    format(g_naming.path, sizeof(g_naming.path), "%s", path);
    format(g_naming.in, sizeof(g_naming.in), "%s", in);
    format(g_naming.text, sizeof(g_naming.text), "%s", path_name(path));
    if (!path.len) { // it is made in the tree, wherever one was
        g_searching = false;
        g_words[0] = 0;
        files_ask_name(r->files, in, folder);
        return;
    }
    const FileRow* rows = nullptr;
    const u32 count = files_rows(r->files, &rows);
    for (u32 i = 0; i < count; ++i)
        if (str_eq(rows[i].path, path)) return;
    g_searching = false; // it was asked elsewhere: its row is made to be there
    g_words[0] = 0;
    files_reveal(r->files, path);
}

void throw_away(const Repo& r, Str path, bool folder) {
    if (path.len >= sizeof(g_throwing.path)) return;
    g_throwing.on = g_throwing.opens = true;
    g_throwing.folder = folder;
    format(g_throwing.repository, sizeof(g_throwing.repository), "%s", r.folder);
    format(g_throwing.path, sizeof(g_throwing.path), "%s", path);
    app::request_frame();
}

bool is_named(const Repo& r, const FileRow& f) {
    return g_naming.on && !f.title && str_eq(g_naming.repository, r.folder) && (f.fresh ? !g_naming.path[0] : g_naming.path[0] && str_eq(g_naming.path, f.path));
}

const char* change_name(Change c) {
    switch (c) {
    case Change::New: return "nuovo";
    case Change::Modified: return "modificato";
    case Change::Deleted: return "eliminato";
    case Change::Conflict: return "in conflitto";
    default: return "";
    }
}

// The one that is open in front, beside the chats: its name is heavier, wherever it is written.
bool is_in_front(const Repo& r, Str path) { return repo_sheet(r) && path.len && str_eq(sheet_now(r.sheets)->path, path); }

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

void give_to_chat(Model* m, const Repo& r, Str path) { // named as Claude Code wants a file to be named
    if (!r.count) return;
    Chat& chat = m->chats[r.chats[r.current]];
    if (!chat.terminal || chat.ended) return;
    char text[600];
    if (path_as_mention(path, text, sizeof(text))) term::terminal_paste(chat.terminal, chat.claude ? text : text + 1); // (a shell has no use for the sign)
}

void menu_new(Model* m, Repo* r, Str in) {
    if (ui::menu_item(ui::Icon::File, "Nuovo &file")) start_naming(m, r, {}, in, false);
    if (ui::menu_item(ui::Icon::Folder, "Nuova carte&lla")) start_naming(m, r, {}, in, true);
}

// ---- the shelf, in the menus ---------------------------------------------------------------------------------

void name_group(const Repo& r, Str name) {
    g_group = {.on = true, .opens = true};
    format(g_group.repository, sizeof(g_group.repository), "%s", r.folder);
    format(g_group.was, sizeof(g_group.was), "%s", name);
    format(g_group.text, sizeof(g_group.text), "%s", name);
    app::request_frame();
}

void to_shelf(const Repo& r, ShelfAct act, Str what, Str group, bool folder) {
    ShelfChange c{.act = act, .folder = folder, .ignored = act == ShelfAct::PutAll || act == ShelfAct::BackAll ? true : git_ignores(files_news(r.files), what)};
    if (what.len >= sizeof(c.what) || group.len >= sizeof(c.group)) return;
    format(c.what, sizeof(c.what), "%s", what);
    format(c.group, sizeof(c.group), "%s", group);
    files_shelf_change(r.files, c);
}

constexpr u32 k_most_groups = 12;
u32 groups_of(const Repo& r, Str* out) {
    const ShelfRules& rules = files_shelf_rules(r.files);
    u32 count = 0;
    const auto add = [&](Str name) {
        for (u32 i = 0; i < count; ++i)
            if (str_eq(out[i], name)) return;
        if (count < k_most_groups) out[count++] = name;
    };
    add(rules.dots);
    add(rules.ignored);
    for (u32 i = 0; i < rules.count; ++i) add(rules.rules[i].group);
    return count;
}

// In which group; `now`: the one it is in.
void menu_groups(const Repo& r, Str what, bool all, bool folder, Str now) {
    Str names[k_most_groups];
    const u32 count = groups_of(r, names);
    const ShelfAct act = all ? ShelfAct::PutAll : ShelfAct::Put;
    for (u32 i = 0; i < count; ++i) {
        char label[140];
        usize len = 0;
        for (usize c = 0; c < names[i].len && len + 2 < sizeof(label); ++c) { // an "&" in it is an "&"
            if (names[i].ptr[c] == '&') label[len++] = '&';
            label[len++] = names[i].ptr[c];
        }
        if (ui::menu_item(ui::frame_str(Str(label, len)), {}, {.checked = str_eq(names[i], now)})) to_shelf(r, act, what, names[i], folder);
    }
    ui::menu_separator();
    if (ui::menu_item("&Nuovo gruppo\xE2\x80\xA6")) {
        char name[32] = "New group";
        const auto is_there = [&] {
            for (u32 i = 0; i < count; ++i)
                if (str_same(names[i], name)) return true;
            return false;
        };
        for (u32 n = 2; is_there(); ++n) format(name, sizeof(name), "New group %u", n);
        to_shelf(r, act, what, name, folder);
        files_shelf_opens(r.files, true);
        name_group(r, name);
    }
}

void menu_shelf(const Repo& r, Str path, bool folder) {
    const ShelfEntry* const e = files_shelved(r.files, path);
    if (e && !str_eq(e->path, path)) return; // it is there with the folder it is in
    ui::menu_separator();
    if (!e) {
        if (ui::begin_submenu(k_shelf_icon, "Metti nello &Shelf")) {
            menu_groups(r, path, false, folder, {});
            ui::end_submenu();
        }
        return;
    }
    if (ui::menu_item(k_shelf_icon, "Togli dallo &Shelf")) to_shelf(r, ShelfAct::Back, path, {}, folder);
    if (ui::begin_submenu("Cambia &gruppo")) {
        menu_groups(r, path, false, folder, e->group);
        ui::end_submenu();
    }
}

void menu_of(Model* m, Repo* repo, Str path, bool folder, bool gone = false) {
    const Repo& r = *repo;
    if (!ui::begin_context_menu("menu")) return;
    const bool there = r.count && m->chats[r.chats[r.current]].terminal;
    if (!folder && ui::menu_item(ui::Icon::Edit, "&Apri", {}, {.enabled = !gone})) repo_show_file(m, repo, path, -1, true);
    if (ui::menu_item(ui::Icon::ArrowRight, "&Manda alla chat", {}, {.enabled = there})) give_to_chat(m, r, path);
    ui::menu_separator();
    menu_new(m, repo, folder ? path : path_folder(path));
    if (ui::menu_item(ui::Icon::Edit, "Ri&nomina", "F2", {.enabled = !gone})) start_naming(m, repo, path, path_folder(path), folder);
    if (ui::menu_item(ui::Icon::Delete, "&Elimina", "Canc", {.enabled = !gone})) throw_away(r, path, folder);
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Copy, "&Copia il percorso")) copy_path(r, path, true);
    if (ui::menu_item("Copia il percorso nel &repository")) copy_path(r, path, false);
    if (!gone) menu_shelf(r, path, folder);
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Folder, folder ? "Mostra la car&tella in Windows" : "Mostra in Win&dows")) show_outside(r, path);
    ui::end_menu();
}

// ---- what the chats are writing ---------------------------------------------------------------------------

// It is at that file now: the one it is writing, or the last it has written, while it is still warm. One for each chat.
bool chat_writes(const Repo& r, const Chat& chat, const Talk& talk, u32 file, Str inside) {
    return chat_works(chat) && !talk.before && (talk.files[file].writing() || (!file && file_lit(r.files, inside)));
}

u32 g_whole = 0; // the chat (its slot and one) all of whose files are shown; 0: none

void touched_now(Model* m, Repo* r, ui::Color color, u32 chats) { // `chats`: how many have touched some
    // Five files for each, or as many as leave half of the room to the tree.
    const f32 room = gfx::rect_h(ui::last_rect(ui::make_id("explorer"))) / ui::scale();
    const f32 heads = 60 + static_cast<f32>(chats) * (22 + 20); // of each chat: its name, and "e altri 3"
    const u32 most = room > 0 ? static_cast<u32>(clamp((room * 0.5f - heads) / static_cast<f32>(chats) / (k_row - 1), 1.0f, 5.0f)) : 5;
    const u32 at_most = static_cast<u32>(max_of((room * 0.75f - heads) / (k_row - 1) - static_cast<f32>((chats - 1) * most), static_cast<f32>(most))); // of the one that is opened
    const ui::Theme& t = ui::theme();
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
        who.cross = ui::Align::Baseline;
        ui::begin(who, 0, "who");
        ui::TextStyle name;
        name.font = t.font_medium;
        name.ellipsis = true;
        ui::text(chat_name(chat), name);
        if (chat_works(chat)) working_sign(color);
        ui::end();
        const bool whole = g_whole == r->chats[i] + 1;
        const u32 mine = whole ? at_most : most;
        const u32 shown = talk->count == mine + 1 && !talk->others ? mine + 1 : min_of(talk->count, mine); // (one more takes the place of "e un altro")
        for (u32 f = 0; f < shown; ++f) {
            char inside[520];
            const bool here = path_inside(r->folder, talk->files[f].path, inside, sizeof(inside));
            const Str path = ui::frame_str(here ? inside : talk->files[f].path);
            const Str file = path_name(path);
            FileChange since_asked;
            const FileChange* change = here && files_change_since(r->files, talk->since, path, &since_asked) ? &since_asked : nullptr;
            const bool writes = here ? chat_writes(*r, chat, *talk, f, path) : chat_works(chat) && talk->files[f].writing();
            const bool lit = writes || (here && file_lit(r->files, path));
            ui::push_id(f + 1);
            const u64 id = ui::make_id("file");
            const ui::Signal s = ui::interact(id);
            ui::Style row;
            row.dir = ui::Dir::Row;
            row.w = ui::grow();
            row.h = ui::px(k_row - 1);
            row.gap = 8;
            row.pad = ui::Edges{18, 0, 12, 0};
            row.cross = ui::Align::Baseline;
            row.bg = lit ? gfx::fade(added_color(), 0.13f) : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
            ui::begin(row, id, "touched_file");
            ui::access_describe(AccessRole::ListItem, file, writes ? "scrive" : change ? change_name(change->change) : "");
            if (lit) lit_line();
            file_sign(file);
            ui::TextStyle words;
            words.ellipsis = true;
            words.color = talk->before && chat_works(chat) ? t.text_muted : change && change->change == Change::New ? added_color() : t.text; // (it is at something else by now)
            if (here && is_in_front(*r, path)) words.font = t.font_medium;
            ui::text(file, words);
            if (here && files_has_twin(r->files, file)) small_text(last_folders(path));
            ui::spacer();
            if (writes) being_written();
            else if (change) line_counts(change->added, change->removed);
            ui::end();
            ui::tooltip(path);
            if (here) menu_of(m, r, path, false);
            if (s.clicked && here) {
                files_reveal(r->files, path);
                repo_show_change(m, r, path);
            }
            ui::pop_id();
        }
        const u32 more = talk->count - shown + talk->others;
        if (more || (whole && shown > most)) {
            const u64 id = ui::make_id("more");
            const ui::Signal s = ui::interact(id);
            ui::Style rest;
            rest.w = ui::grow();
            rest.pad = ui::Edges{42, 1, 0, 3};
            ui::begin(rest, id, "more");
            ui::TextStyle words = ui::status_style();
            if (s.hovered) words.color = t.text;
            if (whole && shown > most) ui::text("meno", words);
            else if (more == 1) ui::text("e un altro", words);
            else ui::textf(words, "e altri %u", more);
            ui::access_describe(AccessRole::Button, whole ? "Meno file" : "Tutti i file di questa chat");
            ui::end();
            if (s.clicked) {
                g_whole = whole ? 0 : r->chats[i] + 1;
                app::request_frame();
            }
        }
        ui::pop_id();
    }
}

// A chat that writes one file more makes this part taller, and all the tree under it goes down: not while the pointer is on
// its way to a row of it. A second after the pointer has stopped it takes the room it wants.
void touched_in_its_room(Model* m, Repo* r, ui::Color color) {
    static const Repo* of = nullptr;
    static f32 x = 0, y = 0, held = -1;
    static f64 moved = -10;
    const ui::Input& in = ui::input();
    const f32 k = ui::scale();
    const u64 id = ui::make_id("touched_room"), inner = ui::make_id("touched_all");
    const f32 has = gfx::rect_h(ui::last_rect(id)) / k, wants = gfx::rect_h(ui::last_rect(inner)) / k;
    if (in.mouse_x != x || in.mouse_y != y) moved = ui::now();
    x = in.mouse_x, y = in.mouse_y;
    const f32 left = static_cast<f32>(moved + 1.0 - ui::now());
    const bool aims = of == r && left > 0 && gfx::rect_contains(ui::last_rect(ui::make_id(k_tree)), x, y);
    of = r;
    held = !aims ? -1 : held < 0 ? has : held;
    u32 chats = 0;
    for (u32 i = 0; i < r->count; ++i) {
        const Talk* talk = chat_talk(m->chats[r->chats[i]]);
        chats += talk && talk->count ? 1 : 0;
    }
    if (!chats && held <= 0) return;
    ui::Style part;
    part.w = ui::grow();
    part.bg = ui::theme().surface;
    part.pad = ui::Edges{0, 0, 0, 7};
    ui::begin(part, 0, "touched");
    ui::Style room;
    room.w = ui::grow();
    room.clip = true;
    if (held >= 0) room.h = ui::px(held);
    ui::begin(room, id, "touched_room");
    ui::Style all;
    all.w = ui::grow();
    ui::begin(all, inner, "touched_all");
    if (chats) touched_now(m, r, color, chats);
    ui::end();
    ui::end();
    ui::end();
    ui::separator();
    if (held >= 0 && wants != held) ui::request_frame_in(left + 0.01f);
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

// Where the files under it are: it opens nothing.
void folder_title(u32 at, const FileRow& f) {
    ui::list_row(at, {.pad = {14, 0, 12, 0}, .gap = 7, .cross = ui::Align::Baseline, .kind = "folder_title"});
    ui::icon(ui::Icon::FolderOpen, ui::theme().text_muted);
    ui::TextStyle name;
    name.ellipsis = true;
    name.color = gfx::mix(ui::theme().text, ui::theme().text_muted, 0.3f);
    ui::text(f.name, name);
}

// Of those on the shelf that are alike, all together.
void menu_of_alike(const Repo& r, const FileRow& f) {
    if (!ui::begin_context_menu("menu")) return;
    const bool folders = str_ends(f.path, "/");
    if (ui::menu_item(k_shelf_icon, "Togli dallo &Shelf")) to_shelf(r, ShelfAct::BackAll, f.name, {}, folders);
    if (ui::begin_submenu("Cambia &gruppo")) {
        menu_groups(r, f.name, true, folders, f.group);
        ui::end_submenu();
    }
    ui::end_menu();
}

void say_busy() { ui::toast("Sto ancora finendo con un altro file: riprova fra un momento", ui::TagKind::Warn); }

// The field in the row. True when the writing has ended by a key: the keyboard goes back to the tree.
bool name_field(Repo* r, bool is_new) {
    g_naming.seen = true;
    const u64 id = ui::make_id("##name");
    if (g_naming.opens) { // the part before the extension is what one changes
        const Str name = g_naming.text;
        usize stem = name.len;
        while (stem && name.ptr[stem - 1] != '.') --stem;
        ui::field_focus(id, 0, static_cast<u32>(g_naming.folder || stem < 2 ? name.len : stem - 1));
    }
    ui::Style place;
    place.w = ui::grow();
    ui::begin(place, 0, "name_field");
    ui::text_field("##name", g_naming.text, sizeof(g_naming.text), g_naming.folder ? "Nome della cartella" : "Nome del file");
    const Key ended = ui::field_ended();
    ui::end();
    Str name = g_naming.text;
    while (name.len && name.ptr[name.len - 1] == ' ') --name.len;
    const Str was = path_name(g_naming.path);
    const bool same = !is_new && str_eq(name, was);
    const bool letters = str_same(name, was); // only capitals have changed: it is that very file
    const char* problem = !name.len || same ? nullptr : name_problem(name);
    if (!problem && name.len && !letters && files_has(r->files, g_naming.in, name)) problem = "c'\xC3\xA8 gi\xC3\xA0";
    if (problem) {
        ui::TextStyle words = ui::status_style();
        words.color = ui::theme().error;
        ui::text(problem, words);
    }
    const bool left = !g_naming.opens && ui::focus() != id;
    g_naming.opens = false;
    if (ended == Key::Unknown && !left) return false;
    if (ended == Key::Enter && problem) { // it is to be put right
        ui::set_focus(id);
        return false;
    }
    if (ended != Key::Escape && name.len && !same && !problem) {
        char path[800];
        format(path, sizeof(path), "%s%s%s", g_naming.in, g_naming.in[0] ? "/" : "", name);
        const bool asked = disk_ask(*r, !is_new ? DiskWork::Rename : g_naming.folder ? DiskWork::NewFolder : DiskWork::NewFile, g_naming.path, path);
        if (!asked && !app::capturing()) {
            say_busy();
            if (ended == Key::Enter) { // the name stays there, to be given again
                ui::set_focus(id);
                return false;
            }
        }
    }
    files_ask_none(r->files);
    g_naming.on = false;
    app::request_frame();
    return ended != Key::Unknown;
}

// Dragged over this one it goes in its group: one of the shelf.
void row_takes(const Repo& r, const FileRow& f, Str group) {
    if (!is_moving()) return; // (what is under this box does not see the pointer)
    const u64 place = ui::make_id("place");
    if (gfx::rect_contains(ui::last_rect(place), ui::input().mouse_x, ui::input().mouse_y)) {
        g_moving.to = Moving::To::Group;
        format(g_moving.group, sizeof(g_moving.group), "%s", group);
    }
    ui::Style whole;
    whole.floating = true;
    whole.w = whole.h = ui::pct(100);
    ui::box(whole, place, "place");
    if (f.shelf == OnShelf::Group && g_moving.shown == hash_str(group)) takes_veil(ui::group_color(r.color));
}

void file_row(Model* m, Repo* r, u32 at, const FileRow& f, bool found, const RowsShown& of) {
    const ui::Theme& t = ui::theme();
    const bool named = is_named(*r, f), chosen = static_cast<i32>(at) == of.list.selected, alike = f.shelf == OnShelf::Many, lit = !f.folder && file_lit(r->files, f.path);
    const bool writes = lit && is_written(*m, *r, f.path);
    const u64 id = f.fresh ? 0 : hash_str(f.path);
    const ui::ListRow s = ui::list_row(at, {.id = id, .pad = {found ? 14.0f : 11.0f + static_cast<f32>(f.depth) * k_step, 0, 12, 0}, .gap = 7, .cross = ui::Align::Baseline, .cut = false,
                                            .bg = lit ? gfx::fade(added_color(), chosen ? 0.22f : 0.13f) : ui::Color{}, .name = f.name, .value = writes ? "scrive" : change_name(f.change),
                                            .access = static_cast<u16>(f.folder ? f.open ? Access_Expanded : Access_Collapsed : 0), .kind = "file_row"});
    if (s.toggled) folder_toggle(r->files, f.path);
    if (s.pressed && !alike && f.change != Change::Deleted) format(g_taken, sizeof(g_taken), "%s", f.path);
    ui::push_id(id + 1);
    if (!named) {
        if (found || f.in.len) ui::tooltip(f.path);
        if (alike) menu_of_alike(*r, f);
        else menu_of(m, r, f.path, f.folder, f.change == Change::Deleted);
    }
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
        ui::Style none;
        none.w = none.h = ui::px(12);
        if (f.folder) folder_arrow(f.open);
        else ui::box(none);
    }
    if (alike && !str_ends(f.path, "/")) file_sign(f.name, f.ignored);
    else if (f.folder) ui::icon(f.open ? ui::Icon::FolderOpen : ui::Icon::Folder, gfx::fade(t.text_muted, f.ignored ? 0.5f : 1.0f));
    else file_sign(named ? Str(g_naming.text) : f.name, f.ignored);
    if (named) {
        const bool back = name_field(r, f.fresh);
        ui::pop_id();
        if (back) ui::set_focus(ui::make_id(of.id));
        return;
    }
    if (of.on_shelf)
        if (const ShelfEntry* const e = alike ? nullptr : files_shelved(r->files, f.path); e || alike) row_takes(*r, f, alike ? f.group : e->group);
    ui::pop_id();
    ui::TextStyle name;
    name.ellipsis = true;
    name.color = name_color(f);
    if (!f.folder && is_in_front(*r, f.path)) {
        name.font = t.font_medium;
        if (f.change == Change::None) name.color = t.text;
    }
    ui::text(f.name, name);
    if (found && f.path.len > f.name.len) small_text(ui::frame_str(Str(f.path.ptr, f.path.len - f.name.len - 1)));
    else if (f.in.len) small_text(f.in);
    if (alike) ui::textf(ui::status_style(), "%u", f.many);
    ui::spacer();
    if (writes) being_written();
    else if (f.folder && f.changed_below && !f.open) ui::status_dot(ui::TagKind::Ok);
    else if (f.change == Change::Deleted || f.change == Change::Conflict) small_text(change_name(f.change));
    else if (!f.folder && f.change != Change::None) {
        if (f.added || f.removed) line_counts(f.added, f.removed);
        else small_text(change_name(f.change)); // a picture, an empty file
    }
}

// With Enter: to write in it. If it was being looked for it has been found, and the tree is back, with it in view.
void open_to_write(Model* m, Repo* r, Str path) {
    path = ui::frame_str(path); // (it is of the rows)
    repo_show_file(m, r, path, -1, true);
    r->sheets->take_focus = true;
    if (!g_searching) return;
    g_searching = false;
    g_words[0] = 0;
    g_search_from = 0;
    files_reveal(r->files, path);
    app::request_frame();
}

// The keys that are of the tree, besides those of every list. Left, where there is nothing to close, goes to the folder this one is in.
void keys(Model* m, Repo* r, const FileRow* rows, ui::ListState* list) {
    const u32 at = static_cast<u32>(list->selected);
    const FileRow& f = rows[at];
    const bool there = f.change != Change::Deleted && f.shelf != OnShelf::Many;
    if (there && ui::key_struck(Key::F2)) start_naming(m, r, f.path, path_folder(f.path), f.folder);
    else if (there && ui::key_struck(Key::Delete)) throw_away(*r, f.path, f.folder);
    else if (f.folder && ui::key_struck(f.open ? Key::Left : Key::Right)) folder_toggle(r->files, f.path);
    else if (ui::key_pressed(Key::Left))
        for (u32 i = at; i; --i)
            if (rows[i - 1].depth < f.depth && !rows[i - 1].title) {
                list->selected = static_cast<i32>(i - 1);
                break;
            }
}

// What an Enter or a click opens: once, to have a look; twice, or with Enter, it stays.
void opens(Model* m, Repo* r, const FileRow& f, bool found, const ui::ListState& list) {
    if (f.folder) {
        folder_toggle(r->files, f.path);
    } else if (f.change == Change::Deleted) {
    } else if (list.entered >= 0) {
        open_to_write(m, r, f.path);
    } else {
        repo_show_file(m, r, f.path, -1, list.clicked_twice);
        if (found && list.clicked_twice) files_reveal(r->files, f.path);
    }
}

bool no_file(const void* all, u32 i) { return static_cast<const FileRow*>(all)[i].title || static_cast<const FileRow*>(all)[i].fresh; }
void choose(ui::ListState* list, const FileRow* rows, u32 count, Str path) {
    list->selected = -1;
    for (u32 i = 0; i < count && list->selected < 0; ++i)
        if (!no_file(rows, i) && str_eq(rows[i].path, path)) list->selected = static_cast<i32>(i);
}

void tree(Model* m, Repo* r, bool enter, bool down) { // `enter`, `down`: struck in the field of the search
    const FileRow* rows = nullptr;
    const u32 count = files_rows(r->files, &rows);
    const u64 id = ui::make_id(k_tree);
    const f32 high = gfx::rect_h(ui::last_rect(id)) / ui::scale();
    const bool found = g_searching && g_words[0];
    if (enter && !count) g_search_opens = true; // there is none: one goes on writing
    if (count && (enter || down) && g_words[0]) {
        files_choose(r->files, rows[0].path);
        if (down) ui::set_focus(id);
        else if (rows[0].change != Change::Deleted) open_to_write(m, r, rows[0].path);
    }
    if (g_takes && count) {
        ui::set_focus(id, true);
        if (!files_chosen(r->files).len) files_choose(r->files, rows[rows[0].title && count > 1 ? 1 : 0].path);
    }
    g_takes = false;
    u32 wanted = 0;
    bool on_shelf = false;
    if (files_take_reveal(r->files, &wanted, &on_shelf)) ui::scroll_to(on_shelf ? k_shelf : k_tree, static_cast<f64>(wanted) * k_row - 60, static_cast<f64>(wanted + 1) * k_row + 60);
    if (g_naming.on && g_naming.opens)
        for (u32 i = 0; i < count; ++i)
            if (is_named(*r, rows[i])) ui::scroll_to(k_tree, static_cast<f64>(i) * k_row, static_cast<f64>(i + 1) * k_row);
    ui::ListState& list = g_tree.list;
    choose(&list, rows, count, files_chosen(r->files));
    const i32 at = list.selected;
    ui::Style box;
    box.w = box.h = ui::grow();
    ui::begin(box, 0, "tree");
    ui::begin_list(k_tree, count, k_row, &list, box, {.skips = no_file, .rows = rows, .hover = ui::theme().control});
    if (list.keys && list.selected >= 0) keys(m, r, rows, &list);
    for (u32 i = list.first; i < list.last; ++i) {
        if (rows[i].title) folder_title(i, rows[i]);
        else file_row(m, r, i, rows[i], found, g_tree);
    }
    ui::list_under();
    if (!count && !files_reading(r->files)) {
        ui::Style none;
        none.h = ui::px(k_row);
        none.main = ui::Align::Center;
        none.pad = ui::Edges{14, 0, 14, 0};
        ui::begin(none, 0, "none");
        small_text(found ? files_in_git(r->files) ? "Nessun file con questo nome" : "Si cerca solo in un repository git" : files_gone(r->files) ? "La cartella non c'\xC3\xA8 pi\xC3\xB9" : "La cartella \xC3\xA8 vuota");
        ui::end();
    }
    if (!g_searching && !files_day(r->files)) { // what is free under the last row, and there is always some: the menu of the repository itself
        const u64 under = ui::make_id("under");
        ui::interact(under);
        ui::Style free;
        free.w = ui::grow();
        free.h = ui::px(max_of(high - static_cast<f32>(max_of(count, 1u)) * k_row, k_row));
        ui::box(free, under, "under");
        if (ui::begin_context_menu("menu")) {
            menu_new(m, r, {});
            ui::menu_separator();
            if (ui::menu_item(ui::Icon::Folder, "Mostra in Win&dows")) show_outside(*r, "");
            ui::end_menu();
        }
    }
    ui::end_list();
    // From the shelf it is taken back in here.
    if (is_moving() && !found && gfx::rect_contains(ui::last_rect(id), ui::input().mouse_x, ui::input().mouse_y))
        if (const ShelfEntry* const e = files_shelved(r->files, g_moving.path); e && str_eq(e->path, g_moving.path)) {
            g_moving.to = Moving::To::Tree;
            takes_veil(ui::group_color(r->color));
        }
    ui::end();
    if (list.selected != at && list.selected >= 0) files_choose(r->files, rows[list.selected].path);
    if (const i32 on = list.entered >= 0 ? list.entered : list.clicked; on >= 0) opens(m, r, rows[on], found, list);
}

// ---- the shelf -------------------------------------------------------------------------------------------------

// Some chat is writing in it, now.
bool shelf_written(const Model& m, const Repo& r) {
    for (u32 i = 0; i < r.count; ++i) {
        const Chat& chat = m.chats[r.chats[i]];
        const Talk* talk = chat_talk(chat);
        char inside[520];
        for (u32 f = 0; talk && f < talk->count; ++f)
            if (path_inside(r.folder, talk->files[f].path, inside, sizeof(inside)) && chat_writes(r, chat, *talk, f, inside) && files_shelved(r.files, inside)) return true;
    }
    return false;
}

void group_row(Repo* r, u32 at, const FileRow& f) {
    const bool named = g_group.on && str_eq(g_group.repository, r->folder) && str_eq(g_group.was, f.group);
    ui::push_id(hash_str(f.group));
    ui::list_row(at, {.pad = {14, 0, 12, 0}, .gap = 7, .cross = ui::Align::Center, .kind = "shelf_group"});
    if (named) {
        g_group.seen = true;
        const u64 field = ui::make_id("##group");
        if (g_group.opens) ui::field_focus(field, 0, static_cast<u32>(std::strlen(g_group.text)));
        ui::text_field("##group", g_group.text, sizeof(g_group.text), "Nome del gruppo");
        const Key ended = ui::field_ended();
        const bool left = !g_group.opens && ui::focus() != field;
        g_group.opens = false;
        if (ended != Key::Unknown || left) {
            if (ended != Key::Escape) to_shelf(*r, ShelfAct::Rename, g_group.was, str_trim(g_group.text), false);
            g_group.on = false;
            if (ended != Key::Unknown) ui::set_focus(ui::make_id(k_shelf));
            app::request_frame();
        }
    } else {
        const u64 title = ui::make_id("title"); // (the row of a title does not see the pointer)
        ui::interact(title);
        ui::Style all;
        all.dir = ui::Dir::Row;
        all.w = all.h = ui::grow();
        all.cross = ui::Align::Center;
        ui::begin(all, title, "title");
        ui::caption(f.name);
        ui::end();
        if (ui::begin_context_menu("menu")) {
            if (ui::menu_item(ui::Icon::Edit, "Ri&nomina il gruppo")) name_group(*r, f.group);
            ui::end_menu();
        }
        row_takes(*r, f, f.group);
    }
    ui::pop_id();
}

void shelf_rows(Model* m, Repo* r, f32 most) {
    const FileRow* rows = nullptr;
    const u32 count = files_shelf_rows(r->files, &rows);
    if (!count) return;
    if (g_naming.on && g_naming.opens)
        for (u32 i = 0; i < count; ++i)
            if (is_named(*r, rows[i])) ui::scroll_to(k_shelf, static_cast<f64>(i) * k_row, static_cast<f64>(i + 1) * k_row);
    if (g_group.on && g_group.opens)
        for (u32 i = 0; i < count; ++i)
            if (rows[i].shelf == OnShelf::Group && str_eq(rows[i].group, g_group.was)) ui::scroll_to(k_shelf, static_cast<f64>(i) * k_row, static_cast<f64>(i + 2) * k_row); // with what is in it
    ui::ListState& list = g_shelf.list;
    choose(&list, rows, count, files_chosen(r->files));
    const i32 at = list.selected;
    ui::Style box;
    box.w = ui::grow();
    box.h = ui::px(min_of(static_cast<f32>(count) * k_row, most));
    ui::begin_list(k_shelf, count, k_row, &list, box, {.skips = no_file, .rows = rows, .hover = ui::theme().control});
    if (list.keys && list.selected >= 0) keys(m, r, rows, &list);
    for (u32 i = list.first; i < list.last; ++i) {
        if (rows[i].shelf == OnShelf::Group) group_row(r, i, rows[i]);
        else file_row(m, r, i, rows[i], false, g_shelf);
    }
    ui::end_list();
    if (list.selected != at && list.selected >= 0) files_choose(r->files, rows[list.selected].path);
    if (const i32 on = list.entered >= 0 ? list.entered : list.clicked; on >= 0) opens(m, r, rows[on], false, list);
}

// At the foot of the tree: one row, and what is in it when it is open. With nothing in it, only while there is something to put there.
void shelf(Model* m, Repo* r) {
    const ShelfSays says = files_shelf(r->files);
    if (!says.count && !is_moving()) return;
    // Of the room that the two have together the tree keeps some, however much there is in here.
    const f32 k = ui::scale(), together = (gfx::rect_h(ui::last_rect(ui::make_id(k_tree))) + (says.open ? gfx::rect_h(ui::last_rect(ui::make_id(k_shelf))) : 0)) / k;
    const ui::Theme& t = ui::theme();
    ui::separator();
    const u64 id = ui::make_id("shelf");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(30);
    row.gap = 7;
    row.pad = ui::Edges{11, 0, 12, 0};
    row.cross = ui::Align::Baseline;
    row.bg = gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    row.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(row, id, "shelf");
    const bool written = !says.open && shelf_written(*m, *r);
    char how[64];
    if (written) format(how, sizeof(how), "Shelf, %u, scrive", says.count);
    else if (says.changed && !says.open) format(how, sizeof(how), "Shelf, %u, +%u \xE2\x88\x92%u", says.count, says.added, says.removed);
    else format(how, sizeof(how), "Shelf, %u", says.count);
    ui::access_describe(AccessRole::Button, ui::frame_str(how), {}, says.open ? Access_Expanded : Access_Collapsed);
    folder_arrow(says.open);
    ui::icon(k_shelf_icon, t.text_muted);
    ui::text("Shelf");
    if (says.count) ui::textf(ui::status_style(), "%u", says.count);
    ui::spacer();
    if (!says.open) { // open, each says it of itself
        if (written) being_written();
        else if (says.added || says.removed) line_counts(says.added, says.removed);
        else if (says.changed) ui::status_dot(ui::TagKind::Ok);
    }
    const ShelfEntry* const from = is_moving() ? files_shelved(r->files, g_moving.path) : nullptr;
    if (is_moving() && !from && gfx::rect_contains(ui::last_rect(id), ui::input().mouse_x, ui::input().mouse_y)) {
        g_moving.to = Moving::To::Shelf;
        takes_veil(ui::group_color(r->color));
    }
    ui::end();
    if (s.clicked || f.activated || (f.keys && ui::key_struck(says.open ? Key::Left : Key::Right))) files_shelf_opens(r->files, !says.open);
    g_group.seen = false;
    if (says.open) shelf_rows(m, r, max_of(together * 0.6f, 3 * k_row));
    if (g_group.on && !g_group.opens && !g_group.seen) g_group.on = false; // it is out of view
    if (from && !str_eq(from->path, g_moving.path)) g_moving.to = Moving::To::Nowhere; // it is there with the folder it is in
    if (from && g_moving.to == Moving::To::Group && str_eq(from->group, g_moving.group)) g_moving.to = Moving::To::Nowhere;
    const u64 lit = g_moving.to == Moving::To::Group ? hash_str(g_moving.group) : 0;
    if (lit != g_moving.shown) app::request_frame();
    g_moving.shown = lit;
}

// At the end of the foot: a word, since a tick by itself would say that all is well.
// The commit that was chosen in the history: what it says, who made it and when. Under it, the files it has touched.
void commit_told(Repo* r, ui::Color color) {
    const ui::Theme& t = ui::theme();
    const Graph* graph = past_graph(r->past);
    const u32 at = graph ? graph_find(*graph, files_commit(r->files)) : k_nowhere;
    ui::Style box;
    box.w = ui::grow();
    box.pad = ui::Edges{14, 9, 4, 11};
    box.gap = 6;
    box.bg = gfx::mix(t.bg, color, 0.12f);
    ui::begin(box, 0, "commit_told");
    ui::Style line;
    line.dir = ui::Dir::Row;
    line.w = ui::grow();
    line.gap = 4;
    ui::begin(line, 0, "line");
    const GraphCommit* c = at == k_nowhere ? nullptr : &graph->commits[at];
    ui::Style words;
    words.w = ui::grow();
    words.pad = ui::Edges{0, 2, 0, 0};
    ui::begin(words, 0, "words");
    ui::TextStyle title;
    title.font = t.font_medium;
    title.size = 13.5f;
    title.wrap = title.color_emoji = true;
    ui::text(c ? c->subject : files_commit(r->files), title);
    ui::end();
    if (ui::icon_button(ui::Icon::Close, "all_files")) files_show_commit(r->files, {});
    ui::tooltip("Torna alle modifiche");
    ui::end();
    if (const char* said = c ? past_words(r->past, c->hash) : nullptr; said && said[0]) {
        ui::Style some;
        some.w = ui::grow();
        some.max_h = 132; // a long one scrolls
        some.pad = ui::Edges{0, 0, 10, 0};
        ui::begin_scroll("said", some);
        ui::TextStyle small;
        small.wrap = small.color_emoji = true;
        small.size = 12.5f;
        small.color = gfx::mix(t.text, t.text_muted, 0.5f);
        ui::text(said, small);
        ui::end_scroll();
    }
    if (c) {
        line.gap = 8;
        line.cross = ui::Align::Baseline;
        line.pad = ui::Edges{0, 2, 8, 0};
        ui::begin(line, 0, "who");
        who_sign(*c, branch_color(r->color, graph->lines[c->line].color), c->sent || !graph->server);
        char when[40], text[160];
        const os::DateTime made = os::local_time(c->when);
        day_name(date_of(c->when), when);
        format(text, sizeof(text), "%s, %s %02d:%02d", c->claude ? Str("Claude") : str_eq(c->email, past_me(r->past)) ? Str("Tu") : c->author, when, made.hour, made.minute);
        ui::TextStyle small = ui::status_style();
        small.ellipsis = true;
        ui::text(ui::frame_str(text), small);
        ui::spacer();
        const u64 id = ui::make_id("hash");
        const ui::Signal s = ui::interact(id);
        ui::Style place;
        ui::begin(place, id, "hash");
        ui::access_describe(AccessRole::Button, "Copia l'hash", c->hash);
        ui::TextStyle mono;
        mono.font = t.font_mono;
        mono.size = 11;
        mono.color = s.hovered ? t.text : t.text_muted;
        ui::text(Str(c->hash.ptr, min_of<usize>(c->hash.len, 7)), mono);
        ui::end();
        ui::tooltip("Copia l'hash");
        if (s.hovered) ui::set_cursor(ui::Cursor::Hand);
        if (s.clicked && ui::clipboard_set(c->hash)) ui::toast("Hash copiato");
        ui::end();
    }
    ui::end();
    ui::separator();
}

// The two things the panel is of: half of it each. `count`: what has changed, for git.
bool side_tab(Str name, ui::Icon icon, u32 count, bool chosen, ui::Color color) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id(name);
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    const ui::Color ink = chosen ? t.text : gfx::mix(t.text_muted, t.text, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    ui::Style tab;
    tab.dir = ui::Dir::Row;
    tab.w = tab.h = ui::grow();
    tab.main = ui::Align::Center;
    tab.cross = ui::Align::Baseline;
    tab.gap = 8;
    tab.bg = chosen ? t.control : ui::Color{};
    tab.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(tab, id, "side_tab");
    ui::access_describe(AccessRole::TabItem, name, {}, static_cast<u16>(chosen ? Access_Selected : 0));
    ui::icon(icon, ink, 14);
    ui::TextStyle words;
    words.color = ink;
    if (chosen) words.font = t.font_medium;
    ui::text(name, words);
    if (count) ui::textf(ui::status_style(), "%u", count);
    if (chosen) {
        ui::Style line;
        line.floating = true;
        line.anchor_y = line.pivot_y = 1;
        line.w = ui::pct(100);
        line.h = ui::px(2);
        line.bg = color;
        ui::box(line, 0, "chosen");
    }
    ui::end();
    return s.clicked || f.activated;
}

void side_tabs(Model* m, Repo* r, ui::Color color) {
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(33);
    row.cross = ui::Align::Stretch;
    ui::begin(row, 0, "side_tabs");
    if (side_tab("File", ui::Icon::Folder, 0, !r->git, color)) repo_git(m, r, false);
    ui::tooltip("I file del repository");
    ui::divider();
    if (side_tab("Git", ui::Icon::Branch, files_news(r->files).count, r->git, color)) repo_git(m, r, true);
    ui::tooltip(with_keys("Commit, History e branch", k_git));
    ui::end();
    ui::separator();
}

bool to_commit() {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("commit");
    const ui::Signal s = ui::interact(id);
    ui::Style place;
    place.pad = ui::pad(8, 3);
    place.radius = t.radius;
    place.bg = gfx::mix(t.control, t.control_hover, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    ui::begin(place, id, "to_commit");
    ui::access_describe(AccessRole::Button, "Commit");
    ui::TextStyle word = ui::status_style();
    word.color = t.text;
    ui::text("Commit", word);
    ui::end();
    ui::tooltip(with_keys("Che cosa va nel commit", k_commit));
    if (s.hovered) ui::set_cursor(ui::Cursor::Hand);
    return s.clicked;
}

} // namespace

void being_written() {
    ui::Style pair;
    pair.dir = ui::Dir::Row;
    pair.gap = 4;
    pair.cross = ui::Align::Baseline;
    ui::begin(pair, 0, "being_written");
    ui::icon(ui::Icon::Edit, added_color(), 13);
    ui::TextStyle word = ui::status_style();
    word.color = added_color();
    ui::text("scrive", word);
    ui::end();
}

Str last_folders(Str path) {
    usize end = path.len;
    while (end && path.ptr[end - 1] != '/') --end;
    if (!end) return "/";
    usize from = end - 1;
    for (u32 seen = 0; from && (seen += path.ptr[from - 1] == '/' ? 1 : 0) < 2;) --from;
    return Str(path.ptr + from, end - 1 - from);
}

bool is_written(const Model& m, const Repo& r, Str path) {
    for (u32 i = 0; i < r.count; ++i) {
        const Chat& chat = m.chats[r.chats[i]];
        const Talk* talk = chat_talk(chat);
        char inside[520];
        for (u32 f = 0; talk && f < talk->count; ++f)
            if (chat_writes(r, chat, *talk, f, path) && path_inside(r.folder, talk->files[f].path, inside, sizeof(inside)) && str_eq(inside, path)) return true;
    }
    return false;
}

void folder_arrow(bool open) {
    ui::Style arrow;
    arrow.w = arrow.h = ui::px(12);
    ui::canvas(arrow, open ? paint_arrow<true> : paint_arrow<false>, nullptr, 0, "arrow");
}

void copy_path(const Repo& r, Str path, bool whole) {
    char text[1200];
    format(text, sizeof(text), "%s%s%s", whole ? r.folder : "", whole ? "\\" : "", path);
    if (whole)
        for (char* c = text; *c; ++c)
            if (*c == '/') *c = '\\';
    ui::clipboard_set(text);
}

void file_menu(Model* m, Repo* r, Str path) { menu_of(m, r, path, false); }

void search_opens(int where) {
    if (!g_has) g_search_from = ui::focus();
    g_searching = g_search_opens = true;
    g_where = where;
    app::request_frame();
}

void explorer_search_name() { search_opens(0); }

void explorer_search_ends() {
    g_searching = false;
    g_words[0] = 0;
    g_search_from = 0;
}

void explorer_search(const Repo& r) {
    search_opens(1);
    const Sheet* sheet = repo_sheet(r) ? sheet_now(r.sheets) : nullptr;
    if (!sheet || !sheet->there || sheet->text.state != edit::DocState::Ready) return;
    const edit::Document& d = sheet->text;
    const u32 from = min_of(d.caret.at, d.caret.anchor), to = max_of(d.caret.at, d.caret.anchor);
    if (to - from < 2 || to - from >= sizeof(g_words) || edit::buffer_line_of(d.buffer, from) != edit::buffer_line_of(d.buffer, to)) return;
    Scratch scratch;
    format(g_words, sizeof(g_words), "%s", edit::buffer_range(d.buffer, from, to, scratch.arena));
}

void explorer_take_keyboard() {
    (g_searching ? g_search_opens : g_takes) = true;
    app::request_frame();
}

bool explorer_has_keyboard() { return g_has; }

Str explorer_taken() {
    if (!g_taken[0]) return {};
    const Str path = ui::frame_str(g_taken);
    g_taken[0] = 0;
    return path;
}

void explorer_moving(Str path) { format(g_moving.path, sizeof(g_moving.path), "%s", path); }
bool explorer_takes() { return is_moving() && g_moving.to != Moving::To::Nowhere; }
void explorer_let_go(Repo* r) {
    if (!explorer_takes() || !r->files) return;
    const ShelfEntry* const from = files_shelved(r->files, g_moving.path);
    bool folder = from && from->folder;
    const FileRow* rows = nullptr;
    const u32 count = files_rows(r->files, &rows);
    for (u32 i = 0; i < count && !from; ++i)
        if (str_eq(rows[i].path, g_moving.path)) folder = rows[i].folder;
    to_shelf(*r, g_moving.to == Moving::To::Tree ? ShelfAct::Back : ShelfAct::Put, g_moving.path, g_moving.to == Moving::To::Group ? Str(g_moving.group) : Str(), folder);
    g_moving.path[0] = 0;
}

void explorer_questions(Model* m) {
    if (!g_throwing.on) return;
    char message[700];
    format(message, sizeof(message), "%s va nel Cestino%s.", g_throwing.path, g_throwing.folder ? ", con tutto ci\xC3\xB2 che contiene" : "");
    ui::ConfirmDesc d;
    d.title = g_throwing.folder ? "Eliminare la cartella?" : "Eliminare il file?";
    d.message = message;
    d.yes = "Elimina";
    d.cancel = "Annulla";
    if (g_throwing.opens) ui::open_dialog("throw_away");
    g_throwing.opens = false;
    const ui::Answer answer = ui::confirm("throw_away", d);
    if (answer == ui::Answer::None) return;
    g_throwing.on = false;
    app::request_frame();
    if (answer != ui::Answer::Yes) return;
    for (u32 i = 0; i < m->count; ++i) {
        Repo& r = m->repos[i];
        if (!r.files || !str_eq(r.folder, g_throwing.repository)) continue;
        if (!disk_ask(r, DiskWork::Trash, g_throwing.path, {})) say_busy();
        else if (str_eq(files_chosen(r.files), g_throwing.path)) files_choose(r.files, files_after(r.files, g_throwing.path));
    }
}

void show_outside(const Repo& r, Str path) {
    char whole[1200];
    format(whole, sizeof(whole), "%s/%s", r.folder, path);
    app::show_outside(whole);
}

void explorer(Model* m, f32 width) {
    const ui::Theme& t = ui::theme();
    Repo* r = &m->repos[m->current];
    if (!r->files) return;
    if (g_naming.on && !str_eq(g_naming.repository, r->folder)) stop_naming(m); // one has gone elsewhere
    const ui::Color color = ui::group_color(r->color);
    ui::push_id(ui::make_id(r->folder)); // each repository where it was left
    ui::Style panel;
    panel.w = ui::px(width);
    panel.h = ui::grow();
    panel.bg = t.bg;
    panel.clip = true;
    ui::begin(panel, ui::make_id("explorer"), "explorer");

    ui::Style head;
    head.dir = ui::Dir::Row;
    head.w = ui::grow();
    head.h = ui::px(34);
    head.pad = ui::Edges{14, 0, 4, 0};
    head.cross = ui::Align::Baseline;
    ui::begin(head, 0, "explorer_header");
    bool enter = false, down = false; // for the list
    if (g_searching) {
        const u64 field = ui::make_id("##find");
        if (g_search_opens) ui::set_focus(field, true);
        g_search_opens = false;
        const bool in_list = ui::focus() == ui::make_id(k_tree) || ui::focus() == found_id();
        const bool leave = (ui::focus() == field || (in_list && !g_naming.on)) && ui::key_struck(Key::Escape); // asked first: the field takes it for itself
        down = ui::focus() == field && ui::key_struck(Key::Down);
        ui::text_field("##find", g_words, sizeof(g_words), g_where ? "Cerca nei file" : "Cerca un file");
        enter = ui::field_ended() == Key::Enter;
        if (leave) {
            g_searching = false;
            g_words[0] = 0;
            ui::set_focus(g_search_from, true);
            g_search_from = 0;
            app::request_frame();
        }
    } else {
        ui::TextStyle name;
        name.font = t.font_medium;
        name.size = 13.5f;
        name.color = color;
        name.ellipsis = true;
        ui::text(r->name, name);
        if (const GitNews& news = files_news(r->files); news.branch[0]) { // once, for all its chats: they are in the same folder
            ui::Style branch;
            branch.dir = ui::Dir::Row;
            branch.w = ui::grow();
            branch.gap = 5;
            branch.pad = ui::Edges{10, 0, 6, 0};
            branch.cross = ui::Align::Baseline;
            ui::begin(branch, 0, "branch");
            ui::icon(ui::Icon::Branch, t.text_muted, 13);
            small_text(news.branch);
            ui::end();
            ui::tooltip(news.branch);
        } else {
            ui::spacer();
        }
    }
    if (ui::icon_button(g_searching ? ui::Icon::Close : ui::Icon::Search, "find")) {
        g_searching = !g_searching;
        if (g_searching) repo_git(m, r, false); // it is among the files
        g_search_from = 0;
        g_words[0] = 0;
        g_search_opens = g_searching;
        app::request_frame();
    }
    ui::tooltip(g_searching ? Str("Torna ai file") : with_keys("Cerca", k_search_name));
    if (!g_searching && !r->git) {
        if (ui::icon_button(ui::Icon::Collapse, "close_all")) folders_close(r->files);
        ui::tooltip("Chiude tutte le cartelle");
    }
    ui::end();
    ui::separator();
    if (g_searching) {
        ui::Style where;
        where.dir = ui::Dir::Row;
        where.w = ui::grow();
        where.h = ui::px(34);
        where.pad = ui::Edges{14, 0, 12, 0};
        where.gap = 14;
        where.cross = ui::Align::Baseline;
        ui::begin(where, 0, "search_where");
        constexpr const char* k_where[] = {"Nome", "Testo"};
        for (int i = 0; i < 2; ++i) {
            if (page_tab(k_where[i], g_where == i, color)) {
                g_where = i;
                g_search_opens = true; // one goes on writing
            }
            ui::tooltip(ui::keys_text(i ? k_search.keys : k_search_name.keys));
        }
        ui::spacer();
        if (g_where) ui::text(found_count(), ui::status_style());
        ui::end();
    }
    if (r->git && !files_in_git(r->files) && !files_reading(r->files)) repo_git(m, r, false); // it is no repository any more
    if (!g_searching && files_in_git(r->files)) side_tabs(m, r, color);
    // To commit; or, under here, what has been chosen in the history: from when git has said what it has touched.
    const u64 commits_of = ui::make_id("commits");
    const bool chosen = files_commit(r->files).len ? g_commits_of != commits_of || !files_commit_waits(r->files) : files_day(r->files) != nullptr;
    g_commits_of = !g_searching && r->git && !chosen ? commits_of : 0;
    if (g_commits_of) {
        files_find(r->files, {});
        find_light({});
        inside_stop();
        g_has = false;
        if (!commit_on(*r) && files_news(r->files).count) commit_begin(*r);
        if (commit_on(*r)) {
            commit_page(m, r, color);
        } else if (!files_reading(r->files) && !files_news(r->files).count) {
            ui::Style none;
            none.pad = ui::Edges{14, 12, 14, 0};
            ui::begin(none, 0, "none");
            small_text("Niente da committare");
            ui::end();
        }
        ui::end();
        ui::pop_id();
        return;
    }
    const bool inside = g_searching && g_where;
    files_find(r->files, g_searching && !g_where ? Str(g_words) : Str());
    find_light(inside ? Str(g_words) : Str());
    if (!inside) inside_stop();

    const Day* const day = files_day(r->files);
    const bool of_commit = files_commit(r->files).len != 0;
    if (!g_searching && of_commit) {
        commit_told(r, color);
    } else if (!g_searching && day) { // only what that day has touched, and the way back
        char name[40];
        day_name(day->date, name);
        ui::Style title;
        title.dir = ui::Dir::Row;
        title.w = ui::grow();
        title.pad = ui::Edges{14, 0, 4, 0};
        title.h = ui::px(34);
        title.cross = ui::Align::Baseline;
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
        ui::tooltip("Torna alle modifiche");
        ui::end();
        ui::separator();
    } else if (!g_searching) {
        touched_in_its_room(m, r, color);
        ui::Style title;
        title.pad = ui::Edges{14, 8, 0, 4};
        ui::begin(title, 0, "title");
        ui::caption("File");
        ui::end();
    }
    g_naming.seen = false;
    g_moving.to = Moving::To::Nowhere;
    if (inside) found_list(m, r, g_words, enter, down);
    else tree(m, r, enter, down);
    if (!g_searching && !day && !of_commit) shelf(m, r);
    if (g_naming.on && !g_naming.opens && !g_naming.seen) stop_naming(m); // it has gone out of view, or is not there any more
    g_has = ui::focus() && (ui::focus() == ui::make_id(k_tree) || ui::focus() == ui::make_id(k_shelf) || ui::focus() == ui::make_id("shelf") || ui::focus() == found_id() || ui::focus() == ui::make_id("##find"));

    const GitNews& news = files_news(r->files);
    if (files_in_git(r->files)) {
        ui::separator();
        ui::Style foot;
        foot.dir = ui::Dir::Row;
        foot.w = ui::grow();
        foot.h = ui::px(27);
        const bool commits = !day && !of_commit && news.count;
        foot.pad = ui::Edges{14, 0, commits ? 4.0f : 12.0f, 0};
        foot.gap = 8;
        foot.cross = ui::Align::Baseline;
        ui::begin(foot, 0, "explorer_footer");
        const u32 changed = day ? day->count : of_commit ? 0 : news.count;
        ui::TextStyle words = ui::status_style();
        words.ellipsis = true;
        if (!changed) ui::text(of_commit ? "" : "Niente di cambiato", words);
        else if (changed == 1) ui::text("Un file cambiato", words);
        else ui::textf(words, "%u file cambiati", changed);
        ui::spacer();
        if (day) line_counts(day->added, day->removed);
        else if (!news.partial && !of_commit) line_counts(news.added, news.removed);
        if (commits) {
            if (to_commit()) {
                repo_git(m, r, true);
                commit_write(*r);
            }
        }
        ui::end();
    }
    ui::end();
    ui::pop_id();
}

} // namespace orbit
