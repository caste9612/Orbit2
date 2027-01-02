// Orbit 2: the repositories one works on, and in each the chats of Claude Code side by side.
//
//     orbit2 [folder...]          opens those repositories too
//     orbit2 --data <folder>      keeps what is open there, and not in the folder of the user
//     orbit2 --claude <command>   another program in place of claude (tests/fake-claude.ps1)
//     orbit2 --scene <name>       an invented state, for a picture (scene.cpp)

#include "arranging.h"
#include "away.h"
#include "beside.h"
#include "chats.h"
#include "clock.h"
#include "commands.h"
#include "commit_page.h"
#include "cursor_page.h"
#include "explorer.h"
#include "find.h"
#include "from_orbit.h"
#include "git_hands.h"
#include "home.h"
#include "html.h"
#include "inside.h"
#include "layout.h"
#include "link_path.h"
#include "notices_page.h"
#include "notifying.h"
#include "page.h"
#include "past_page.h"
#include "paste.h"
#include "reading_page.h"
#include "resume.h"
#include "run_page.h"
#include "theme_page.h"
#include "settings.h"
#include "scene.h"
#include "signs.h"
#include "spaces.h"
#include "site_address.h"
#include "tree_work.h"
#include "wrote.h"

#include "celere/core/parse.h"

#include <cmath>
#include <cstring>

using namespace celere;
using namespace orbit;

