// Orbit 2: the repositories one works on, and in each the chats of Claude Code side by side.
//
//     orbit2 [folder...]          opens those repositories too
//     orbit2 --data <folder>      keeps what is open there, and not in the folder of the user
//     orbit2 --claude <command>   another program in place of claude (tests/fake-claude.ps1)
//     orbit2 --scene <name>       an invented state, for a picture (scene.cpp)

#include "chats.h"
#include "layout.h"
#include "scene.h"

using namespace celere;
using namespace orbit;

namespace {

constexpr f32 k_bar = 36; // the title bar, with the repositories in it
constexpr u32 k_none = ~0u;

struct State {
    Model model;
    // What was asked for in a frame is done at the start of the next, when nothing draws the terminals any more.
    u32 wake = k_none, close = k_none; // places in Model::chats
    u32 close_repo = k_none;
    u32 focus = k_none; // the chat to give the keyboard to
    u32 pasting = k_none;
    enum class Ask : u8 { None, CloseChat, CloseRepo, Quit, Paste } ask = Ask::None;
    bool ask_opens = false;
    u32 ask_about = k_none;
    bool choose_folder = false;
    bool pwsh = false; // the shell is PowerShell
    char title[256] = "";
};
State g;

constexpr ui::Command k_new_chat = {"Nuova &chat", ui::Icon::Add, {Key::N, Mod_Ctrl | Mod_Shift}};
constexpr ui::Command k_new_shell = {.label = "Nuovo &terminale", .keys = {Key::T, Mod_Ctrl | Mod_Shift}};
constexpr ui::Command k_open = {"&Apri una cartella\xE2\x80\xA6", ui::Icon::Folder, {Key::O, Mod_Ctrl | Mod_Shift}};
constexpr ui::Command k_one = {.label = "&Una chat alla volta", .icon = ui::Icon::Fit, .keys = {Key::F11}};
constexpr ui::Command k_next = {.label = "Repository &successivo", .icon = ui::Icon::ArrowRight, .keys = {Key::Tab, Mod_Ctrl}};
constexpr ui::Command k_previous = {.label = "Repository &precedente", .icon = ui::Icon::ArrowLeft, .keys = {Key::Tab, Mod_Ctrl | Mod_Shift}};
// What the terminals leave to the application.
constexpr ui::Keys k_kept[] = {k_new_chat.keys, k_new_shell.keys, k_open.keys, k_one.keys, k_next.keys, k_previous.keys, {Key::F12, 0}, {Key::F12, Mod_Ctrl}};

Repo* current_repo() { return g.model.count ? &g.model.repos[g.model.current] : nullptr; }

void ask(State::Ask what, u32 about) {
    g.ask = what;
    g.ask_about = about;
    g.ask_opens = true;
    app::request_frame();
}

void go_to_repo(u32 index) {
    if (Repo* before = current_repo())
        for (u32 i = 0; i < before->count; ++i)
            if (term::Terminal* t = g.model.chats[before->chats[i]].terminal) term::terminal_focus(t, false);
    g.model.current = index;
    g.model.changed = true;
    const Repo& r = g.model.repos[index];
    if (r.count) g.focus = r.chats[r.current];
}

void add_folder(Str folder) {
    const i32 at = repo_open(&g.model, folder);
    if (at >= 0) go_to_repo(static_cast<u32>(at));
    else ui::toast(g.model.count == k_most_repos ? "Sono gi\xC3\xA0 aperti sedici repository" : "La cartella non si apre", ui::TagKind::Warn);
}

void new_chat(bool claude) {
    if (!chat_open(&g.model, g.model.current, claude)) {
        ui::toast("Qui ci sono gi\xC3\xA0 sei chat", ui::TagKind::Warn);
        return;
    }
    const Repo& r = *current_repo();
    g.focus = r.chats[r.current];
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

void do_what_was_asked() {
    u32 repo = 0, place = 0;
    if (g.wake != k_none && find_place(g.wake, &repo, &place)) chat_wake(&g.model, repo, place);
    if (g.close != k_none && find_place(g.close, &repo, &place)) {
        chat_close(&g.model, repo, place);
        const Repo& r = g.model.repos[repo];
        if (repo == g.model.current && r.count) g.focus = r.chats[r.current];
    }
    if (g.close_repo != k_none) repo_close(&g.model, g.close_repo);
    g.wake = g.close = g.close_repo = k_none;
    if (g.choose_folder) { // (it waits for the answer)
        g.choose_folder = false;
        char folder[600];
        if (app::choose_folder(folder, sizeof(folder), "Il repository da aprire")) add_folder(folder);
    }
    const app::DroppedFiles dropped = app::dropped_files();
    for (u32 i = 0; i < dropped.count; ++i) add_folder(dropped.paths[i]);
    const app::Arguments given = app::arguments();
    for (u32 i = 0; i < given.count; ++i) add_folder(given.items[i]);
    // Those of the last time start when they are looked at: not all of them at once, for nobody.
    if (Repo* r = current_repo())
        for (u32 i = 0; i < r->count; ++i) {
            const Chat& chat = g.model.chats[r->chats[i]];
            if (!chat.terminal && !chat.problem && (!r->one || i == r->current)) chat_wake(&g.model, g.model.current, i);
        }
}

void commands() {
    Repo* r = current_repo();
    const bool room = r && r->count < k_most_in_repo;
    if (ui::command(k_new_chat, {.enabled = room})) new_chat(true);
    if (ui::command(k_new_shell, {.enabled = room})) new_chat(false);
    if (ui::command(k_open)) {
        g.choose_folder = true;
        app::request_frame();
    }
    if (ui::command(k_one, {.enabled = r && r->count > 1, .checked = r && r->one}) && r) r->one = !r->one;
    const u32 count = g.model.count;
    if (ui::command(k_next, {.enabled = count > 1})) go_to_repo((g.model.current + 1) % count);
    if (ui::command(k_previous, {.enabled = count > 1})) go_to_repo((g.model.current + count - 1) % count);
}

// ---- the signs ------------------------------------------------------------------------------------------
// What needs the user is a full plate, in amber; what goes on by itself is grey and small.

void waiting_plate(u32 how_many) {
    const ui::Theme& t = ui::theme();
    ui::Style plate;
    plate.h = ui::px(17);
    plate.pad = ui::pad(7, 0);
    plate.cross = plate.main = ui::Align::Center;
    plate.bg = t.accent;
    plate.radius = t.radius;
    ui::begin(plate, 0, "waiting");
    ui::TextStyle words;
    words.size = 11;
    words.font = t.font_medium;
    words.color = t.accent_text;
    if (how_many > 1) ui::textf(words, "%u ti aspettano", how_many);
    else ui::text("ti aspetta", words);
    ui::end();
}

// The three bars of Celere, one lit at a time: in grey, since amber is for what waits, and four times a second.
void paint_working(void* user, gfx::DrawList* list, ui::Rect r) {
    const u32 lit = *static_cast<const u32*>(user);
    const f32 h = gfx::rect_h(r), bar = static_cast<f32>(static_cast<i32>(h / 3.0f - 1.0f)), gap = (h - bar * 3.0f) * 0.5f;
    constexpr f32 k_widths[3] = {11, 4, 11};
    for (u32 i = 0; i < 3; ++i) {
        const f32 y0 = r.y0 + static_cast<f32>(i) * (bar + gap), y1 = y0 + bar, lean = (r.y1 - y1) * ui::k_slant;
        gfx::draw_skew(list, ui::Rect{r.x0 + lean, y0, r.x0 + lean + k_widths[i] * ui::scale(), y1}, bar * ui::k_slant,
                       i == lit ? ui::theme().text : gfx::fade(ui::theme().text_muted, 0.45f));
    }
}

void working_sign() {
    u32* lit = static_cast<u32*>(ui::frame_alloc(sizeof(u32), alignof(u32)));
    *lit = app::capturing() ? 0 : static_cast<u32>(static_cast<u64>(ui::now() * 4.0) % 3);
    ui::Style place;
    place.w = ui::px(15);
    place.h = ui::px(11);
    ui::canvas(place, paint_working, lit, 0, "working");
    ui::request_frame_in(0.25f);
}

// ---- the bar --------------------------------------------------------------------------------------------

void repo_tab(u32 index) {
    const ui::Theme& t = ui::theme();
    const Repo& r = g.model.repos[index];
    const bool chosen = index == g.model.current;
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
    tab.cross = ui::Align::Center;
    tab.bg = chosen ? t.bg : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    tab.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(tab, id, "repo_tab");
    ui::access_describe(AccessRole::Tab, r.name, waiting ? "ti aspetta" : working ? "lavora" : "", chosen ? Access_Selected : 0);
    if (chosen) {
        ui::Style line;
        line.floating = true;
        line.w = ui::pct(100);
        line.h = ui::px(2);
        line.bg = t.text;
        ui::box(line, 0, "chosen");
    }
    ui::icon(ui::Icon::Folder, chosen ? t.text : t.text_muted);
    ui::TextStyle name;
    name.color = chosen ? t.text : t.text_muted;
    name.ellipsis = true;
    ui::text(r.name, name);
    if (waiting) waiting_plate(waiting);
    else if (working) working_sign();
    ui::end();
    ui::tooltip(r.folder);
    if (ui::begin_context_menu("menu")) {
        if (ui::menu_item(ui::Icon::Folder, "Mostra la &cartella") && !app::unattended()) os::shell_show(r.folder);
        ui::menu_separator();
        if (ui::menu_item(ui::Icon::Close, "&Togli da Orbit")) {
            if (r.count) ask(State::Ask::CloseRepo, index);
            else {
                g.close_repo = index;
                app::request_frame();
            }
        }
        ui::end_menu();
    }
    ui::pop_id();
    if (s.clicked || (f.focused && ui::key_struck(Key::Enter))) go_to_repo(index);
    ui::divider();
}

void top_bar() {
    const ui::Theme& t = ui::theme();
    ui::Style bar;
    bar.dir = ui::Dir::Row;
    bar.w = ui::grow();
    bar.h = ui::px(k_bar);
    bar.cross = ui::Align::Center;
    bar.bg = t.surface;
    bar.title_bar = true;
    ui::begin(bar, 0, "top_bar");
    ui::Style sign;
    sign.pad = ui::Edges{12, 0, 12, 0};
    ui::begin(sign, 0, "sign");
    ui::mark(14, t.text_muted);
    ui::end();
    ui::divider();
    for (u32 i = 0; i < g.model.count; ++i) repo_tab(i);
    ui::Style gap;
    gap.w = ui::px(6);
    ui::box(gap);
    if (g.model.count) ui::icon_button(ui::Icon::Add, k_open);
    ui::spacer();
    if (g.model.count) {
        // Where there is little room the names of the repositories come first: the menu has it too.
        const f32 width = gfx::rect_w(ui::last_rect(ui::make_id("all"))) / ui::scale();
        if (width <= 0 || width >= 420.0f + 170.0f * static_cast<f32>(g.model.count)) ui::button(k_new_chat, ui::ButtonKind::Ghost);
        if (ui::begin_menu("A&ltro")) {
            ui::menu_item(k_new_chat);
            ui::menu_item(k_new_shell);
            ui::menu_item(k_one);
            ui::menu_separator();
            ui::menu_item(k_open);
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

Str chat_name(const Chat& chat) { return chat.name[0] ? Str(chat.name) : chat.claude ? Str("Nuova chat") : Str("Terminale"); }

void chat_state(const Chat& chat, bool in_words) {
    if (chat.ended) ui::text("finita", ui::status_style());
    else if (chat_waits(chat)) waiting_plate(1);
    else if (chat_works(chat)) {
        working_sign();
        if (in_words) ui::text("lavora", ui::status_style());
    }
}

void close_chat(u32 slot) {
    if (chat_works(g.model.chats[slot])) {
        ask(State::Ask::CloseChat, slot);
        return;
    }
    g.close = slot;
    app::request_frame();
}

// The names of all of them in place of one, when one is shown at a time.
void chat_tabs(Repo* r) {
    const ui::Theme& t = ui::theme();
    for (u32 i = 0; i < r->count; ++i) {
        const Chat& chat = g.model.chats[r->chats[i]];
        ui::push_id(r->chats[i] + 1);
        const u64 id = ui::make_id("tab");
        const ui::Signal s = ui::interact(id);
        const ui::Focus f = ui::focusable(id);
        ui::Style tab;
        tab.dir = ui::Dir::Row;
        tab.h = ui::grow();
        tab.pad = ui::pad(12, 0);
        tab.gap = 8;
        tab.cross = ui::Align::Center;
        tab.bg = i == r->current ? t.well : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
        tab.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
        ui::begin(tab, id, "chat_tab");
        ui::access_describe(AccessRole::Tab, chat_name(chat), {}, i == r->current ? Access_Selected : 0);
        ui::TextStyle name;
        name.ellipsis = true;
        name.color = i == r->current ? t.text : t.text_muted;
        ui::text(chat_name(chat), name);
        chat_state(chat, false);
        ui::end();
        ui::pop_id();
        if (s.clicked || (f.focused && ui::key_struck(Key::Enter))) {
            if (term::Terminal* before = g.model.chats[r->chats[r->current]].terminal) term::terminal_focus(before, false);
            r->current = i;
            g.focus = r->chats[i];
            app::request_frame();
        }
    }
}

// "src/main.cpp:41" is a file if there is one, from the folder of the repository.
bool file_of(const Repo& r, Str word, char (&path)[1400]) {
    for (u32 numbers = 0; numbers < 2; ++numbers) { // the line, and the column
        usize at = word.len;
        while (at && word.ptr[at - 1] >= '0' && word.ptr[at - 1] <= '9') --at;
        if (at > 1 && at < word.len && word.ptr[at - 1] == ':') word.len = at - 1;
    }
    const bool whole = (word.len > 1 && word.ptr[1] == ':') || (word.len && (word.ptr[0] == '/' || word.ptr[0] == '\\'));
    if (whole && word.ptr[1] != ':') return false; // of another system, or on another computer: not asked at every move of the mouse
    format(path, sizeof(path), "%s%s%.*s", whole ? "" : r.folder, whole ? "" : "/", static_cast<int>(word.len), word.ptr);
    return os::path_kind(path) == os::PathKind::File;
}

bool begins_with(Str text, Str with) { return text.len >= with.len && str_eq(Str(text.ptr, with.len), with); }

// A link is what a program wrote. An address of the web is opened; a file is shown where it is and never opened, since
// opening a program starts it; anything else is left alone.
void open_link(const Repo& r, const ui::TerminalSignal& signal) {
    static struct {
        char what[2048];
        bool is_file;
        JobHandle job;
    } opening;
    if (app::unattended() || !job_done(opening.job) || signal.link.len >= sizeof(opening.what)) return;
    char path[1400];
    if (signal.is_file) {
        if (!file_of(r, signal.link, path)) return;
        format(opening.what, sizeof(opening.what), "%s", path);
    } else {
        if (!begins_with(signal.link, "https://") && !begins_with(signal.link, "http://") && !begins_with(signal.link, "mailto:")) return;
        format(opening.what, sizeof(opening.what), "%s", signal.link);
    }
    opening.is_file = signal.is_file;
    opening.job = job_start([](void*) { opening.is_file ? os::shell_show(opening.what) : os::shell_open(opening.what); }, nullptr);
}

void chat_terminal(Repo* r, u32 place) {
    const u32 slot = r->chats[place];
    Chat& chat = g.model.chats[slot];
    ui::TerminalDesc look;
    look.kept = k_kept;
    look.kept_count = CELERE_ARRAY_COUNT(k_kept);
    look.name = ui::frame_str(chat_name(chat));
    look.user = r;
    look.is_file = [](void* user, Str word) {
        char path[1400];
        return file_of(*static_cast<const Repo*>(user), word, path);
    };
    if (!chat.claude) {
        look.ask_before_lines = true;
        look.ctrl_v_pastes = !g.pwsh; // PowerShell pastes better than anybody can do for it
        if (g.pwsh) look.shift_enter = ui::k_shift_enter_as_a_key;
    }
    if (g.focus == slot) {
        ui::set_focus(ui::make_id("##terminal"));
        g.focus = k_none;
    }
    const ui::TerminalSignal signal = ui::terminal("##terminal", chat.terminal, &chat.view, look);
    if (signal.focused && ui::window_active()) {
        chat.unseen = false;
        if (r->current != place) {
            r->current = place;
            g.model.changed = true;
        }
    }
    if (signal.link.len) open_link(*r, signal);
    if (signal.paste_asks) ask(State::Ask::Paste, slot);
    Scratch scratch;
    Str copied;
    if (term::terminal_take_copied(chat.terminal, scratch.arena, &copied) && !app::unattended()) ui::clipboard_set(copied);
}

void show_chat(Repo* r, u32 place) {
    const ui::Theme& t = ui::theme();
    const u32 slot = r->chats[place];
    const Chat& chat = g.model.chats[slot];
    ui::push_id(slot + 1);
    ui::Style column;
    column.w = column.h = ui::grow();
    ui::begin(column, 0, "chat");

    ui::Style head;
    head.dir = ui::Dir::Row;
    head.w = ui::grow();
    head.h = ui::px(t.header_height);
    head.pad = ui::Edges{r->one ? 0.0f : t.panel_pad, 0, 2, 0};
    head.gap = r->one ? 0.0f : 8.0f;
    head.cross = ui::Align::Center;
    head.bg = t.bg;
    ui::begin(head, 0, "chat_header");
    if (r->one) {
        chat_tabs(r);
    } else {
        ui::TextStyle name;
        name.ellipsis = true;
        name.font = t.font_medium;
        name.color = r->count == 1 || place == r->current ? t.text : t.text_muted;
        ui::text(chat_name(chat), name);
        chat_state(chat, true);
    }
    ui::spacer();
    if (!chat.terminal || chat.ended) {
        if (ui::icon_button(ui::Icon::Refresh, "wake")) {
            g.wake = slot;
            g.focus = slot;
            app::request_frame();
        }
        ui::tooltip(chat.claude ? "Riprende la chat" : "Riapre il terminale");
    }
    if (r->count > 1) {
        if (ui::icon_button(r->one ? ui::Icon::Grid : ui::Icon::Fit, "one")) {
            r->one = !r->one;
            r->current = place;
            g.focus = slot;
            app::request_frame();
        }
        ui::tooltip(r->one ? "Tutte affiancate (F11)" : "Solo questa (F11)");
    }
    if (ui::icon_button(ui::Icon::Close, "close")) close_chat(slot);
    ui::tooltip(chat.claude ? "Chiude la chat" : "Chiude il terminale");
    ui::end();
    if (!r->one) ui::separator();

    if (chat.terminal) {
        chat_terminal(r, place);
    } else {
        ui::Style body;
        body.w = body.h = ui::grow();
        body.main = body.cross = ui::Align::Center;
        body.bg = t.well;
        ui::begin(body, 0, "asleep");
        ui::TextStyle words;
        words.color = t.text_muted;
        ui::text(chat.problem ? chat.problem : "Riprende quando la guardi", words);
        ui::end();
    }
    ui::end();
    ui::pop_id();
}

void show_repo(Repo* r) {
    if (r->one) {
        show_chat(r, r->current);
        return;
    }
    const u64 id = ui::make_id("chats");
    const ui::Rect before = ui::last_rect(id); // where they are in the window: as in the last frame
    ui::Style all;
    all.w = all.h = ui::grow();
    ui::begin(all, id, "chats");
    const f32 width = gfx::rect_w(before) / ui::scale(), height = gfx::rect_h(before) / ui::scale();
    const Arrangement at = width > 0 ? arrange(r->count, width, height) : arrange(r->count, 1400, 800);
    if (width <= 0) app::request_frame();
    for (u32 row = 0; row < at.rows; ++row) {
        if (row) ui::separator();
        ui::Style line;
        line.dir = ui::Dir::Row;
        line.w = line.h = ui::grow();
        ui::begin(line, 0, "row");
        for (u32 i = row * at.in_row; i < min_of((row + 1) * at.in_row, r->count); ++i) {
            if (i > row * at.in_row) ui::divider();
            show_chat(r, i);
        }
        ui::end();
    }
    ui::end();
}

void empty_page(Str words, const ui::Command& what) {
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
    ui::pop_id();
    ui::end();
}

// ---- the questions ---------------------------------------------------------------------------------------

u32 how_many_work() {
    u32 working = 0;
    for (const Chat& chat : g.model.chats) working += chat.used && chat_works(chat) ? 1 : 0;
    return working;
}

void questions() {
    if (g.ask == State::Ask::None) return;
    ui::ConfirmDesc d;
    d.cancel = "Annulla";
    char title[200];
    switch (g.ask) {
    case State::Ask::CloseChat:
        format(title, sizeof(title), "Chiudere la chat?");
        d.message = "Claude sta lavorando: si ferma a met\xC3\xA0. La conversazione resta, e si pu\xC3\xB2 riprendere.";
        d.yes = "Chiudi";
        break;
    case State::Ask::CloseRepo:
        format(title, sizeof(title), "Togliere %s da Orbit?", g.model.repos[g.ask_about].name);
        d.message = "Le sue chat si chiudono. I file e le conversazioni restano dove sono.";
        d.yes = "Togli";
        break;
    case State::Ask::Quit:
        format(title, sizeof(title), how_many_work() == 1 ? "Una chat sta lavorando" : "%u chat stanno lavorando", how_many_work());
        d.message = "Chiudendo Orbit si fermano a met\xC3\xA0. Le conversazioni restano, e riprendono alla prossima apertura.";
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

void say_title() {
    u32 waiting = 0;
    for (const Chat& chat : g.model.chats) waiting += chat.used && chat_waits(chat) ? 1 : 0;
    char title[256];
    if (waiting) format(title, sizeof(title), waiting == 1 ? "Una chat ti aspetta - Orbit 2" : "%u chat ti aspettano - Orbit 2", waiting);
    else if (g.model.count) format(title, sizeof(title), "%s - Orbit 2", g.model.repos[g.model.current].name);
    else format(title, sizeof(title), "Orbit 2");
    if (str_eq(title, g.title)) return;
    format(g.title, sizeof(g.title), "%s", title);
    app::set_title(title);
}

// ---- the application -------------------------------------------------------------------------------------

void init(void*) {
    app::diagnostics_enable();
    g.pwsh = os::command_found("pwsh.exe") || os::command_found("powershell.exe");
    if (const char* scene = app::option("--scene")) {
        g.model.starts_programs = false;
        scene_make(&g.model, scene);
        return;
    }
    const char* program = app::option("--claude");
    if (program) format(g.model.claude, sizeof(g.model.claude), "%s", program);
    g.model.starts_programs = !app::unattended() || program;
    char path[700] = "";
    if (const char* folder = app::option("--data")) {
        os::dir_create(folder);
        format(path, sizeof(path), "%s/session.txt", folder);
    } else if (!app::unattended()) {
        Scratch scratch;
        format(path, sizeof(path), "%s/orbit2", os::user_data_dir(scratch.arena));
        os::dir_create(path);
        format(path, sizeof(path), "%s/orbit2/session.txt", os::user_data_dir(scratch.arena));
    }
    model_init(&g.model, path[0] ? path : nullptr);
    if (Repo* r = current_repo()) g.focus = r->count ? r->chats[r->current] : k_none;
}

void frame(void*) {
    do_what_was_asked();
    model_update(&g.model);
    commands();
    ui::Style root;
    root.w = root.h = ui::grow();
    root.bg = ui::theme().bg;
    ui::begin(root, ui::make_id("all"), "root");
    top_bar();
    Repo* r = current_repo();
    if (!r) empty_page("Apri la cartella di un repository", k_open);
    else if (!r->count) empty_page(ui::frame_str(r->name), k_new_chat);
    else show_repo(r);
    ui::end();
    questions();
    say_title();
}

bool can_close(void*) {
    if (!how_many_work() || g.ask == State::Ask::Quit) return !how_many_work();
    ask(State::Ask::Quit, 0);
    return false;
}

void session_ending(void*) { model_save_now(&g.model); }

void shutdown(void*) {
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
    desc.init = init;
    desc.frame = frame;
    desc.can_close = can_close;
    desc.session_ending = session_ending;
    desc.shutdown = shutdown;
    return run(desc);
}