namespace {

constexpr f32 k_bar = 38;    // the title bar, with the repositories in it
constexpr f32 k_header = 34; // of a chat, and of the explorer
constexpr f32 k_chat_pad = 14; // its name, what was asked, its terminal and its foot begin in the same place
constexpr f32 k_with_files = 860; // a window narrower than this shows only the chats
constexpr f32 k_well_wide = 460; // for a chat
constexpr f32 k_least_beside = 312; // of the notes and of the chats: where there is no room for both, the notes are in front
constexpr f32 k_with_words = 245; // a chat shorter than this is only its terminal
constexpr f32 k_least_files = 180;  // of the explorer: the first that gives way, or the chats would be the ones to go
constexpr u32 k_none = ~0u, k_the_notes = k_none - 1, k_the_files = k_none - 2, k_the_chats = k_none - 3; // in the place of a chat

struct State {
    Model model;
    struct { // what goes in the notes of a repository, when they are next on the screen
        char folder[600] = "", text[k_most_note] = "";
        bool at_pointer = false;
    } for_notes;
    // What was asked for in a frame is done at the start of the next, when nothing draws the terminals any more.
    u32 wake = k_none, close = k_none; // places in Model::chats
    u32 close_repo = k_none, begin_again = k_none, go_on = k_none, go_away = k_none, come_back = k_none;
    bool follow = false; // the one that comes back is gone to, also in another repository
    u32 focus = k_none; // the chat to give the keyboard to
    u32 typing_in = k_none; // the one that had it in the last frame
    u32 waiting = 0; // chats that wait for the user, in the last frame
    f32 turned = 0;     // the wheel, with Ctrl, and less than a notch
    enum class Ask : u8 { None, CloseChat, CloseRepo, Quit, Paste } ask = Ask::None;
    app::WindowId ask_in; // the window it was asked in, and is answered in
    bool ask_opens = false;
    u32 ask_about = k_none;
    char running[64] = ""; // the program the question is about
    AtWork at_work;        // what an update would stop...
    f64 at_work_at = 0;    // ...asked then
    char at_work_name[64] = "";
    bool choose_folder = false;
    u32 insists = k_none;        // one that is open elsewhere: whether it still is, for who has just asked
    bool was_active = false;     // the window, in the last frame...
    u32 was_in = k_none;         // ...and the repository in view
    bool pwsh = false; // the shell is PowerShell
    // What is being taken somewhere else with the mouse: a chat onto another, the tab of a repository along the bar.
    enum class Moves : u8 { None, Chat, Repo, File } moves = Moves::None;
    char file[520] = ""; // the one that is moved, from the repository
    u32 moved = 0;      // its place in Model::chats, or that of the repository
    f32 taken_x = 0, taken_y = 0;
    bool far = false;   // from where it was taken: it is not a click
    u32 onto = k_none;  // where it would go, as `moved`
    u32 swap[2] = {k_none, k_none}; // two places in Model::chats
    u32 move_repo[2] = {k_none, k_none}; // from, to
    // The name that is being written.
    u32 renaming = k_none; // a place in Model::chats
    bool rename_in_bar = false;
    bool rename_opens = false;
    char new_name[128] = "";
    BesideSignal beside; // of the frame before: which commands there are
    char title[256] = "";
};
State g;

Repo* current_repo() { return g.model.count ? &g.model.repos[g.model.current] : nullptr; }

void ask(State::Ask what, u32 about) {
    g.ask = what;
    g.ask_about = about;
    g.ask_opens = true;
    g.ask_in = what == State::Ask::Quit ? app::WindowId{} : app::window_current();
    app::request_frame();
}

struct Room {
    f32 width, height;
};
Room window_room() {
    i32 width = 0, height = 0;
    if (app::window()) os::window_size(app::window(), &width, &height);
    if (width > 0 && height > 0) return {static_cast<f32>(width) / ui::scale(), static_cast<f32>(height) / ui::scale()};
    const ui::Rect all = ui::last_rect(ui::make_id("all")); // in a photograph there is no window
    if (gfx::rect_w(all) > 0) return {gfx::rect_w(all) / ui::scale(), gfx::rect_h(all) / ui::scale()};
    app::request_frame();
    return {1240, 800};
}

// ---- the bar --------------------------------------------------------------------------------------------

// The arrangement goes by the window, and not by how wide the explorer has been made: a border that is dragged moves what
// is beside it, and nothing jumps.
Arrangement arrangement_of(const Repo& r) {
    const f32 window = window_room().width, free = window >= k_with_files ? window - 258 : window;
    return arrange(chats_in_view(g.model, r).count, repo_middle(r) ? free * 0.5f : free, window_room().height - k_bar - k_header, r.columns);
}

void leave_terminals() { // none of them has the keyboard any more
    if (Repo* before = current_repo())
        for (u32 i = 0; i < before->count; ++i)
            if (term::Terminal* t = g.model.chats[before->chats[i]].terminal) term::terminal_focus(t, false);
}

void go_to_repo(u32 index) {
    leave_terminals();
    g.model.all = false;
    g.model.current = index;
    g.model.changed = true;
    const Repo& r = g.model.repos[index];
    if (r.count) g.focus = r.chats[r.current];
}

bool find_place(u32 chat, u32* repo, u32* place) {
    for (u32 r = 0; r < g.model.count; ++r)
        for (u32 c = 0; c < g.model.repos[r].count; ++c)
            if (g.model.repos[r].chats[c] == chat) {
                *repo = r;
                *place = c;
                return true;
            }
    return false;
}

void go_to_chat(Repo* r, u32 place) {
    if (g.model.chats[r->chats[place]].away.is) return away_front(r->chats[place]);
    if (term::Terminal* before = g.model.chats[r->chats[r->current]].terminal) term::terminal_focus(before, false);
    if (r->current != place) g.model.changed = true;
    r->current = place;
    g.focus = r->chats[place];
    app::request_frame();
}

void go_to(u32 repo, u32 place) {
    if (const u32 slot = g.model.repos[repo].chats[place]; g.model.chats[slot].away.is) return away_front(slot);
    g.model.repos[repo].current = place;
    g.model.changed = true;
    if (app::window_current() != app::WindowId{}) app::window_to_front({}); // one was in the window of another chat
    go_to_repo(repo);
}

// With the arrows, from a chat to the one beside it. The notes are on the left of all of them, and on the left of the notes the files.
void go_beside(Repo* r, i32 across, i32 down) {
    const bool with_files = r->files && !r->git && window_room().width >= k_with_files, in_files = with_files && explorer_has_keyboard();
    const bool in_text = g.beside.in_notes || g.beside.in_file, text = repo_sheet(*r);
    if (in_files && across < 0) return;
    if (in_files && text && across > 0) {
        r->sheets->take_focus = true;
        app::request_frame();
        return;
    }
    const InView view = chats_in_view(g.model, *r);
    if (across < 0 && with_files && (in_text || (!text && !view.count))) {
        explorer_take_keyboard();
        return;
    }
    if (!view.count) return;
    const u32 now = r->chats[r->current];
    if (g.typing_in != now && g.model.chats[now].terminal) { // from wherever one is
        go_to_chat(r, r->current);
        return;
    }
    i32 to;
    if (r->one) {
        to = static_cast<i32>(view.current) + across + down;
        if (to >= static_cast<i32>(view.count)) to = -1;
    } else {
        to = beside_in(arrangement_of(*r), r->tall, view.current, across, down);
    }
    if (to >= 0) {
        go_to_chat(r, view.place[to]);
    } else if (across < 0 && text) {
        leave_terminals();
        r->sheets->take_focus = true;
        app::request_frame();
    } else if (across < 0 && with_files) {
        leave_terminals();
        explorer_take_keyboard();
    }
}

// The next one that waits for the user, after the one that is in front: in this repository, then in the others.
void go_to_waiting(u32 repo, u32 from) { // the first from there on, and round
    const Model& m = g.model;
    for (u32 i = 0; i <= m.count; ++i) {
        const u32 r = (repo + i) % m.count;
        for (u32 c = i ? 0 : from; c < m.repos[r].count; ++c)
            if (chat_waits(m.chats[m.repos[r].chats[c]])) {
                go_to(r, c);
                return;
            }
    }
}
bool any_waits() {
    for (const Chat& chat : g.model.chats)
        if (chat.used && chat_waits(chat)) return true;
    return false;
}

void rename(u32 slot, bool in_bar = false) { // where its name is written twice, in the one that was pressed
    g.renaming = slot;
    g.rename_in_bar = in_bar;
    g.rename_opens = true;
    format(g.new_name, sizeof(g.new_name), "%s", chat_name(g.model.chats[slot]));
    app::request_frame();
}

void go_away(u32 slot) { // to a window of its own
    g.go_away = slot;
    app::request_frame();
}
void go_on(u32 slot) { // from where it was cut
    g.go_on = slot;
    g.focus = slot;
    app::request_frame();
}

void resume_button(u32 slot) {
    if (ui::button("Resume", ui::ButtonKind::Primary)) go_on(slot);
    ui::tooltip(k_what_goes_on);
}

void come_back(u32 slot) {
    g.come_back = slot;
    app::request_frame();
}
void say_no_more_windows() { ui::toast("Ci sono gi\xC3\xA0 dieci chat in una finestra loro", ui::TagKind::Warn); }

void swap(u32 a, u32 b) {
    g.swap[0] = a;
    g.swap[1] = b;
    app::request_frame();
}

void move_repo(u32 from, u32 to) {
    g.move_repo[0] = from;
    g.move_repo[1] = to;
    app::request_frame();
}

// ---- with the mouse, to another place ---------------------------------------------------------------------

void take(State::Moves what, u32 which) {
    g.moves = what;
    g.moved = which;
    g.taken_x = ui::input().mouse_x;
    g.taken_y = ui::input().mouse_y;
    g.far = false;
    g.onto = k_none;
}

void file_let_go();

// At the start of a frame: it is still held, or it has been let go.
void move_on() {
    if (g.moves == State::Moves::None) return;
    ui::track_mouse();
    const ui::Input& in = ui::input();
    if (ui::key_struck(Key::Escape)) {
        ui::spend_keys();
        g.moves = State::Moves::None;
        return;
    }
    if (in.down[0]) {
        g.far = g.far || std::abs(in.mouse_x - g.taken_x) + std::abs(in.mouse_y - g.taken_y) > 8 * ui::scale();
        g.onto = k_none; // the places say it again
        return;
    }
    const Room room = window_room();
    if (const f32 k = ui::scale(); g.far && g.moves == State::Moves::Chat && (in.mouse_x < 0 || in.mouse_y < 0 || in.mouse_x > room.width * k || in.mouse_y > room.height * k)) { // out of the window: it has one of its own, there
        u32 repo = 0, place = 0;
        if (find_place(g.moved, &repo, &place) && !g.model.chats[g.moved].away.is) {
            if (away_opens_at_pointer(&g.model, repo, place)) g.focus = g.moved, away_front(g.moved);
            else say_no_more_windows();
        }
    } else if (g.far && g.onto != k_none) {
        u32 repo = 0, from = 0, to = 0;
        if (g.moves == State::Moves::Repo) repo_move(&g.model, g.moved, g.onto);
        else if (g.onto == k_the_chats) g.come_back = g.moved;
        else if (g.moves == State::Moves::File) file_let_go();
        else if (find_place(g.moved, &repo, &from) && find_place(g.onto, &repo, &to)) chats_swap(&g.model, &g.model.repos[repo], from, to);
    }
    g.moves = State::Moves::None;
}

void take_file(Str path) {
    if (!path.len) return;
    take(State::Moves::File, k_none);
    format(g.file, sizeof(g.file), "%s", path);
}

// A chat that is in a window of its own, taken by its name in the bar: it can be put back among the others.
bool comes_back() { return g.moves == State::Moves::Chat && g.far && g.model.chats[g.moved].away.is; }

bool is_moving(State::Moves what, u32 which) { return g.moves == what && g.far && g.moved == which; }
bool would_take(State::Moves what, u32 which, ui::Rect place) { // it is over that place
    if (g.moves != what || !g.far || g.moved == which || !gfx::rect_contains(place, ui::input().mouse_x, ui::input().mouse_y)) return false;
    g.onto = which;
    return true;
}

Str name_moved() {
    if (g.moves == State::Moves::Repo) return g.model.repos[g.moved].name;
    if (g.moves == State::Moves::Chat) return chat_name(g.model.chats[g.moved]);
    const char* const last = std::strrchr(g.file, '/');
    return last ? last + 1 : g.file;
}

// The name of what is moved, beside the pointer.
void moving_name() {
    if (g.moves == State::Moves::None || !g.far) return;
    const ui::Theme& t = ui::theme();
    ui::Style plate;
    plate.floating = true;
    plate.offset_x = ui::input().mouse_x / ui::scale() + 12;
    plate.offset_y = ui::input().mouse_y / ui::scale() + 10;
    plate.h = ui::px(26);
    plate.pad = ui::pad(10, 0);
    plate.main = ui::Align::Center;
    plate.bg = t.popup;
    plate.border = 1;
    plate.border_color = t.popup_border;
    plate.radius = t.radius;
    ui::begin(plate, 0, "moving_name");
    const Str name = name_moved();
    const Str shown = str_first(name, 40);
    char text[60];
    format(text, sizeof(text), "%s%s", shown, shown.len < name.len ? "\xE2\x80\xA6" : "");
    ui::text(ui::frame_str(text));
    ui::end();
}

void add_folder(Str folder) {
    const i32 at = repo_open(&g.model, folder);
    if (at >= 0) go_to_repo(static_cast<u32>(at));
    else if (g.model.repo_held) ui::toast("Che cosa c'era aperto l\xC3\xAC non si legge adesso: riprova", ui::TagKind::Warn);
    else ui::toast(g.model.count == k_most_repos ? "Sono gi\xC3\xA0 aperti sedici repository" : "La cartella non si apre", ui::TagKind::Warn);
}

void no_room() {
    const Repo* r = current_repo();
    ui::toast(r && r->count == k_most_in_repo ? "Qui ci sono gi\xC3\xA0 sei chat" : "Sono gi\xC3\xA0 aperte quarantotto chat", ui::TagKind::Warn);
}

void new_chat(bool claude) {
    if (!chat_open(&g.model, g.model.current, claude)) {
        no_room();
        return;
    }
    const Repo& r = *current_repo();
    g.focus = r.chats[r.current];
}

// The chat that the notes go to: the one the user was in last, or the first that can take them.
i32 chat_for_notes(const Repo& r) {
    const auto can = [&](u32 i) {
        const Chat& chat = g.model.chats[r.chats[i]];
        return chat.claude && chat.terminal && !chat.ended;
    };
    if (r.count && can(r.current)) return static_cast<i32>(r.current);
    for (u32 i = 0; i < r.count; ++i)
        if (can(i)) return static_cast<i32>(i);
    return -1;
}

constexpr f64 k_draft_kept = 2; // seconds after the last letter

// After what is there already, where one writes to a chat that is read. False: there is no room for all of it.
bool add_to_draft(Reading* page, Str text, char between) {
    const usize at = std::strlen(page->draft);
    if (at + text.len + 2 > sizeof(page->draft)) return false;
    const bool apart = at && page->draft[at - 1] != ' ' && page->draft[at - 1] != '\n';
    char* const end = page->draft + at + apart;
    if (apart) page->draft[at] = between;
    std::memcpy(end, text.ptr, text.len);
    end[text.len] = 0;
    page->draft_grown = true;
    return true;
}

void say_too_long() { ui::toast("\xC3\x88 troppo lungo per stare qui: dallo a Claude come file", ui::TagKind::Warn); }
void say_starting() { ui::toast("Claude sta partendo: riprova tra un momento", ui::TagKind::Warn); }

// Written where one types, as a text that is pasted: whether it goes is for the user, who gives the Enter.
void send_notes(Repo* r) {
    const i32 place = chat_for_notes(*r);
    if (place < 0) return;
    Chat& chat = g.model.chats[r->chats[place]];
    if (chat.doing == Doing::Asking) { // a question is open, and there one does not type
        ui::toast("La chat ti sta chiedendo qualcosa: prima rispondi", ui::TagKind::Warn);
        return;
    }
    const bool reads = chat.reads && chat.page;
    if (!reads && !chat_listens(chat)) return say_starting();
    Scratch scratch;
    const Str text = beside_take(r, scratch.arena);
    if (!text.len) return;
    if (!reads || !add_to_draft(chat.page, text, '\n')) {
        if (!term::terminal_paste(chat.terminal, text)) return;
        chat.reads = false;
    }
    go_to_chat(r, static_cast<u32>(place));
    ui::spend_keys(); // the Enter of the command is not also one for the chat
    app::request_frame();
}

// What one wants to say of it, or to say again, is written there.
// From a chat in a window of its own, to something that is shown in the first one.
void to_first_window(const Repo* r) {
    if (app::window_current() == app::WindowId{}) return;
    g.model.all = false;
    g.model.current = static_cast<u32>(r - g.model.repos);
    g.model.changed = true;
    app::window_to_front({});
    app::request_frame();
}

void put_in_notes(Repo* r, Str text) {
    to_first_window(r);
    Sheets* const sheets = repo_sheets(&g.model, r);
    format(g.for_notes.text, sizeof(g.for_notes.text), "%s", text);
    format(g.for_notes.folder, sizeof(g.for_notes.folder), "%s", r->folder);
    g.for_notes.at_pointer = false;
    repo_git(&g.model, r, false);
    if (!r->beside) g.model.changed = true;
    r->beside = true;
    sheet_show(sheets, 0);
    app::request_frame();
}

// The notes come, with the keyboard, and beside them the files that are open; there already, all of it goes, and the keyboard
// with it to the chat.
void turn_beside(Repo* r) {
    Sheets* const sheets = repo_sheets(&g.model, r);
    const bool comes = r->git || !r->beside;
    repo_git(&g.model, r, false);
    if (comes) {
        sheet_show(sheets, 0);
        sheets->take_focus = true;
    } else {
        if (sheet_now(sheets)->there) sheet_left(sheets, sheet_now(sheets));
        sheets->take_focus = false;
        g.beside = {};
        if (r->count) g.focus = r->chats[r->current];
    }
    r->beside = comes;
    r->will_be_beside = false;
    g.model.changed = true;
    app::request_frame();
}

// The chat as it is read, and back to its terminal: the program in it is the same, and goes on.
void turn_reading(Repo* r, u32 place) {
    Chat& chat = g.model.chats[r->chats[place]];
    chat.reads = !chat.reads;
    if (chat.reads && chat.terminal) term::terminal_focus(chat.terminal, false);
    r->current = place;
    g.focus = r->chats[place];
    g.model.changed = true;
    app::request_frame();
}

// Every chat in a list, and back to where one was.
void turn_all() {
    if (!g.model.all) {
        leave_terminals();
        ui::set_focus(0);
        g.model.all = true;
        g.beside = {};
    } else {
        go_to_repo(g.model.current);
    }
    app::request_frame();
}

// What there is to commit and the history, in place of the files; and back.
void turn_git(Repo* r) {
    explorer_search_ends();
    g.beside = {};
    if (r->git && r->count) g.focus = r->chats[r->current];
    repo_git(&g.model, r, !r->git);
}

// ---- what is not a text ----

void give_text(u32 slot, Str text) {
    Chat& chat = g.model.chats[slot];
    if (!text.len || !chat.used || !chat.terminal || chat.ended) return;
    if (chat.claude && chat.doing == Doing::Asking) {
        ui::toast("La chat ti sta chiedendo qualcosa: prima rispondi", ui::TagKind::Warn);
        return;
    }
    if (chat.reads && chat.page) { // where one is writing
        if (!add_to_draft(chat.page, text, ' ')) return say_too_long();
        g.focus = slot;
        app::request_frame();
        return;
    }
    if (app::option("--scene")) term::terminal_feed(chat.terminal, text); // no program is there to write it
    else if (!term::terminal_paste(chat.terminal, text)) return;
    ui::terminal_show_end(&chat.view);
    g.focus = slot;
    app::request_frame();
}

// Where some files are, written in a chat; what to do with them the user says.
void give_paths(u32 slot, const Str* paths, u32 count) {
    usize room = 1;
    for (u32 i = 0; i < count; ++i) room += paths[i].len * 2 + 4;
    Scratch scratch;
    char* text = static_cast<char*>(arena_push(scratch.arena, room, 1));
    give_text(slot, Str(text, paths_as_text(paths, count, !g.model.chats[slot].claude && g.pwsh, text, room)));
}

void paste_other(u32 slot) {
    if (app::unattended()) return; // the clipboard is of who is at the machine
    Scratch scratch;
    Str* paths = nullptr;
    if (const u32 count = os::clipboard_files(scratch.arena, &paths)) give_paths(slot, paths, count);
    else paste_picture(slot);
}

// In the notes one prepares what a chat will read: a file is named there as the chat would find it, from the repository.
void note_paths(const char* folder, const Str* paths, u32 count, bool at_pointer) {
    usize at = 0;
    for (u32 i = 0; i < count; ++i) {
        char inside[600];
        char* const text = g.for_notes.text + at;
        const usize room = sizeof(g.for_notes.text) - at;
        at += path_inside(folder, paths[i], inside, sizeof(inside)) ? path_as_mention(inside, text, room) : paths_as_text(&paths[i], 1, false, text, room);
    }
    g.for_notes.text[at] = 0;
    format(g.for_notes.folder, sizeof(g.for_notes.folder), "%s", folder);
    g.for_notes.at_pointer = at_pointer;
    app::request_frame();
}

void paste_in_notes(const Repo& r) {
    if (app::unattended()) return; // the clipboard is of who is at the machine
    Scratch scratch;
    Str* paths = nullptr;
    if (const u32 count = os::clipboard_files(scratch.arena, &paths)) note_paths(r.folder, paths, count, false);
    else if (paste_picture(k_none)) format(g.for_notes.folder, sizeof(g.for_notes.folder), "%s", r.folder);
}

// A file of the tree, dragged on a chat or on the notes.
void file_let_go() {
    Repo* r = current_repo();
    if (!r) return;
    char text[600];
    if (g.onto == k_the_files) {
        explorer_let_go(r);
    } else if (g.onto == k_the_notes) {
        format(text, sizeof(text), "%s/%s", r->folder, g.file);
        const Str path = text;
        note_paths(r->folder, &path, 1, true);
    } else if (path_as_mention(g.file, text, sizeof(text))) {
        give_text(g.onto, g.model.chats[g.onto].claude ? text : text + 1); // (a shell has no use for the sign)
    }
}

// A folder is opened, wherever it falls. A file is for the notes or for the chat it falls on, or for the one in front.
void take_dropped(const Str* paths, u32 count) {
    Scratch scratch;
    Str* files = push_array<Str>(scratch.arena, count);
    u32 file_count = 0;
    for (u32 i = 0; i < count; ++i) {
        char path[1400];
        format(path, sizeof(path), "%s", paths[i]);
        if (os::path_kind(path) == os::PathKind::File) files[file_count++] = paths[i];
    }
    const Repo* r = g.model.all ? nullptr : current_repo();
    if (file_count && r && beside_on_notes(*r)) {
        note_paths(r->folder, files, file_count, true);
    } else if (file_count && r && r->count) {
        u32 slot = r->chats[r->current];
        for (u32 i = 0; i < r->count && !r->one; ++i) {
            if (g.model.chats[r->chats[i]].away.is) continue;
            ui::push_id(r->chats[i] + 1);
            if (gfx::rect_contains(ui::last_rect(ui::make_id("chat")), ui::input().mouse_x, ui::input().mouse_y)) slot = r->chats[i];
            ui::pop_id();
        }
        give_paths(slot, files, file_count);
    } else if (file_count) {
        ui::toast("Un file si lascia su una chat, o sullo Scratchpad");
    }
    for (u32 i = 0; i < count; ++i) {
        bool is_file = false;
        for (u32 f = 0; f < file_count; ++f) is_file = is_file || files[f].ptr == paths[i].ptr;
        if (!is_file) add_folder(paths[i]);
    }
}

void do_what_was_asked() {
    u32 repo = 0, place = 0;
    if (g.wake != k_none && find_place(g.wake, &repo, &place)) chat_wake(&g.model, repo, place);
    if (g.go_on != k_none && find_place(g.go_on, &repo, &place)) chat_go_on(&g.model, repo, place);
    if (g.begin_again != k_none && find_place(g.begin_again, &repo, &place)) chat_begin_again(&g.model, repo, place);
    g.begin_again = k_none;
    if (g.close != k_none && find_place(g.close, &repo, &place)) {
        chat_close(&g.model, repo, place);
        const Repo& r = g.model.repos[repo];
        if (repo == g.model.current && r.count) g.focus = r.chats[r.current];
    }
    if (g.go_away != k_none && find_place(g.go_away, &repo, &place)) {
        if (chat_go_away(&g.model, repo, place)) away_front(g.go_away);
        else say_no_more_windows();
        g.focus = g.go_away; // the keyboard goes with it
    }
    if (g.come_back != k_none && find_place(g.come_back, &repo, &place)) {
        chat_come_back(&g.model, repo, place);
        if (g.follow && repo != g.model.current) go_to_repo(repo);
        if (repo == g.model.current) g.focus = g.come_back;
    }
    g.follow = false;
    g.go_away = g.come_back = k_none;
    u32 other = 0;
    if (g.swap[0] != k_none && find_place(g.swap[0], &repo, &place) && find_place(g.swap[1], &repo, &other)) chats_swap(&g.model, &g.model.repos[repo], place, other);
    g.swap[0] = g.swap[1] = k_none;
    if (g.move_repo[0] != k_none) repo_move(&g.model, g.move_repo[0], g.move_repo[1]);
    g.move_repo[0] = g.move_repo[1] = k_none;
    if (g.close_repo != k_none) repo_close(&g.model, g.close_repo);
    g.wake = g.go_on = g.close = g.close_repo = g.begin_again = k_none;
    if (g.choose_folder) { // (it waits for the answer)
        g.choose_folder = false;
        char folder[600];
        if (app::choose_folder(folder, sizeof(folder), "Il repository da aprire")) add_folder(folder);
    }
    if (const app::DroppedFiles dropped = app::dropped_files(); dropped.count) take_dropped(dropped.paths, dropped.count);
    if (Str path; paste_ready(&place, &path)) {
        if (path.len && place == k_none) note_paths(g.for_notes.folder, &path, 1, false);
        else if (path.len) give_paths(place, &path, 1);
        else ui::toast("L'immagine non si salva", ui::TagKind::Warn);
    }
    const app::Arguments given = app::arguments();
    for (u32 i = 0; i < given.count; ++i) add_folder(given.items[i]);
    // Those of the last time start when they are looked at: not all of them at once, for nobody. And one that was open in another program
    // when one comes back to it, if there it has been closed meanwhile.
    const u32 in = g.model.all ? k_none : g.model.current;
    const bool comes_back = (ui::window_active() && !g.was_active) || in != g.was_in;
    g.was_active = ui::window_active();
    g.was_in = in;
    if (comes_back) chats_look_around();
    for (u32 of = 0; of < g.model.count; ++of) {
        const Repo& r = g.model.repos[of];
        const bool shown = of == in;
        for (u32 i = 0; i < r.count; ++i) {
            const Chat& chat = g.model.chats[r.chats[i]];
            if (!g.model.held && !chat.terminal && (!chat.problem || (chat.elsewhere && comes_back)) && !(chat.looked_for > 0) && (chat.away.is ? !chat.away.row : shown && (!r.one || i == r.current))) chat_wake(&g.model, of, i);
        }
    }
}

void text_larger(i32 by, bool of_files = false) { g.model.changed |= lettering_zoom(of_files ? &g.model.editor : &g.model.lettering, by); }

void commands() {
    Repo* r = current_repo();
    const bool room = r && !g.model.all && r->count < k_most_in_repo;
    const auto struck = [](const ui::Command& c) { return ui::shortcut(c.keys.key, c.keys.mods); };
    if (r && !g.model.all && !room && (struck(k_new_chat) || struck(k_new_shell) || struck(k_resume))) no_room(); // a key that does nothing says why
    if (ui::command(k_new_chat, {.enabled = room})) new_chat(true);
    if (ui::command(k_new_shell, {.enabled = room})) new_chat(false);
    if (ui::command(k_resume, {.enabled = room})) resume_ask(g.model, g.model.current);
    const bool waits = any_waits();
    if (!waits && struck(k_waiting)) ui::toast("Nessuna chat ti aspetta");
    if (ui::command(k_waiting, {.enabled = waits})) go_to_waiting(g.model.current, g.model.all || !r || !r->count ? 0 : r->current + 1);
    if (ui::command(k_first, {.enabled = from_orbit_there()})) from_orbit_ask(g.model);
    if (ui::command(k_open)) {
        g.choose_folder = true;
        app::request_frame();
    }
    InView view;
    if (r && !g.model.all) view = chats_in_view(g.model, *r);
    if (ui::command(k_one, {.enabled = view.count > 1, .checked = r && r->one}) && r) r->one = !r->one;
    if (ui::command(k_away, {.enabled = view.count > 0}) && r) go_away(r->chats[r->current]);
    if (ui::command(k_arrange, {.enabled = view.count > 1}) && r) arrange_next(&g.model, r, view.count);
    if (const Chat* const now = view.count ? &g.model.chats[r->chats[r->current]] : nullptr; ui::command(k_reading, {.enabled = now && now->claude && now->terminal, .checked = now && now->reads}) && r) turn_reading(r, r->current);
    if (ui::command(k_all, {.enabled = r != nullptr, .checked = g.model.all}) && r) turn_all();
    if (g.model.all) r = nullptr; // what follows is of a repository that is in view
    if (ui::command(k_run, {.enabled = r && r->runs}) && r) run_go(r);
    const bool in_git = r && r->files && files_in_git(r->files);
    if (r && r->files && !in_git && !files_reading(r->files) && (struck(k_git) || struck(k_search) || struck(k_commit))) ui::toast("Solo in un repository git");
    if (ui::command(k_beside, {.enabled = r != nullptr, .checked = r && r->beside && !r->git}) && r) turn_beside(r);
    if (ui::command(k_git, {.enabled = in_git, .checked = r && r->git}) && r) turn_git(r);
    const bool to_commit = in_git && files_news(r->files).count && window_room().width >= k_with_files;
    if (in_git && !to_commit && struck(k_commit)) ui::toast("Niente da committare");
    if (ui::command(k_commit, {.enabled = to_commit}) && r) {
        if (r->git && commit_has_keyboard()) {
            turn_git(r);
        } else {
            if (!r->git) turn_git(r);
            files_show_day(r->files, 0); // what was chosen in the history is not what there is to commit
            commit_write(*r);
        }
    }
    const bool to_search = r && r->files && window_room().width >= k_with_files; // among the files
    if (ui::command(k_search, {.enabled = in_git && to_search}) && r) {
        explorer_search(*r);
        repo_git(&g.model, r, false);
    }
    if (ui::command(k_search_name, {.enabled = to_search}) && r) {
        explorer_search_name();
        repo_git(&g.model, r, false);
    }
    if (r && repo_sheet(*r)) { // their keys are of the programs in the terminals, when one is there
        if (g.beside.in_notes && ui::command(k_send)) send_notes(r);
        if ((g.beside.in_notes || g.beside.in_file) && ui::command(k_save)) sheet_save(r->sheets, sheet_now(r->sheets));
        Sheet* sheet = sheet_now(r->sheets);
        const bool text = sheet->there && sheet->text.state == edit::DocState::Ready && !sheet->text.loading;
        const bool elsewhere = g.typing_in == k_none && !g.beside.in_notes && !g.beside.in_file; // in the tree, where it was opened: they are for the one in front
        const bool page = text && page_shown(*sheet);
        const bool site = is_site(*sheet); // there is no text of it here
        if (html_shown(*sheet) && (g.beside.in_file || elsewhere) && ui::command(k_again)) html_again();
        if (page_can(*sheet) && !site && (((g.beside.in_file || elsewhere) && ui::command(k_read, {.checked = page})) || g.beside.turn)) {
            page_turn(sheet, g.beside.turn ? g.beside.turn > 0 : !page);
            if (!gfx::image_is_drawing(sheet->path)) {
                g.model.changed |= g.model.as_text != sheet->writing;
                r->sheets->as_text = g.model.as_text = sheet->writing; // and so the next ones
            }
            if (!page_shown(*sheet) || g.beside.in_file) r->sheets->take_focus = true;
        }
        // Of every file, from here on. Those for people have their lines so already.
        const bool code = text && sheet->path[0] && !page_shown(*sheet) && !edit::habits_of(sheet->text.language).lists;
        if ((code && (g.beside.in_file || elsewhere) && ui::command(k_wrap, {.checked = g.model.wrap})) || g.beside.wrap) {
            r->sheets->wrap = g.model.wrap = !g.model.wrap;
            g.model.changed = true;
        }
        // A page is searched as it is read; what is changed is in the text.
        if (text && (((g.beside.in_notes || g.beside.in_file || elsewhere) && ui::command(k_find)) || g.beside.find)) {
            if (drawing_shown(*sheet)) page_turn(sheet, false); // there are no words in it
            find_open({&sheet->text, page_shown(*sheet) && !html_shown(*sheet) ? &sheet->page : nullptr, html_shown(*sheet)});
        }
        if (text && !site && (((g.beside.in_notes || g.beside.in_file || elsewhere) && ui::command(k_replace)) || g.beside.replace)) {
            page_turn(sheet, false);
            find_open({&sheet->text}, true);
        }
        if (text && !site && sheet->path[0] && (((g.beside.in_file || elsewhere) && ui::command(k_line)) || g.beside.line)) {
            page_turn(sheet, false);
            line_open(&sheet->text);
        }
        if (sheet->path[0] && (g.beside.in_file || elsewhere) && ui::command(k_close)) {
            repo_close_sheet(r, r->sheets->current);
            r->sheets->take_focus = true;
            sheet = sheet_now(r->sheets);
        }
        const bool in_file = text && !is_site(*sheet) && sheet->path[0] && (g.beside.in_file || elsewhere);
        const bool after = (in_file && ui::command(k_change_next)) || (text && g.beside.change > 0);
        const bool before = (in_file && ui::command(k_change_before)) || (text && g.beside.change < 0);
        if ((after || before) && (drawing_shown(*sheet) || html_shown(*sheet))) page_turn(sheet, false); // the lines that have changed are in its text
        if (after) sheet_next_change(sheet, true);
        if (before) sheet_next_change(sheet, false);
        if (text && find_is_open() && (g.beside.in_notes || g.beside.in_file || elsewhere)) {
            if (ui::shortcut(Key::F3)) find_step(1);
            if (ui::shortcut(Key::F3, Mod_Shift)) find_step(-1);
        }
    }
    if (r) {
        if (ui::command(k_to_left)) go_beside(r, -1, 0);
        if (ui::command(k_to_right)) go_beside(r, 1, 0);
    }
    if (r && r->count) {
        if (const u32 now = r->chats[r->current]; ui::command(k_rename, {.enabled = g.typing_in == now})) rename(now);
        const bool writing = g.beside.in_notes || g.beside.in_file; // (there they are of who writes)
        if (!writing && ui::command(k_to_above)) go_beside(r, 0, -1);
        if (!writing && ui::command(k_to_below)) go_beside(r, 0, 1);
    }
    const bool in_text = g.beside.in_notes || g.beside.in_file;
    if (ui::command(k_settings)) settings_ask(SettingsPage::Text, in_text);
    if (const bool quiet = notices_quiet(g.model.notices, time_now()); ui::command(k_quiet, {.checked = quiet})) {
        g.model.notices.quiet_until = quiet ? 0 : k_quiet_always;
        g.model.changed = true;
    }
    if (in_text || (r && r->count)) {
        if (ui::shortcut(Key::Plus, Mod_Ctrl)) text_larger(1, in_text);
        if (ui::shortcut(Key::Minus, Mod_Ctrl)) text_larger(-1, in_text);
        if (ui::shortcut(Key::Num0, Mod_Ctrl)) text_larger(0, in_text);
    }
    const u32 count = g.model.count;
    for (u32 i = 0; i < min_of(count, 9u); ++i)
        if (ui::shortcut(static_cast<Key>(static_cast<u8>(Key::Num1) + i), Mod_Ctrl)) go_to_repo(i);
    if (ui::command(k_next, {.enabled = count > 1})) go_to_repo((g.model.current + 1) % count);
    if (ui::command(k_previous, {.enabled = count > 1})) go_to_repo((g.model.current + count - 1) % count);
}

// ---- the room there is ----

// The size of the window, in units. What is drawn depends on it (whether there is an explorer, how the chats are arranged),
// and it is asked of the window: from the last frame it would be late by one, and a terminal would be told two sizes.
// `room`: what its name may take, 0: its color only. `in_words`: that a chat waits, else only how many do.
void repo_tab(u32 index, f32 room, bool in_words) {
    const ui::Theme& t = ui::theme();
    const Repo& r = g.model.repos[index];
    const bool chosen = index == g.model.current && !g.model.all;
    u32 waiting = 0, working = 0;
    for (u32 i = 0; i < r.count; ++i) {
        const Chat& chat = g.model.chats[r.chats[i]];
        waiting += chat_waits(chat) ? 1 : 0;
        working += chat_works(chat) ? 1 : 0;
    }
    ui::push_id(index + 1);
    const u64 id = ui::make_id("repo");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::Style tab;
    tab.dir = ui::Dir::Row;
    tab.h = ui::grow();
    tab.pad = ui::pad(14, 0);
    tab.gap = 8;
    tab.cross = ui::Align::Baseline;
    tab.bg = chosen ? t.well : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    tab.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    if (s.pressed) take(State::Moves::Repo, index);
    if (would_take(State::Moves::Repo, index, s.rect)) tab.bg = gfx::mix(t.surface, ui::group_color(r.color), 0.25f);
    ui::begin(tab, id, "repo_tab");
    ui::access_describe(AccessRole::TabItem, r.name, waiting ? "ti aspetta" : working ? "lavora" : "", chosen ? Access_Selected : 0);
    const ui::Color color = ui::group_color(r.color);
    if (chosen) { // the cut mark that in every list of Celere says "this one", in the color of the repository
        ui::Color* ink = static_cast<ui::Color*>(ui::frame_alloc(sizeof(ui::Color), alignof(ui::Color)));
        *ink = color;
        ui::Style mark;
        mark.floating = true;
        mark.w = ui::px(46);
        mark.h = ui::px(3);
        ui::canvas(mark, [](void* user, gfx::DrawList* list, ui::Rect at) {
            const f32 lean = gfx::rect_h(at) * ui::k_slant;
            gfx::draw_rect(list, ui::Rect{at.x0, at.y0, at.x1 - lean * 2, at.y1}, *static_cast<const ui::Color*>(user));
            gfx::draw_skew(list, ui::Rect{at.x1 - lean * 3, at.y0, at.x1 - lean, at.y1}, lean, *static_cast<const ui::Color*>(user));
        }, ink, 0, "chosen");
    }
    ui::icon(ui::Icon::Folder, color);
    ui::TextStyle name;
    name.color = is_moving(State::Moves::Repo, index) ? t.text_disabled : chosen ? t.text : t.text_muted;
    name.ellipsis = true;
    if (room > 0) {
        ui::Style words;
        words.w = ui::px(room);
        ui::begin(words, 0, "name");
        ui::text(r.name, name);
        ui::end();
    }
    if (waiting) waiting_plate(waiting, in_words);
    else if (working) working_sign(ui::group_color(r.color));
    ui::end();
    ui::tooltip(r.folder);
    if (ui::begin_context_menu("menu")) {
        if (ui::menu_item(ui::Icon::Folder, "Mostra la &cartella")) app::show_outside(r.folder);
        if (g.model.count > 1) {
            if (ui::menu_item(ui::Icon::ArrowLeft, "Sposta &indietro", {}, {.enabled = index > 0})) move_repo(index, index - 1);
            if (ui::menu_item(ui::Icon::ArrowRight, "Sposta &avanti", {}, {.enabled = index + 1 < g.model.count})) move_repo(index, index + 1);
        }
        ui::menu_separator();
        if (ui::menu_item(ui::Icon::Close, "&Togli da Orbit")) {
            if (r.count || (r.runs && runs_going(*r.runs))) ask(State::Ask::CloseRepo, index);
            else {
                g.close_repo = index;
                app::request_frame();
            }
        }
        ui::end_menu();
    }
    ui::pop_id();
    if (s.clicked || f.activated) go_to_repo(index);
    ui::divider();
}

// Before the repositories: the chats of all of them.
void all_tab(bool in_words) {
    const ui::Theme& t = ui::theme();
    const bool chosen = g.model.all;
    const u64 id = ui::make_id("all_tab");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    if (!in_words) ui::tooltip(with_keys("Tutte le chat", k_all));
    ui::Style tab;
    tab.dir = ui::Dir::Row;
    tab.h = ui::grow();
    tab.pad = ui::pad(14, 0);
    tab.gap = 8;
    tab.cross = ui::Align::Baseline;
    tab.bg = chosen ? t.well : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    tab.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(tab, id, "all_tab");
    ui::access_describe(AccessRole::TabItem, "Tutte le chat", {}, chosen ? Access_Selected : 0);
    ui::icon(ui::Icon::List, chosen ? t.text : t.text_muted);
    ui::TextStyle name;
    name.color = chosen ? t.text : t.text_muted;
    if (in_words) ui::text("Tutte le chat", name);
    ui::end();
    ui::divider();
    if (s.clicked || f.activated) turn_all();
}

AtWork at_work();

void top_bar() {
    const ui::Theme& t = ui::theme();
    ui::Style bar;
    bar.dir = ui::Dir::Row;
    bar.w = ui::grow();
    bar.h = ui::px(k_bar);
    bar.cross = ui::Align::Baseline;
    bar.bg = t.surface;
    bar.title_bar = true;
    ui::begin(bar, 0, "top_bar");
    ui::Style sign;
    sign.pad = ui::Edges{12, 0, 12, 0};
    ui::begin(sign, 0, "sign");
    orbit_sign(14, t.text_muted);
    ui::end();
    ui::divider();
    // Where there is little room the names of the repositories come first: the menu has the rest too. (What each may come to take
    // is counted, not what it takes now: a button must not go away because a chat has begun to work.)
    f32 wants[k_most_repos] = {}, names = 0;
    const f32 width = window_room().width;
    Repo* const front_repo = g.model.all ? nullptr : current_repo();
    f32 room = width - 320 - quiet_sign_width(g.model.notices) - updating_button_width() - (front_repo ? run_button_width(*front_repo, false) : 0), wanted = 0; // all the rest of the bar, at its shortest
    for (u32 i = 0; i < g.model.count; ++i) {
        const Repo& r = g.model.repos[i];
        bool news = false;
        for (u32 c = 0; c < r.count; ++c) news = news || chat_waits(g.model.chats[r.chats[c]]) || chat_works(g.model.chats[r.chats[c]]);
        wants[i] = std::ceil(ui::measure_text(r.name).width / ui::scale());
        names += wants[i] + 115;
        wanted += wants[i] + 8;
        room -= news ? 78.0f : 53.0f;
    }
    const f32 run_name = front_repo ? run_button_width(*front_repo, true) - run_button_width(*front_repo, false) : 0;
    const bool run_named = room >= wanted + run_name;
    if (run_named) room -= run_name;
    // The names share the room there is: the longest are cut first, that in front is whole. Where not even the first letters are
    // left there are none, but for that one: the colors say which is which.
    const int front = g.model.all ? -1 : static_cast<int>(g.model.current);
    const ui::TabsFit fit = ui::tabs_fit(wants, static_cast<int>(g.model.count), front, room, 22, 0, 0);
    const bool named = fit.shown == static_cast<int>(g.model.count);
    if (!named) room += 8.0f * static_cast<f32>(g.model.count - 1); // (what is between a folder and its name)
    if (g.model.count) all_tab(width >= 430.0f + names);
    for (u32 i = 0; i < g.model.count; ++i) {
        const f32 most = static_cast<int>(i) == front ? (room < 24 ? 0 : room) : named ? fit.each : 0;
        repo_tab(i, min_of(wants[i], most), width >= 330.0f + names);
    }
    ui::Style gap;
    gap.w = ui::px(6);
    ui::box(gap);
    if (g.model.count) ui::icon_button(ui::Icon::Add, k_open);
    ui::spacer();
    if (quiet_sign(&g.model.notices)) g.model.changed = true;
    updating_button(at_work());
    if (front_repo) run_button(&g.model, front_repo, run_named);
    if (g.model.count) {
        if (ui::begin_menu("A&ltro")) {
            ui::menu_item(k_new_chat);
            ui::menu_item(k_new_shell);
            ui::menu_item(k_resume);
            ui::menu_item(k_beside);
            ui::menu_item(k_reading);
            ui::menu_item(k_git);
            ui::menu_item(k_commit);
            ui::menu_item(k_run);
            ui::menu_item(k_search_name);
            ui::menu_item(k_search);
            ui::menu_item(k_arrange);
            ui::menu_item(k_one);
            ui::menu_item(k_away);
            ui::menu_item(k_settings);
            ui::menu_item(k_quiet);
            ui::menu_separator();
            ui::menu_item(k_all);
            ui::menu_item(k_waiting);
            ui::menu_item(k_open);
            if (from_orbit_there()) ui::menu_item(k_first);
            ui::menu_item(k_next);
            ui::menu_item(k_previous);
            ui::end_menu();
        }
    }
    ui::box(gap);
    app::window_buttons();
    ui::end();
    ui::separator();
}

// ---- the chats -----------------------------------------------------------------------------------------

void chat_state(const Chat& chat, bool in_words, ui::Color color) {
    if (chat.ended) ui::text(chat.claude ? "finita" : "finito", ui::status_style());
    else if (chat_waits(chat)) waiting_plate(1);
    else if (chat_works(chat)) {
        working_sign(color);
        if (in_words && !chat_busy(chat)) ui::text("lavora", ui::status_style());
    }
}

// In the room that is left in its head: what it is at, when that lasts. False: nothing does.
bool chat_at_work(const Chat& chat, bool in_tabs) {
    u32 others = 0;
    const Running* const busy = chat_waits(chat) ? nullptr : chat_busy(chat, &others);
    if (!busy) return false;
    char time[40];
    time_for(busy->since, time);
    ui::Style rest;
    rest.dir = ui::Dir::Row;
    rest.w = ui::grow();
    rest.pad = ui::Edges{in_tabs ? k_chat_pad : 0.0f, 0, 0, 0};
    rest.gap = 7;
    rest.cross = ui::Align::Baseline;
    const u64 id = ui::make_id("at_work");
    ui::interact(id);
    ui::tooltip(busy->what);
    ui::begin(rest, id, "at_work");
    ui::TextStyle words = ui::status_style();
    words.color = ui::theme().text;
    words.ellipsis = true;
    ui::text(busy->what, words);
    if (chat_tells(chat) && chat.tells.progress >= 0) ui::textf(ui::status_style(), "%d%%", chat.tells.progress);
    ui::text(ui::frame_str(time), ui::status_style());
    if (others) ui::textf(ui::status_style(), "+%u", others);
    ui::end();
    return true;
}

void close_chat(u32 slot) {
    const Chat& chat = g.model.chats[slot];
    if (chat.claude ? chat_works(chat) : chat_runs(chat, g.running, sizeof(g.running))) {
        ask(State::Ask::CloseChat, slot);
        return;
    }
    g.close = slot;
    app::request_frame();
}

// In the place of a name, while it is being written. False: it is not this one's.
bool name_field(u32 slot, bool whole) { // `whole`: all the room there is
    if (g.renaming != slot) return false;
    ui::Style place;
    place.w = whole ? ui::grow() : ui::px(240);
    ui::begin(place, 0, "name_field");
    const u64 id = ui::make_id("##name");
    if (g.rename_opens) ui::set_focus(id, true);
    Chat* chat = &g.model.chats[slot];
    if (ui::text_field("##name", g.new_name, sizeof(g.new_name), chat->name)) chat_rename(&g.model, chat, g.new_name);
    if (ui::field_ended() != Key::Unknown || (!g.rename_opens && ui::focus() != id)) {
        if (ui::field_ended() != Key::Unknown) g.focus = slot;
        g.renaming = k_none;
        app::request_frame();
    }
    g.rename_opens = false;
    ui::end();
    return true;
}

// Of the right button, on the name of a chat.
void chat_menu(Repo* r, u32 place, bool in_bar = false) {
    if (!ui::begin_context_menu("menu")) return;
    const u32 slot = r->chats[place];
    if (ui::menu_item(ui::Icon::Edit, "&Rinomina", g.model.chats[slot].claude ? Str("F2") : Str())) rename(slot, in_bar);
    if (r->count > 1) {
        if (ui::menu_item(ui::Icon::ArrowLeft, "Sposta &indietro", {}, {.enabled = place > 0}) && place > 0) swap(slot, r->chats[place - 1]);
        if (ui::menu_item(ui::Icon::ArrowRight, "Sposta &avanti", {}, {.enabled = place + 1 < r->count}) && place + 1 < r->count) swap(slot, r->chats[place + 1]);
    }
    if (const Talk* talk = chat_talk(g.model.chats[slot]); (!talk || !talk->chooses) && chat_question(g.model.chats[slot]).len)
        if (ui::menu_item(ui::Icon::Check, "&Non serve rispondere")) chat_question_heard(&g.model, &g.model.chats[slot]);
    if (chat_cut(g.model.chats[slot])) {
        if (ui::menu_item(ui::Icon::Refresh, "&Resume")) go_on(slot);
        if (ui::menu_item(ui::Icon::Check, "&Non serve riprendere")) chat_question_heard(&g.model, &g.model.chats[slot]);
    }
    if (g.model.chats[slot].away.is) {
        if (ui::menu_item(ui::Icon::Dock, "&Dock")) come_back(slot);
    } else if (ui::menu_item(k_away.icon, "In una &finestra sua", place == r->current ? ui::keys_text(k_away.keys) : Str())) {
        go_away(slot);
    }
    ui::menu_separator();
    if (ui::menu_item(ui::Icon::Close, "&Chiudi")) close_chat(slot);
    ui::end_menu();
}

// The names of all of them: whole if there is room, or that in front at least. `alone`: one is shown at a time, and what it is
// at is said here only.
// How much of `width` is left.
f32 chat_tabs(Repo* r, f32 width, bool alone) {
    const ui::Theme& t = ui::theme();
    const f32 k = ui::scale(), least = min_of(48.0f, std::floor(width / static_cast<f32>(r->count))); // they are six at most: all are there
    const bool in_field = alone || g.rename_in_bar;
    f32 wants[k_most_in_repo] = {};
    bool in_words = alone; // "ti aspetta": where there is no room for all of them the names come first, and a mark says it
    for (f32 all = width + 1; all > width;) {
        all = 0;
        for (u32 i = 0; i < r->count; ++i) {
            const Chat& chat = g.model.chats[r->chats[i]];
            const f32 beside = chat.ended ? 8 + ui::measure_text("finita", ui::status_style()).width / k : chat_waits(chat) ? (in_words ? 70.0f : 15.0f) : chat_works(chat) ? 24.0f : 0.0f;
            const f32 sign = (chat.away.is ? 24.0f : 0.0f) + (chat.claude ? 0.0f : 22.0f);
            wants[i] = std::ceil(clamp(ui::measure_text(chat_name(chat)).width / k, in_field && g.renaming == r->chats[i] ? 200.0f : 30.0f, 260.0f) + beside + sign) + k_chat_pad * 2 + 1;
            all += wants[i];
        }
        if (!in_words) break;
        in_words = all <= width;
    }
    const f32 whole = wants[r->current];
    wants[r->current] = min_of(whole, width - least * static_cast<f32>(r->count - 1));
    const ui::TabsFit fit = ui::tabs_fit(wants, static_cast<int>(r->count), static_cast<int>(r->current), width, least, 0, 0);
    f32 left = width;
    for (u32 i = 0; i < r->count; ++i) {
        const Chat& chat = g.model.chats[r->chats[i]];
        const bool in_front = i == r->current && !chat.away.is;
        const f32 room = i == r->current ? fit.front : min_of(wants[i], fit.each);
        left -= room;
        ui::push_id(r->chats[i] + 1);
        const u64 id = ui::make_id("tab");
        const ui::Signal s = ui::interact(id);
        const ui::Focus f = ui::focusable(id);
        ui::Style tab;
        tab.dir = ui::Dir::Row;
        tab.w = ui::px(room);
        tab.h = ui::grow();
        tab.clip = true;
        tab.pad = ui::pad(k_chat_pad, 0);
        tab.gap = 8;
        tab.cross = ui::Align::Baseline;
        tab.bg = in_front ? t.well : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
        tab.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
        if (s.pressed) take(State::Moves::Chat, r->chats[i]);
        if (would_take(State::Moves::Chat, r->chats[i], s.rect)) tab.bg = gfx::mix(t.surface, ui::group_color(r->color), 0.25f);
        ui::begin(tab, id, "chat_tab");
        char said[300]; // its marks are drawings: here they are in words
        const char* const state = chat.ended ? (chat.claude ? ", finita" : ", finito") : chat_waits(chat) ? ", ti aspetta" : chat_works(chat) ? ", lavora" : "";
        format(said, sizeof(said), "%s%s%s", chat_name(chat), state, chat.away.is ? ", in una finestra sua" : "");
        ui::access_describe(AccessRole::TabItem, ui::frame_str(said), {}, in_front ? Access_Selected : 0);
        ui::TextStyle name;
        name.ellipsis = true;
        name.color = is_moving(State::Moves::Chat, r->chats[i]) ? t.text_disabled : in_front ? t.text : t.text_muted;
        if (chat.away.is) {
            ui::Style sign; // under the pointer it is the way back
            sign.w = ui::px(16);
            sign.h = ui::px(18);
            sign.main = sign.cross = ui::Align::Center;
            const u64 dock = ui::make_id("dock");
            const ui::Signal back = ui::interact(dock);
            ui::begin(sign, dock, "dock");
            ui::access_describe(AccessRole::Button, "Dock");
            ui::icon(s.hovered || back.hovered ? ui::Icon::Dock : k_away.icon, back.hovered ? t.text : t.text_muted, back.hovered ? 15.0f : 13.0f);
            ui::end();
            ui::tooltip("Riportala qui");
            if (back.clicked) come_back(r->chats[i]);
        }
        if (!chat.claude) shell_sign();
        if (!in_field || !name_field(r->chats[i], true)) ui::text(chat_name(chat), name);
        const bool cut = room < (i == r->current ? whole : wants[i]);
        if (chat_waits(chat) && !in_words) {
            ui::Style mark;
            mark.w = mark.h = ui::px(7);
            mark.bg = t.accent;
            ui::box(mark, 0, "waiting");
        } else {
            chat_state(chat, false, ui::group_color(r->color));
        }
        ui::end();
        if (cut) ui::tooltip(chat_name(chat));
        chat_menu(r, i, true);
        ui::pop_id();
        if (s.clicked && !g.far && clicked_twice(id)) rename(r->chats[i], true);
        else if (s.clicked || f.activated) go_to_chat(r, i);
    }
    return left;
}

// "src/main.cpp:41" is a file if there is one: from the folder a chat or a terminal is in, or from that of the repository.
bool file_of(const Repo& r, const Chat* chat, Str word, char (&path)[1400]) {
    for (u32 numbers = 0; numbers < 2; ++numbers) { // the line, and the column
        usize at = word.len;
        while (at && word.ptr[at - 1] >= '0' && word.ptr[at - 1] <= '9') --at;
        if (at > 1 && at < word.len && word.ptr[at - 1] == ':') word.len = at - 1;
    }
    const bool whole = (word.len > 1 && word.ptr[1] == ':') || (word.len && (word.ptr[0] == '/' || word.ptr[0] == '\\'));
    if (whole && word.ptr[1] != ':') return false; // of another system, or on another computer: not asked at every move of the mouse
    const char* const from = chat ? chat_folder(r, *chat) : r.folder;
    format(path, sizeof(path), "%s%s%.*s", whole ? "" : from, whole ? "" : "/", static_cast<int>(word.len), word.ptr);
    if (app::option("--scene")) return r.files && files_change(r.files, word); // (an invented folder is on no disk)
    if (os::path_kind(path) == os::PathKind::File) return true;
    return !whole && from != r.folder && file_of(r, nullptr, word, path);
}

bool begins_with(Str text, Str with) { return text.len >= with.len && str_eq(Str(text.ptr, with.len), with); }

i32 line_of(Str word) { // "src/main.cpp:41:7" is of line 40, from 0; -1: it does not say
    usize at = 0;
    while (at < word.len && !(word.ptr[at] == ':' && at + 1 < word.len && word.ptr[at + 1] >= '0' && word.ptr[at + 1] <= '9')) ++at;
    i64 line = 0;
    if (at < word.len) parse_i64(Str(word.ptr + at + 1, word.len - at - 1), &line);
    return line > 0 && line < 0x7FFFFFFF ? static_cast<i32>(line - 1) : -1;
}

// What a program wrote, opened only if it is an address. (A file of another folder is shown in the Explorer of Windows, and never
// opened: opening a program starts it.)
void open_address(Str what) {
    if (begins_with(what, "https://") || begins_with(what, "http://") || begins_with(what, "mailto:")) app::open_outside(what);
}

void open_link(Repo* repo, const Chat* chat, const ui::TerminalSignal& signal) {
    const Repo& r = *repo;
    char path[1400], inside[600], site[520];
    if (signal.is_file && file_of(r, chat, signal.link, path) && r.files && path_inside(r.folder, path, inside, sizeof(inside))) {
        to_first_window(repo);
        files_reveal(r.files, inside);
        repo_show_file(&g.model, repo, inside, line_of(signal.link), false);
        return;
    }
    if (!signal.is_file) {
        if (site_here(signal.link, site, sizeof(site))) { // that is being made: beside who makes it
            to_first_window(repo);
            return repo_show_site(&g.model, repo, site);
        }
        open_address(signal.link);
    }
    if (signal.is_file && file_of(r, chat, signal.link, path)) app::show_outside(path);
}

// A page of the disk, where the user reads those of the web: only from the menu of that page.
void open_in_browser(const char* file) {
    if (html_is(file) || site_is(file)) app::open_outside(file);
}

// The same, for one of a page: a file is opened beside it, a folder is found in the tree.
void open_page_link(Repo* r, Str link) {
    LinkPath to;
    char site[520];
    if (site_here(link, site, sizeof(site))) return sheet_open_site(r->sheets, site);
    if (!link_path(sheet_now(r->sheets)->path, link, &to)) {
        if (std::memchr(link.ptr, ':', link.len)) return open_address(link);
        return ui::toast("\xC3\x88 fuori da questo repository");
    }
    char whole[1200];
    const auto kind = [&] {
        format(whole, sizeof(whole), "%s/%s", r->folder, to.path);
        return os::path_kind(whole);
    };
    const os::PathKind is = kind();
    if (is == os::PathKind::File) {
        if (r->files) files_reveal(r->files, to.path);
        sheet_open_heading(r->sheets, to.path, to.line, to.heading);
    } else if (is == os::PathKind::Folder) {
        if (r->files) files_reveal(r->files, to.path);
    } else {
        char said[700];
        format(said, sizeof(said), "Non c'\xC3\xA8 \xC2\xAB%s\xC2\xBB", to.path);
        ui::toast(said);
    }
}

// The commands given to a shell, of which something is still there to be read.
enum class Commands : u8 { None, Some, OneFailed };
Commands commands_of(term::Terminal* t) {
    const term::Screen* const s = term::terminal_lock(t);
    const u32 count = term::screen_command_count(s);
    Commands are = count ? Commands::Some : Commands::None;
    for (u32 i = count; i-- && are != Commands::OneFailed;) {
        const term::ShellCommand c = term::screen_command(s, i);
        if (c.has_code && c.code) are = Commands::OneFailed;
    }
    term::terminal_unlock(t);
    return are;
}

// Over the last line of a terminal, on the right: what there is to do about it. Then ui::end().
void begin_plate(const char* kind) {
    const ui::Theme& t = ui::theme();
    ui::Style plate;
    plate.floating = true;
    plate.anchor_x = plate.pivot_x = plate.anchor_y = plate.pivot_y = 1;
    plate.offset_x = -18;
    plate.offset_y = -10;
    plate.bg = t.popup;
    plate.border = 1;
    plate.border_color = t.popup_border;
    plate.pad = ui::pad(1, 1);
    plate.dir = ui::Dir::Row;
    plate.cross = ui::Align::Center;
    ui::begin(plate, 0, kind);
}

bool plate_button(const char* kind, ui::Icon icon, Str words, Str keys) {
    begin_plate(kind);
    const bool clicked = ui::button(icon, words, ui::ButtonKind::Ghost);
    ui::tooltip(keys);
    ui::end();
    return clicked;
}

// One has gone up to read: the way back and, in a shell, from one command to another.
void to_the_end(u32 slot) {
    Chat& chat = g.model.chats[slot];
    const Commands given = chat.claude ? Commands::None : commands_of(chat.terminal);
    begin_plate("to_the_end");
    bool goes = false;
    const auto step = [&](ui::Icon icon, const char* id, Str words, ui::CommandStep to) {
        if (ui::icon_button(icon, id)) {
            ui::terminal_show_command(chat.terminal, &chat.view, to);
            goes = true;
        }
        ui::tooltip(words);
    };
    if (given != Commands::None) {
        step(ui::Icon::ArrowUp, "command_before", "Comando prima (Ctrl Maiusc Su)", ui::CommandStep::Before);
        step(ui::Icon::ArrowDown, "command_after", "Comando dopo (Ctrl Maiusc Gi\xC3\xB9)", ui::CommandStep::After);
        if (given == Commands::OneFailed) step(ui::Icon::Error, "command_failed", "L'ultimo andato male", ui::CommandStep::Failed);
    }
    if (given == Commands::None ? ui::button(ui::Icon::ArrowDown, "In fondo", ui::ButtonKind::Ghost) : ui::button("In fondo", ui::ButtonKind::Ghost)) {
        ui::terminal_show_end(&chat.view);
        goes = true;
    }
    ui::tooltip("Ctrl Maiusc Fine");
    ui::end();
    if (!goes) return;
    g.focus = slot;
    app::request_frame();
}

void wake(u32 slot) {
    g.wake = slot;
    g.focus = slot;
    app::request_frame();
}

// The cursor of what is written from here on is that of this repository.
void cursor_for(const Repo* r) { ui::set_caret_look(caret_of(g.model.cursor, r ? ui::group_color(r->color) : ui::theme().accent)); }

ui::TerminalDesc terminal_look(Repo* r, const Chat* chat = nullptr) {
    ui::TerminalDesc look;
    ui::CaretLook* const caret = static_cast<ui::CaretLook*>(ui::frame_alloc(sizeof(ui::CaretLook), alignof(ui::CaretLook)));
    *caret = caret_of(g.model.cursor, ui::group_color(r->color));
    look.caret = caret;
    look.font = lettering_font(g.model.lettering);
    look.size = static_cast<f32>(g.model.lettering.size);
    look.line_height = 1.33f;
    look.pad = k_chat_pad;
    look.cursor = term::CursorShape::Bar;
    look.copy_on_select = true; // and the right button pastes
    look.pastes_other = true;
    look.kept = commands_kept(true, &look.kept_count);
    struct Where {
        const Repo* repo;
        const Chat* chat;
    };
    Where* const where = static_cast<Where*>(ui::frame_alloc(sizeof(Where), alignof(Where)));
    *where = {r, chat};
    look.user = where;
    look.is_file = [](void* user, Str word) {
        char path[1400];
        const Where& from = *static_cast<const Where*>(user);
        return file_of(*from.repo, from.chat, word, path);
    };
    return look;
}

void chat_terminal(Repo* r, u32 place) {
    const u32 slot = r->chats[place];
    Chat& chat = g.model.chats[slot];
    ui::TerminalDesc look = terminal_look(r, &chat);
    if (!chat.claude) look.kept = commands_kept(false, &look.kept_count);
    look.name = ui::frame_str(chat_name(chat));
    if (!chat.claude) {
        look.ask_before_lines = true;
        look.ctrl_v_pastes = !g.pwsh; // PowerShell pastes better than anybody can do for it
        if (g.pwsh) look.shift_enter = ui::k_shift_enter_as_a_key;
        look.commands = true;
        look.running = ui::group_color(r->color); // amber is for who waits
    }
    const u64 id = ui::make_id("##terminal");
    if (g.focus == slot) {
        ui::set_focus(id);
        g.focus = k_none;
    }
    const ui::Input& in = ui::input();
    if ((in.mods & Mod_Ctrl) && in.wheel != 0 && gfx::rect_contains(ui::last_rect(id), in.mouse_x, in.mouse_y)) {
        g.turned += in.wheel; // a touchpad gives it in pieces
        if (const i32 notches = static_cast<i32>(g.turned)) {
            text_larger(notches);
            g.turned -= static_cast<f32>(notches);
        }
    }
    const bool again = chat.ended && ui::focus() == id && ui::window_active() && ui::key_struck(Key::Enter);
    ui::Style place_of_it;
    place_of_it.w = place_of_it.h = ui::grow();
    ui::begin(place_of_it, 0, "with_plate");
    const ui::TerminalSignal signal = ui::terminal("##terminal", chat.terminal, &chat.view, look);
    if (!chat.view.following && !chat.view.alternate) to_the_end(slot);
    else if (chat.ended && plate_button("wake", ui::Icon::Refresh, chat.claude ? "Resume" : "Riapri", "Invio")) wake(slot);
    if (again) wake(slot);
    ui::end();
    if (signal.focused) g.typing_in = slot;
    if (signal.focused && ui::window_active()) {
        chat.unseen = false;
        if (r->current != place && !chat.away.is) {
            r->current = place;
            g.model.changed = true;
        }
    }
    if (signal.link.len) open_link(r, &chat, signal);
    if (signal.paste_asks) ask(State::Ask::Paste, slot);
    if (signal.paste_other) paste_other(slot);
}

// What the programs want in the clipboard, when they say it: also where the terminal is not on the screen (the chat is read, or is of another
// repository). Kept until one looks at it, it would take the place of what one has copied since.
void take_copied() {
    for (const Chat& chat : g.model.chats) {
        Scratch scratch;
        if (Str copied; chat.used && chat.terminal && term::terminal_take_copied(chat.terminal, scratch.arena, &copied)) ui::clipboard_set(copied);
    }
}

// The same chat, to be read: what is written there goes to the terminal, that is not in view.
void chat_reading(Repo* r, u32 place, f32 width) {
    const u32 slot = r->chats[place];
    Chat& chat = g.model.chats[slot];
    if (!chat.page) chat.page = reading_make();
    const char* path = nullptr;
    u32 grown = 0;
    if (!chat_conversation(chat, &path, &grown)) path = nullptr;
    reading_update(chat.page, path, grown);
    const u64 id = ui::make_id("reading_place");
    ui::Style all;
    all.w = all.h = ui::grow();
    ui::begin(all, id, "reading_place");
    const bool focus = g.focus == slot;
    if (focus) g.focus = k_none;
    const ReadingSignal signal = reading_page(chat.page, chat, *r, g.model.editor, width, gfx::rect_h(ui::last_rect(id)) / ui::scale(), focus);
    ui::end();
    const ui::Input& in = ui::input();
    const bool pressed = in.pressed[0] && gfx::rect_contains(ui::last_rect(id), in.mouse_x, in.mouse_y);
    if (signal.typing) g.typing_in = slot;
    if ((signal.typing || pressed) && ui::window_active()) {
        chat.unseen = false;
        if (r->current != place && !chat.away.is) {
            r->current = place;
            g.model.changed = true;
        }
    }
    if (signal.written) chat.page->draft_kept_at = ui::now() + k_draft_kept;
    if (const f64 at = chat.page->draft_kept_at; at > 0) {
        if (ui::now() >= at) {
            chat.page->draft_kept_at = 0;
            g.model.changed = true;
        } else {
            ui::request_frame_in(static_cast<f32>(at - ui::now()));
        }
    }
    if (signal.stop && chat.terminal && !chat.ended) {
        term::terminal_send(chat.terminal, "\x1b");
        g.focus = slot;
    }
    if (signal.send) {
        if (chat_say(&chat, chat.page->draft)) {
            reading_said(chat.page, chat_works(chat));
            g.model.changed = true;
        } else {
            say_starting(); // it stays written
        }
        g.focus = slot; // one goes on writing
    }
    if (signal.full) say_too_long();
    if (Scratch scratch; signal.pastes && !app::unattended() && !os::clipboard_get(scratch.arena).len) paste_other(slot); // a picture, or files: where they are
    if (signal.heard) chat_question_heard(&g.model, &chat);
    if (signal.go_on) go_on(slot);
    if (signal.wake) wake(slot);
    if (signal.terminal) turn_reading(r, place);
    if (signal.note.len) put_in_notes(r, signal.note);
    char inside[600], whole[1400];
    if (signal.file.len) {
        if (r->files && path_inside(r->folder, signal.file, inside, sizeof(inside))) to_first_window(r), repo_show_change(&g.model, r, inside);
        else app::show_outside(signal.file);
    }
    if (signal.link.len) {
        ui::TerminalSignal to;
        to.link = signal.link;
        to.is_file = file_of(*r, &g.model.chats[slot], signal.link, whole);
        open_link(r, &g.model.chats[slot], to);
    }
}

// What the user asked last, always in sight: in a long turn it has gone far up.
void asked_last(const Talk& talk) {
    const ui::Theme& t = ui::theme();
    ui::Style strip;
    strip.w = ui::grow();
    strip.h = ui::px(k_header);
    strip.pad = ui::pad(k_chat_pad, 0);
    strip.main = ui::Align::Center;
    strip.bg = gfx::mix(t.surface, t.control, 0.6f);
    const u64 id = ui::make_id("asked");
    ui::interact(id);
    ui::begin(strip, id, "asked");
    ui::TextStyle words;
    words.size = 13.5f;
    words.ellipsis = true;
    words.color_emoji = true;
    ui::text(talk.asked, words);
    ui::end();
    ui::tooltip(talk.asked);
}

// In the same place, when its turn ends with one: the question. It is answered below, in the terminal, whose size does not change.
void asks_now(Chat* chat, Str question) {
    const Talk* const talk = chat_talk(*chat); // none, for a question of the last time that is not read again yet
    const ui::Theme& t = ui::theme();
    ui::Style strip;
    strip.dir = ui::Dir::Row;
    strip.w = ui::grow();
    strip.h = ui::px(k_header);
    strip.pad = ui::Edges{k_chat_pad, 0, 3, 0};
    strip.gap = 8;
    strip.cross = ui::Align::Baseline;
    strip.bg = gfx::mix(t.surface, t.accent, 0.2f);
    const u64 id = ui::make_id("asks");
    ui::interact(id);
    ui::tooltip(question);
    ui::begin(strip, id, "asks");
    ui::TextStyle words;
    words.size = 13.5f;
    words.font = t.font_medium;
    words.ellipsis = true;
    words.color_emoji = true;
    ui::text(question, words);
    ui::spacer();
    if (!talk || !talk->chooses) { // (a choice that is open is answered, or cancelled, in the terminal)
        if (ui::icon_button(ui::Icon::Close, "heard")) chat_question_heard(&g.model, chat);
        ui::tooltip("Non serve rispondere");
    }
    ui::end();
}

// Another program has gone in the same conversation: what is written in one the other does not know.
void also_open(const Chat& chat) {
    const ui::Theme& t = ui::theme();
    ui::Style strip;
    strip.dir = ui::Dir::Row;
    strip.w = ui::grow();
    strip.h = ui::px(k_header);
    strip.pad = ui::Edges{k_chat_pad, 0, k_chat_pad, 0};
    strip.gap = 8;
    strip.cross = ui::Align::Center;
    strip.bg = t.control;
    ui::begin(strip, 0, "also_open");
    ui::icon(ui::Icon::Warning, removed_color(), 15);
    ui::TextStyle words;
    words.size = 13.5f;
    words.font = t.font_medium;
    ui::text(k_also, words);
    words.font = {};
    words.color = t.text_muted;
    words.ellipsis = true;
    ui::textf(words, "Chiudine una \xC2\xB7 processo %u", chat.also);
    ui::end();
}

// And there too, when it was stopped half way: with Orbit, or with the PC.
void cut_now(u32 slot) {
    Chat& chat = g.model.chats[slot];
    const Talk* const talk = chat_talk(chat);
    const ui::Theme& t = ui::theme();
    ui::Style strip;
    strip.dir = ui::Dir::Row;
    strip.w = ui::grow();
    strip.h = ui::px(k_header);
    strip.pad = ui::Edges{k_chat_pad, 0, 3, 0};
    strip.gap = 8;
    strip.cross = ui::Align::Baseline;
    strip.bg = gfx::mix(t.surface, t.accent, 0.2f);
    const u64 id = ui::make_id("cut");
    ui::interact(id);
    ui::tooltip(k_why_cut);
    ui::begin(strip, id, "cut");
    ui::TextStyle words;
    words.size = 13.5f;
    words.font = t.font_medium;
    ui::text(k_cut, words);
    ui::Style rest; // what it was at: the name of a chat does not always say it
    rest.w = ui::grow();
    rest.clip = true;
    ui::begin(rest, 0, "what_it_was_at");
    if (talk && talk->asked[0]) {
        words.font = {};
        words.color = t.text_muted;
        words.ellipsis = true;
        words.color_emoji = true;
        ui::text(talk->asked, words);
    }
    ui::end();
    if (chat.terminal) resume_button(slot); // (asleep, it is about to begin; or it waits for a word, and that is asked below)
    if (ui::icon_button(ui::Icon::Close, "heard")) chat_question_heard(&g.model, &chat);
    ui::tooltip("Non serve riprendere");
    ui::end();
}

// How much the chat has changed since it was asked: the lines are those git counts in its files. Nothing changed, no foot.
// (The branch is of the repository, and is in the explorer: under each chat it was the same thing again and again.)
void chat_footer(const Repo& r, const Chat& chat, const Talk* talk) {
    if (!chat.claude || !talk) return;
    const u32 count = r.files && files_in_git(r.files) ? talk->count : 0;
    if (!count && trials_say(talk->trials) == Works::Unsaid) return;
    u32 added = 0, removed = 0;
    for (u32 i = 0; i < count; ++i) {
        char inside[520];
        FileChange change;
        if (!path_inside(r.folder, talk->files[i].path, inside, sizeof(inside)) || !files_change_since(r.files, talk->since, inside, &change)) continue;
        added += change.added;
        removed += change.removed;
    }
    ui::separator();
    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.h = ui::px(27);
    foot.pad = ui::pad(k_chat_pad, 0);
    foot.gap = 7;
    foot.cross = ui::Align::Baseline;
    foot.bg = ui::theme().bg;
    ui::begin(foot, 0, "chat_footer");
    if (const u32 files = count + talk->others; count) {
        if (files == 1) ui::text("un file", ui::status_style());
        else ui::textf(ui::status_style(), "%u file", files);
        line_counts(added, removed);
    }
    ui::spacer();
    works_sign(talk->trials, true, true);
    ui::end();
}

// What can be done with one of them, at the end of its head: or of the bar, for the only one that is shown.
void chat_tools(Repo* r, u32 place, f32 width) {
    const u32 slot = r->chats[place];
    const Chat& chat = g.model.chats[slot];
    if (chat.claude && chat.terminal && (chat.reads || width >= 300)) { // (in less, the name has more need of the room: it is in the menu)
        if (ui::icon_button(chat.reads ? ui::Icon::Terminal : ui::Icon::Eye, "reads")) turn_reading(r, place);
        ui::tooltip(with_keys(chat.reads ? "Il terminal" : "Leggi la chat", k_reading));
    }
    if (!chat.terminal) {
        if (ui::icon_button(ui::Icon::Refresh, "wake")) wake(slot);
        ui::tooltip(chat.claude ? "Riprende la chat" : "Riapre il terminal");
    }
    if (width >= 360) {
        if (ui::icon_button(k_away.icon, "away")) go_away(slot);
        ui::tooltip(with_keys("In una finestra sua", k_away));
    }
    if (chats_in_view(g.model, *r).count > 1) {
        if (ui::icon_button(r->one ? ui::Icon::Grid : ui::Icon::Fit, "one")) {
            r->one = !r->one;
            r->current = place;
            g.focus = slot;
            app::request_frame();
        }
        ui::tooltip(r->one ? "Tutte affiancate (F11)" : "Solo questa (F11)");
    }
    if (ui::icon_button(ui::Icon::Close, "close")) close_chat(slot);
    ui::tooltip(chat.claude ? "Chiude la chat" : "Chiude il terminal");
}

bool one_alone(const Repo& r) { return r.one || chats_in_view(g.model, r).count == 1; } // its name is in the bar, and not over it again

// Over all of them: their names, another one, and how they stand.
void chats_bar(Repo* r, f32 width) {
    const bool alone = one_alone(*r), notes = !repo_middle(*r);
    ui::push_id(ui::make_id("chats_bar"));
    ui::Style bar;
    bar.dir = ui::Dir::Row;
    bar.w = ui::grow();
    bar.h = ui::px(k_header);
    bar.pad = ui::Edges{0, 0, 3, 0};
    bar.cross = ui::Align::Baseline;
    bar.bg = ui::theme().surface;
    ui::begin(bar, 0, "chats_bar");
    if (notes) {
        ui::Style pen;
        pen.pad = ui::pad(3, 0);
        ui::begin(pen, 0, "to_notes");
        ui::icon_button(ui::Icon::Edit, k_beside);
        ui::end();
        ui::divider();
    }
    f32 left = 0;
    if (r->count) left = chat_tabs(r, width - (notes ? 36.0f : 0.0f) - 62 - (alone ? 126.0f : 34.0f), alone);
    ui::Style gap;
    gap.w = ui::px(3);
    ui::box(gap);
    ui::icon_button(ui::Icon::Add, k_new_chat);
    ui::icon_button(ui::Icon::Terminal, k_new_shell);
    if (!alone || left <= 160 || chat_question(g.model.chats[r->chats[r->current]]).len || !chat_at_work(g.model.chats[r->chats[r->current]], true)) ui::spacer();
    if (alone) {
        ui::push_id(r->chats[r->current] + 1);
        chat_tools(r, r->current, width);
        ui::pop_id();
    } else if (const u32 count = chats_in_view(g.model, *r).count) {
        arrange_button(&g.model, r, count, arrangement_of(*r));
    }
    ui::end();
    ui::pop_id();
}

// What is under the head of a chat, wherever that is: what was asked or is asked, the chat itself, how much it has changed.
void chat_inside(Repo* r, u32 place, Room room, bool all_of_it) {
    const ui::Theme& t = ui::theme();
    const u32 slot = r->chats[place];
    Chat& chat = g.model.chats[slot];
    const Talk* talk = chat_talk(chat);
    const Str question = chat_question(chat);
    const bool reads = chat.reads && chat.claude && chat.terminal;
    if (chat.also && all_of_it) also_open(chat);
    if (reads) { // it has all of this in its own place
    } else if (chat_cut(chat) && all_of_it) cut_now(slot);
    else if (question.len && all_of_it) asks_now(&chat, question);
    else if (talk && talk->asked[0] && all_of_it) asked_last(*talk);

    if (reads) {
        chat_reading(r, place, room.width);
    } else if (chat.terminal) {
        chat_terminal(r, place);
    } else {
        ui::Style body;
        body.w = body.h = ui::grow();
        body.main = body.cross = ui::Align::Center;
        body.bg = t.well;
        body.gap = 14;
        ui::begin(body, 0, "asleep");
        ui::TextStyle words;
        words.color = t.text_muted;
        if (chat.lost || chat.elsewhere) words.color = t.text, words.size = t.title_size;
        const bool held = g.model.held && !chat.problem && !(chat.looked_for > 0);
        if (chat.looked_for > 0 && !chat.problem) { // it is about to start: nothing to read, unless it takes its time
            if (ui::now() - chat.looked_for > 0.5) ui::text("Un momento\xE2\x80\xA6", words);
        } else ui::text(chat.problem ? chat.problem : held ? "Orbit \xC3\xA8 caduto due volte di fila: le chat aspettano te" : "Riprende quando la guardi", words);
        if (held) {
            ui::Style row;
            row.dir = ui::Dir::Row;
            row.gap = 8;
            ui::begin(row, 0, "held");
            if (ui::button(ui::Icon::Refresh, "Resume")) wake(slot);
            if (ui::button("Tutte", ui::ButtonKind::Ghost)) {
                model_go_on(&g.model);
                g.focus = slot;
            }
            ui::end();
        }
        if (chat.elsewhere) {
            words.color = t.text_muted;
            words.size = 0;
            ui::textf(words, "Chiudila l\xC3\xAC, e qui riprende \xC2\xB7 processo %u", chat.elsewhere);
            if (ui::button(ui::Icon::Refresh, "Resume")) {
                wake(slot);
                g.insists = slot;
            }
        }
        if (chat.lost) {
            words.color = t.text_muted;
            words.size = 0;
            ui::text("Claude Code le tiene per un mese, di solito", words);
            ui::Style row;
            row.dir = ui::Dir::Row;
            row.gap = 8;
            ui::begin(row, 0, "lost");
            if (ui::button(ui::Icon::Add, "Ricomincia", ui::ButtonKind::Primary)) g.begin_again = slot;
            if (ui::button(ui::Icon::Refresh, "Riprova", ui::ButtonKind::Ghost)) wake(slot);
            ui::end();
        }
        ui::end();
    }
    if (all_of_it) chat_footer(*r, chat, talk);
}

// Of its border, while there is something to look at: that of the repository if it works, amber if it waits. Otherwise none.
ui::Color lit_edge(const Repo& r, const Chat& chat) { return chat_waits(chat) ? ui::theme().accent : chat_works(chat) ? ui::group_color(r.color) : ui::Color{}; }

void questions();

// A chat in a window of its own, all of it: its head is the title bar.
void away_page(u32 repo, u32 place, f32 width, f32 height) {
    const u32 typed_in = g.typing_in; // of the first window: it is not to hear of this one
    g.typing_in = k_none;
    const ui::Theme& t = ui::theme();
    Repo* const r = &g.model.repos[repo];
    cursor_for(r);
    const u32 slot = r->chats[place];
    Chat& chat = g.model.chats[slot];
    const app::WindowId window = app::window_current();
    if (const app::DroppedFiles dropped = app::dropped_files(); dropped.count) give_paths(slot, dropped.paths, dropped.count);
    ui::push_id(slot + 1);
    ui::Style all;
    all.w = all.h = ui::grow();
    all.bg = t.bg;
    ui::begin(all, ui::make_id("chat"), "chat");
    ui::Style line; // the color of its repository
    line.w = ui::grow();
    line.h = ui::px(2);
    line.bg = ui::group_color(r->color);
    ui::box(line, 0, "whose");
    ui::Style head;
    head.dir = ui::Dir::Row;
    head.w = ui::grow();
    head.h = ui::px(k_header);
    head.pad = ui::Edges{k_chat_pad, 0, 0, 0};
    head.gap = 8;
    head.cross = ui::Align::Center;
    head.bg = t.surface;
    head.title_bar = true;
    ui::begin(head, 0, "chat_header");
    if (width >= 480) {
        ui::TextStyle whose;
        whose.color = ui::group_color(r->color);
        ui::text(r->name, whose);
    }
    ui::TextStyle name;
    name.ellipsis = true;
    name.font = t.font_medium;
    name.size = 13.5f;
    if (!chat.claude) shell_sign();
    if (!name_field(slot, false)) ui::text(chat_name(chat), name);
    chat_state(chat, true, ui::group_color(r->color));
    if (chat_question(chat).len || !chat_at_work(chat, false)) ui::spacer();
    if (chat.claude && chat.terminal) {
        if (ui::icon_button(chat.reads ? ui::Icon::Terminal : ui::Icon::Eye, "reads")) turn_reading(r, place);
        ui::tooltip(with_keys(chat.reads ? "Il terminal" : "Leggi la chat", k_reading));
    }
    if (icon_tick(ui::Icon::Pin, "above", chat.away.above)) {
        chat.away.above = !chat.away.above;
        app::window_on_top(window, chat.away.above);
        g.model.changed = true;
    }
    ui::tooltip(chat.away.above ? "Resta davanti alle altre finestre: un clic lo toglie" : "Tienila davanti alle altre finestre");
    if (ui::icon_button(ui::Icon::Remove, "row")) {
        chat.away.row = true;
        g.model.changed = true;
        app::request_frame();
    }
    ui::tooltip("Riduci a una riga");
    if (width >= 420 ? ui::button(ui::Icon::Dock, "Dock", ui::ButtonKind::Ghost) : ui::icon_button(ui::Icon::Dock, "dock")) come_back(slot);
    ui::tooltip(with_keys("Riportala nella finestra di Orbit", k_away));
    if (ui::icon_button(ui::Icon::Close, "back")) come_back(slot);
    ui::tooltip("Chiudi la finestra: la chat torna in Orbit");
    ui::end();
    chat_inside(r, place, {width, height - k_header - 2}, height > k_with_words);
    if (const ui::Color lit = lit_edge(*r, chat); lit.a > 0) {
        ui::Style border;
        border.floating = true;
        border.w = border.h = ui::pct(100);
        border.border = 1.5f;
        border.border_color = lit;
        ui::box(border, 0, "lit_border");
    }
    ui::end();
    ui::pop_id();

    if (ui::command(k_reading, {.enabled = chat.claude && chat.terminal, .checked = chat.reads})) turn_reading(r, place);
    if (ui::command(k_rename)) rename(slot);
    if (ui::command(k_away)) come_back(slot);
    if (ui::command(k_waiting, {.enabled = any_waits()})) go_to_waiting(repo, place + 1);
    if (ui::shortcut(Key::Plus, Mod_Ctrl)) text_larger(1);
    if (ui::shortcut(Key::Minus, Mod_Ctrl)) text_larger(-1);
    if (ui::shortcut(Key::Num0, Mod_Ctrl)) text_larger(0);
    questions();
    g.typing_in = typed_in;
}

void show_chat(Repo* r, u32 place, Room room) {
    const bool all_of_it = room.height > k_with_words; // or only the terminal: what was asked, and the foot, would leave it too little
    const ui::Theme& t = ui::theme();
    const u32 slot = r->chats[place];
    Chat& chat = g.model.chats[slot];
    ui::push_id(slot + 1);
    const u64 id = ui::make_id("chat");
    ui::Style column;
    column.w = column.h = ui::grow();
    column.radius = k_corner;
    column.clip = true;
    ui::begin(column, id, "chat");

    const Talk* talk = chat_talk(chat);
    const Str question = chat_cut(chat) ? Str(k_cut) : chat_question(chat);
    if (!one_alone(*r)) {
        ui::Style head;
        head.dir = ui::Dir::Row;
        head.w = ui::grow();
        head.h = ui::px(k_header);
        head.pad = ui::Edges{k_chat_pad, 0, 3, 0};
        head.gap = 8;
        head.cross = ui::Align::Baseline;
        head.bg = t.surface;
        const u64 grip = ui::make_id("header"); // it is taken by its name, and put on another
        const ui::Signal taken = ui::interact(grip);
        if (taken.pressed) take(State::Moves::Chat, slot);
        chat_menu(r, place); // (it follows the widget just before: here, not after the buttons)
        ui::begin(head, grip, "chat_header");
        ui::TextStyle name;
        name.ellipsis = true;
        name.font = t.font_medium;
        name.size = 13.5f;
        name.color = place == r->current ? t.text : t.text_muted;
        if (!chat.claude) shell_sign();
        if (g.rename_in_bar || !name_field(slot, false)) ui::text(chat_name(chat), name);
        chat_state(chat, true, ui::group_color(r->color));
        if (!question.len && chat_at_work(chat, false)) {
            // (said)
        } else if (all_of_it || room.width < 440 || (!question.len && !(talk && talk->asked[0]))) {
            ui::spacer();
        } else { // no room for a line of its own: here, where there is some
            ui::Style rest;
            rest.w = ui::grow();
            rest.pad = ui::pad(4, 0);
            ui::begin(rest, 0, "in_brief");
            ui::TextStyle words;
            words.ellipsis = true;
            words.color_emoji = true;
            words.color = question.len ? t.text : t.text_muted;
            ui::text(question.len ? question : Str(talk->asked), words);
            ui::end();
            if (chat_cut(chat) && chat.terminal) resume_button(slot);
        }
        chat_tools(r, place, room.width);
        ui::end();
        if (taken.clicked && !g.far) {
            if (clicked_twice(grip)) rename(slot);
            else if (g.renaming != slot) go_to_chat(r, place);
        }
    }
    chat_inside(r, place, room, all_of_it);
    const bool takes = chat.terminal && !chat.ended && would_take(State::Moves::File, slot, ui::last_rect(id));
    if (takes || !one_alone(*r)) {
        const bool onto = takes || (!comes_back() && would_take(State::Moves::Chat, slot, ui::last_rect(id))), moving = is_moving(State::Moves::Chat, slot);
        if (onto) {
            takes_veil(ui::group_color(r->color));
        } else if (moving) { // what is taken is left faint
            ui::Style veil;
            veil.floating = true;
            veil.w = veil.h = ui::pct(100);
            veil.bg = gfx::fade(t.well, 0.6f);
            ui::box(veil, 0, "veil");
        }
    }
    section_edge(id, lit_edge(*r, chat));
    ui::end();
    ui::pop_id();
}
// A line that can be dragged: true while it is, with what the two sizes were when it was taken and how far the pointer has
// gone. What is taken is wider than the line, on both its sides.
struct Drag {
    f32 from, before, after, moved;
};
const Drag* border_line(u64 id, bool upright, f32 before, f32 after) {
    const ui::Theme& t = ui::theme();
    Drag* drag = ui::state<Drag>(id);
    const ui::Signal s = ui::interact(id);
    const f32 pointer = upright ? ui::input().mouse_x : ui::input().mouse_y;
    if (s.pressed) *drag = {pointer, before, after, 0};
    drag->moved = (pointer - drag->from) / ui::scale();
    if (s.hovered || s.held) ui::set_cursor(upright ? ui::Cursor::ResizeH : ui::Cursor::ResizeV);
    ui::Style line;
    (upright ? line.w : line.h) = ui::px(k_space);
    (upright ? line.h : line.w) = ui::grow();
    const f32 lit = ui::animate(id, 0, s.hovered || s.held ? 1.0f : 0.0f, 30.0f);
    line.bg = gfx::mix(ground(), t.text_muted, lit * 0.6f);
    line.handle = true;
    ui::begin(line, 0, "border_line");
    ui::Style grab;
    grab.floating = true;
    (upright ? grab.w : grab.h) = ui::px(k_space + 4);
    (upright ? grab.h : grab.w) = ui::pct(100);
    (upright ? grab.offset_x : grab.offset_y) = -2;
    ui::box(grab, id, "border_grab");
    ui::end();
    return s.held ? drag : nullptr;
}

// Between two chats: how large the one before is and the one after, together as large as before.
void border_between(u64 id, bool upright, f32* before, f32* after, f32 room, f32 all) {
    const Drag* drag = border_line(id, upright, *before, *after);
    if (!drag || room <= 0) return;
    const f32 both = drag->before + drag->after, least = min_of((upright ? 280.0f : 130.0f) / room * all, both * 0.45f);
    *before = clamp(drag->before + drag->moved / room * all, least, both - least);
    *after = both - *before;
    g.model.changed = true;
}

// What the play button has started, under what is there already, whose room it takes from.
constexpr f32 k_least_runs = 120;
bool runs_shown(const Repo& r) { return r.runs && r.runs->shown && r.runs->count; }

f32 runs_height(const Repo& r, f32 all) { return clamp(all * r.runs->share, k_least_runs, max_of(all - 160, k_least_runs)); }

void runs_below(Repo* r, f32 all) {
    const f32 tall = runs_height(*r, all);
    if (const Drag* drag = border_line(ui::make_id("runs_border"), false, tall, 0)) {
        r->runs->share = clamp(drag->before - drag->moved, k_least_runs, max_of(all - 160, k_least_runs)) / max_of(all, 1.0f);
        g.model.changed = true;
    }
    section_begin("runs", 0, tall);
    const i32 to = chat_for_notes(*r);
    ui::TerminalDesc look = terminal_look(r);
    look.name = "Ci\xC3\xB2 che scrive il comando";
    const RunPage page = run_page(r, look, to >= 0 ? chat_name(g.model.chats[r->chats[to]]) : Str());
    if (page.terminal.link.len) open_link(r, nullptr, page.terminal);
    if (page.give.len && to >= 0) {
        r->current = static_cast<u32>(to);
        give_text(r->chats[to], page.give);
    }
    section_end();
}

void all_away(Repo* r) { // each in a window of its own
    ui::Style page;
    page.w = page.h = ui::grow();
    page.main = page.cross = ui::Align::Center;
    page.bg = ui::theme().well;
    page.gap = 14;
    ui::begin(page, 0, "all_away");
    ui::TextStyle words;
    words.color = ui::theme().text_muted;
    ui::text(r->count == 1 ? "La chat \xC3\xA8 in una finestra sua" : "Le chat sono in una finestra loro", words);
    if (ui::button(r->count == 1 ? "Riportala qui" : "Riportale qui", ui::ButtonKind::Ghost))
        for (u32 i = 0; i < r->count; ++i) chat_come_back(&g.model, g.model.current, i);
    ui::end();
}

void show_repo(Repo* r, Room room) {
    const InView view = chats_in_view(g.model, *r);
    if (!view.count) return all_away(r);
    if (r->one) {
        show_chat(r, r->current, room);
        return;
    }
    const Arrangement at = arrangement_of(*r);
    const f32 width = room.width - static_cast<f32>(at.columns - 1) * k_space;
    if (r->wide[0] <= 0) // as it comes: a chat alone in its column has a little more than those that share one
        for (u32 i = 0; i < k_most_in_repo; ++i) {
            r->tall[i] = 1;
            r->wide[i] = i < at.columns && at.in_column[i] == 1 && at.in_column[at.columns - 1] > 1 ? 1.35f : 1.0f;
        }
    f32 wide = 0;
    for (u32 c = 0; c < at.columns; ++c) wide += r->wide[c];
    ui::Style all;
    all.dir = ui::Dir::Row;
    all.w = all.h = ui::grow();
    ui::begin(all, 0, "chats");
    u32 place = 0;
    for (u32 c = 0; c < at.columns; ++c) {
        ui::push_id(c + 1);
        const u64 upright = ui::make_id("columns");
        if (c) border_between(upright, true, &r->wide[c - 1], &r->wide[c], width, wide);
        ui::Style column;
        column.w = ui::grow(r->wide[c]);
        column.h = ui::grow();
        ui::begin(column, 0, "column");
        f32 tall = 0;
        for (u32 i = 0; i < at.in_column[c]; ++i) tall += r->tall[place + i];
        const f32 height = room.height - static_cast<f32>(at.in_column[c] - 1) * k_space;
        for (u32 i = 0; i < at.in_column[c]; ++i, ++place) {
            ui::push_id(place + 1);
            const u64 level = ui::make_id("rows");
            if (i) border_between(level, false, &r->tall[place - 1], &r->tall[place], height, tall);
            ui::Style cell;
            cell.w = ui::grow();
            cell.h = ui::grow(r->tall[place]);
            ui::begin(cell, 0, "cell");
            ui::pop_id();
            ui::pop_id(); // a chat is the same one wherever it is
            show_chat(r, view.place[place], {width * r->wide[c] / wide, height * r->tall[place] / tall});
            ui::push_id(c + 1);
            ui::end();
        }
        ui::end();
        ui::pop_id();
    }
    ui::end();
}

void empty_page(Str words, const ui::Command& what, const ui::Command* or_else = nullptr) {
    ui::Style page;
    page.w = page.h = ui::grow();
    page.main = page.cross = ui::Align::Center;
    page.gap = 14;
    ui::begin(page, 0, "empty");
    ui::TextStyle said;
    said.color = ui::theme().text_muted;
    said.size = ui::theme().title_size;
    ui::text(words, said);
    ui::push_id(1); // the same command is in the bar
    ui::button(what, ui::ButtonKind::Primary);
    if (or_else) ui::button(*or_else, ui::ButtonKind::Ghost);
    ui::pop_id();
    ui::end();
}

// ---- the questions ---------------------------------------------------------------------------------------

u32 how_many_work() {
    u32 working = 0;
    for (const Chat& chat : g.model.chats) working += chat.used && chat.claude && chat_works(chat) ? 1 : 0; // (what is in the others is counted with the programs)
    return working;
}

u32 how_many_run() { // the programs in the shells, and the commands; `g.running` is the last
    u32 running = 0;
    char name[sizeof(g.running)];
    for (const Chat& chat : g.model.chats) {
        if (!chat.used || !chat_runs(chat, name, sizeof(name))) continue;
        format(g.running, sizeof(g.running), "%s", name);
        ++running;
    }
    for (u32 r = 0; r < g.model.count; ++r) { // and what the play button has started
        const Runs* const runs = g.model.repos[r].runs;
        for (u32 i = 0; runs && i < runs->count; ++i) {
            if (!run_goes(runs->live[i])) continue;
            format(g.running, sizeof(g.running), "%s", runs->live[i].entry.name);
            ++running;
        }
    }
    return running;
}

AtWork at_work() {
    // Which programs run is asked of the system, and that takes its time: only when there is something to install, and not every frame.
    if (!updating_ready()) return {};
    AtWork& now = g.at_work;
    now.chats = how_many_work();
    if (!g.at_work_at || ui::now() >= g.at_work_at + 1) {
        now.programs = how_many_run();
        format(g.at_work_name, sizeof(g.at_work_name), "%s", g.running);
        g.at_work_at = ui::now();
    }
    now.program = g.at_work_name;
    return now;
}

void questions() {
    if (!app::window(g.ask_in)) g.ask = State::Ask::None; // it was closed meanwhile
    if (g.ask == State::Ask::None || g.ask_in != app::window_current()) return;
    ui::ConfirmDesc d;
    d.cancel = "Annulla";
    char title[200], message[300];
    switch (g.ask) {
    case State::Ask::CloseChat:
        if (!g.model.chats[g.ask_about].claude) {
            format(title, sizeof(title), "Chiudere il terminal?");
            format(message, sizeof(message), "%s sta girando: si ferma.", g.running);
            d.message = message;
            d.yes = "Chiudi";
            break;
        }
        format(title, sizeof(title), "Chiudere la chat?");
        d.message = "Claude sta lavorando: si ferma a met\xC3\xA0. La conversazione resta, e si pu\xC3\xB2 riprendere.";
        d.yes = "Chiudi";
        break;
    case State::Ask::CloseRepo:
        format(title, sizeof(title), "Togliere %s da Orbit?", g.model.repos[g.ask_about].name);
        d.message = g.model.repos[g.ask_about].runs && runs_going(*g.model.repos[g.ask_about].runs) ? "Le sue chat si chiudono, e ci\xC3\xB2 che gira si ferma. Riaprendo la cartella le chat tornano com'erano."
                                                                                                   : "Le sue chat si chiudono. Riaprendo la cartella tornano com'erano.";
        d.yes = "Togli";
        break;
    case State::Ask::Quit:
        if (!how_many_work()) {
            if (g.ask_about <= 1) format(title, sizeof(title), "%s sta girando", g.running);
            else format(title, sizeof(title), "%u programmi stanno girando", g.ask_about);
            d.message = g.ask_about <= 1 ? "Chiudendo Orbit si ferma." : "Chiudendo Orbit si fermano.";
            d.yes = "Chiudi Orbit";
            break;
        }
        if (how_many_work() == 1) format(title, sizeof(title), "Una chat sta lavorando");
        else format(title, sizeof(title), "%u chat stanno lavorando", how_many_work());
        d.message = how_many_work() == 1 ? "Chiudendo Orbit si ferma a met\xC3\xA0. Riaprendolo, \xC2\xABResume\xC2\xBB la fa andare avanti da l\xC3\xAC."
                                         : "Chiudendo Orbit si fermano a met\xC3\xA0. Riaprendolo, \xC2\xABResume\xC2\xBB le fa andare avanti da l\xC3\xAC.";
        d.yes = "Chiudi Orbit";
        break;
    default:
        format(title, sizeof(title), "Incollare pi\xC3\xB9 righe?");
        d.message = "Il programma non sa che \xC3\xA8 un incolla: eseguir\xC3\xA0 ogni riga appena arriva.";
        d.yes = "Incolla";
        break;
    }
    d.title = title;
    if (g.ask_opens) ui::open_dialog("question");
    g.ask_opens = false;
    const ui::Answer answer = ui::confirm("question", d);
    if (answer == ui::Answer::None) return;
    if (answer == ui::Answer::Yes) {
        if (g.ask == State::Ask::CloseChat) g.close = g.ask_about;
        if (g.ask == State::Ask::CloseRepo) g.close_repo = g.ask_about;
        if (g.ask == State::Ask::Quit) app::quit();
        if (g.ask == State::Ask::Paste && g.model.chats[g.ask_about].terminal) term::terminal_paste(g.model.chats[g.ask_about].terminal, ui::clipboard_get());
    }
    g.ask = State::Ask::None;
    app::request_frame();
}

void resume(const PastChat& past) {
    u32 repo = 0, place = 0;
    if (chat_resume(&g.model, g.model.current, past.session, past.title, &repo, &place)) go_to(repo, place);
    else no_room();
}

void say_title() {
    u32 waiting = 0, awake = 0;
    for (const Chat& chat : g.model.chats) {
        if (!chat.used || !chat_waits(chat)) continue;
        ++waiting;
        awake += chat.terminal ? 1 : 0;
    }
    // One more: whoever is in another program sees it on the taskbar. (Not those of the last time, as it opens.)
    if (g.title[0] && awake > g.waiting) os::window_call_user(app::window(), true);
    if (!awake && g.waiting) os::window_call_user(app::window(), false);
    g.waiting = awake;
    char title[256];
    if (waiting == 1) format(title, sizeof(title), "Una chat ti aspetta - Orbit 2");
    else if (waiting) format(title, sizeof(title), "%u chat ti aspettano - Orbit 2", waiting);
    else if (g.model.count) format(title, sizeof(title), "%s - Orbit 2", g.model.repos[g.model.current].name);
    else format(title, sizeof(title), "Orbit 2");
    if (str_eq(title, g.title)) return;
    format(g.title, sizeof(g.title), "%s", title);
    app::set_title(title);
}

// ---- the application -------------------------------------------------------------------------------------

void init(void*) {
    app::diagnostics_enable();
    const char* shell = app::option("--shell");
    if (shell) format(g.model.shell, sizeof(g.model.shell), "%s", shell);
    g.pwsh = !shell && (os::command_found("pwsh.exe") || os::command_found("powershell.exe"));
    if (const char* scene = app::option("--scene")) {
        g.model.starts_programs = false;
        scene_make(&g.model, scene);
        Scratch scratch;
        if (const char* theme = app::option("--theme")) g.model.look_is_new = look_read(push_strf(scratch.arena, "theme %s", theme), &g.model.look);
        return;
    }
    const char* program = app::option("--claude");
    if (program) format(g.model.claude, sizeof(g.model.claude), "%s", program);
    g.model.starts_programs = !app::unattended() || program;
    char path[700] = "";
    if (const char* folder = app::option("--data")) {
        os::dir_create(folder);
        format(path, sizeof(path), "%s/pictures", folder);
        paste_init(path);
        format(path, sizeof(path), "%s/web", folder);
        html_init(path);
        format(path, sizeof(path), "%s/session.txt", folder);
    } else if (!app::unattended()) {
        Scratch scratch;
        format(path, sizeof(path), "%s/orbit2", os::user_data_dir(scratch.arena));
        os::dir_create(path);
        format(path, sizeof(path), "%s/orbit2/pictures", os::user_data_dir(scratch.arena));
        paste_init(path);
        format(path, sizeof(path), "%s/orbit2/session.txt", os::user_data_dir(scratch.arena));
    }
    Scratch first;
    const char* there = app::option("--orbit1"); // the folder of the first Orbit; a test that does not say it has none
    if (char data[600]; !there && !app::option("--data") && !app::unattended() && os::environment_value("APPDATA", data, sizeof(data))) there = push_strf(first.arena, "%s/com.visialab.lume", data).ptr;
    from_orbit_init(there);
    g.model.held = app::falls_in_a_row() > 1; // something of what was open may be why
    model_init(&g.model, path[0] ? path : nullptr);
    updating_start(g.model.updates_itself);
    commands_choose(g.model.keys);
    g.model.look_is_new = g.model.look.mine || g.model.look.ready;
    if (Repo* r = current_repo()) g.focus = r->count ? r->chats[r->current] : k_none;
}

// What was open the last time could not be read.
void tell_unread() {
    char day[40], words[160];
    g.model.unread = false;
    if (!g.model.copy_of) return ui::toast("Che cosa era aperto non si legge pi\xC3\xB9: si riparte da capo", ui::TagKind::Warn);
    day_name(g.model.copy_of, day);
    const bool named = day[0] > '9'; // "Ieri", and not "18 dicembre"
    if (named) day[0] |= 0x20;
    format(words, sizeof(words), "Che cosa era aperto non si legge pi\xC3\xB9: torna la copia %s %s", named ? "di" : "del", day);
    ui::toast(words, ui::TagKind::Warn);
}

void go_where_told(const NoticeTo& to) {
    u32 repo = 0, place = 0;
    if (to.what == NoticeTo::Nothing) return;
    if (to.what == NoticeTo::Version) return settings_ask(SettingsPage::Updates);
    if (to.what == NoticeTo::Chat) {
        if (find_place(to.chat, &repo, &place)) go_to(repo, place);
        return;
    }
    for (u32 i = 0; i < g.model.count; ++i) {
        Repo& r = g.model.repos[i];
        if (!path_same(r.folder, to.folder)) continue;
        go_to_repo(i);
        if (to.what == NoticeTo::Git) r.git = true;
        else if (r.runs) r.runs->shown = true;
    }
}

void frame(void*) {
    if (g.model.look_is_new) {
        g.model.look_is_new = false;
        theme_use(g.model.look);
    }
    move_on();
    do_what_was_asked();
    cursor_for(current_repo());
    disk_update(&g.model);
    commit_update(&g.model);
    hands_update(&g.model);
    sheets_notice();
    model_update(&g.model);
    take_copied();
    if (g.model.unread) tell_unread();
    if (g.insists != k_none && g.wake == k_none && !(g.model.chats[g.insists].looked_for > 0)) {
        if (g.model.chats[g.insists].used && g.model.chats[g.insists].elsewhere) ui::toast("\xC3\x88 ancora aperta altrove");
        g.insists = k_none;
    }
    commands();
    ui::Style root;
    root.w = root.h = ui::grow();
    root.bg = ground();
    ui::begin(root, ui::make_id("all"), "root");
    top_bar();
    Repo* r = current_repo();
    ui::Style body;
    body.dir = ui::Dir::Row;
    body.w = body.h = ui::grow();
    body.pad = ui::pad(k_space, k_space);
    if (!r || g.model.all) {
        ui::begin(body, 0, "body");
        section_begin("home_section");
        HomeSignal to;
        if (r) to = home(&g.model, window_room().width - 2 * k_space);
        else empty_page("Apri la cartella di un repository", k_open, from_orbit_there() ? &k_first : nullptr);
        section_end();
        ui::end();
        if (r) {
            if (ui::key_struck(Key::Escape)) turn_all();
            if (to.go_on) { // (one stays here: there may be others)
                g.go_on = g.model.repos[to.repo].chats[to.place];
                app::request_frame();
            } else if (to.repo >= 0) {
                go_to(static_cast<u32>(to.repo), static_cast<u32>(to.place));
            }
        }
    } else {
        g.typing_in = k_none;
        ui::begin(body, 0, "body");
        Room room = window_room();
        room.height -= k_bar + 2 * k_space;
        room.width -= 2 * k_space;
        const u64 border = ui::make_id("explorer_border");
        const bool with_files = window_room().width >= k_with_files;
        if (!with_files) find_light({});
        if (with_files) { // in a narrow window the chats come first
            // As wide as it was made, where there is room for the others.
            const f32 most = room.width - k_space - k_least_beside * (repo_middle(*r) ? 2.0f : 1.0f);
            const f32 its = max_of(min_of(g.model.explorer, most), k_least_files);
            explorer_moving(g.moves == State::Moves::File && g.far ? Str(g.file) : Str());
            section_begin("explorer_section", its);
            explorer(&g.model, its);
            section_end();
            if (explorer_takes()) g.onto = k_the_files;
            take_file(explorer_taken());
            if (const Drag* drag = border_line(border, true, its, 0); drag && drag->moved != 0) {
                g.model.explorer = clamp(drag->before + drag->moved, k_least_files, 520.0f);
                g.model.changed = true;
            }
            room.width -= its + k_space;
        }
        const u64 other = ui::make_id("beside_border");
        const bool with_beside = repo_middle(*r), both = with_beside && room.width >= 2 * k_least_beside;
        f32 wide = 0;
        g.beside = {};
        if (with_beside) {
            const f32 all = room.width;
            if (r->arranged && both) r->share = min_of(r->share, max_of(k_least_beside, all - k_well_wide * static_cast<f32>(arrangement_of(*r).columns)) / all);
            wide = both ? clamp(all * r->share, k_least_beside, all - k_least_beside) : all;
            if (!both) { // the chats are not in view: what runs is under what is
                ui::Style only;
                only.w = only.h = ui::grow();
                ui::begin(only, 0, "only_beside");
            }
            const i32 to = chat_for_notes(*r);
            const bool for_them = g.for_notes.text[0] && !r->sheets->current && !r->git && str_eq(g.for_notes.folder, r->folder);
            r->sheets->insert = for_them ? Str(g.for_notes.text) : Str();
            r->sheets->insert_at_pointer = for_them && g.for_notes.at_pointer;
            r->sheets->would_take = g.moves == State::Moves::File && g.far && beside_on_notes(*r) && g.onto != k_the_files;
            if (r->sheets->would_take) g.onto = k_the_notes;
            section_begin("beside_section", wide);
            g.beside = beside(&g.model, r, wide, to >= 0 ? chat_name(g.model.chats[r->chats[to]]) : Str(), g.model.editor, !with_files);
            section_end();
            g.for_notes.at_pointer = r->sheets->insert_at_pointer;
            if (for_them && !r->sheets->insert.len) g.for_notes.text[0] = 0; // it is in them
            if (g.beside.paste_other) paste_in_notes(*r);
            if (g.beside.larger) text_larger(g.beside.larger, true);
            if (g.beside.send) send_notes(r);
            if (g.beside.link.len) open_page_link(r, g.beside.link);
            if (g.beside.note.len) put_in_notes(r, g.beside.note);
            if (g.beside.outside) open_in_browser(is_site(*sheet_now(r->sheets)) ? sheet_now(r->sheets)->path : sheet_now(r->sheets)->text.path);
            if (g.beside.history) {
                if (sheet_now(r->sheets)->there) sheet_left(r->sheets, sheet_now(r->sheets));
                r->git_file = false;
                app::request_frame();
            }
            if (g.beside.close) r->git ? turn_git(r) : turn_beside(r);
            if (!both) {
                if (runs_shown(*r)) runs_below(r, room.height);
                ui::end();
            }
            if (both)
                if (const Drag* drag = border_line(other, true, wide, 0)) {
                    r->share = clamp(drag->before + drag->moved, k_least_beside, all - k_least_beside) / all;
                    g.model.changed = true;
                }
            room.width -= wide + (both ? k_space : 0.0f);
        }
        r->arranged = false;
        if (both || !with_beside) {
            ui::Style side;
            side.w = side.h = ui::grow();
            ui::begin(side, 0, "chats_side");
            // The window of a chat, held over the bar with the names: let go there, it comes back. If it is of another repository one goes there with it.
            const Over over = away_over();
            u32 its_repo = 0, its_place = 0;
            const bool docks = over.chat >= 0 && gfx::rect_contains(ui::last_rect(ui::make_id("names_section")), over.x, over.y) &&
                               find_place(static_cast<u32>(over.chat), &its_repo, &its_place);
            const ui::Color its_color = ui::group_color(g.model.repos[docks ? its_repo : 0].color);
            if (docks && over.dropped) {
                come_back(static_cast<u32>(over.chat));
                g.follow = true;
            }
            section_begin("names_section", 0, k_header);
            chats_bar(r, room.width);
            if (docks) takes_veil(its_color);
            section_end();
            ui::Style between;
            between.h = ui::px(k_space);
            ui::box(between);
            room.height -= k_header + k_space;
            const f32 all = room.height;
            const u64 under = ui::make_id("chats_under");
            ui::begin(side, under, "chats_under");
            if (runs_shown(*r)) room.height -= runs_height(*r, all) + k_space;
            const bool none = !chats_in_view(g.model, *r).count;
            if (none) section_begin("no_chat");
            if (!r->count) empty_page("Nessuna chat in questo repository", k_new_chat, &k_resume);
            else show_repo(r, room);
            if (none) section_end();
            if (runs_shown(*r)) runs_below(r, all);
            if (docks) takes_veil(its_color);
            if (comes_back() && gfx::rect_contains(ui::last_rect(under), ui::input().mouse_x, ui::input().mouse_y)) {
                g.onto = k_the_chats;
                takes_veil(ui::group_color(r->color));
            }
            ui::end();
            ui::end();
        }
        ui::end();
    }
    moving_name();
    ui::end();
    html_frame_end();
    questions();
    explorer_questions(&g.model);
    if (PastChat past; resume_dialog(g.model, window_room().height, &past)) resume(past);
    if (const i32 taken = from_orbit_dialog(&g.model, window_room().height); taken >= 0) go_to_repo(static_cast<u32>(taken));
    run_dialog(current_repo(), window_room().height);
    const AtWork working = at_work();
    if (settings_dialog(&g.model, working, window_room().height)) g.model.changed = true;
    updating_frame(working);
    if (const char* const scene = app::option("--scene"); !scene || str_eq(scene, "avviso")) go_where_told(notifying_update(&g.model));
    say_title();
    away_update(&g.model, away_page);
}

bool can_close(void*) {
    const u32 running = how_many_run();
    if (!how_many_work() && !running) return true;
    if (g.ask != State::Ask::Quit) ask(State::Ask::Quit, running);
    return false;
}

void session_ending(void*) { model_save_now(&g.model); }

void shutdown(void*) {
    html_close();
    resume_close();
    from_orbit_close();
    lettering_close();
    find_close();
    inside_close();
    disk_close();
    commit_close(&g.model);
    hands_close();
    past_page_close();
    wrote_close();
    paste_close();
    model_save_now(&g.model);
    model_close(&g.model);
}

} // namespace

int main() {
    if (app::already_running()) return 0;
    AppDesc desc;
    desc.title = CELERE_APP_TITLE;
    desc.width = 1500;
    desc.height = 900;
    desc.min_width = 640;
    desc.min_height = 400;
    desc.own_title_bar = true;
    desc.accept_files = true;
    desc.frame_when_minimized = true; // a chat may come to wait then too, and it is to be told
    desc.init = init;
    desc.frame = frame;
    desc.can_close = can_close;
    desc.session_ending = session_ending;
    desc.shutdown = shutdown;
    return run(desc);
}
