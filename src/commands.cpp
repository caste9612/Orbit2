#include "commands.h"

namespace orbit {

ui::Command k_new_chat = {"Nuova &chat", ui::Icon::Add, {Key::N, Mod_Ctrl | Mod_Shift}};
ui::Command k_new_shell = {.label = "Nuovo &terminal", .icon = ui::Icon::Terminal, .keys = {Key::T, Mod_Ctrl | Mod_Shift}};
ui::Command k_open = {"&Apri una cartella\xE2\x80\xA6", ui::Icon::Folder, {Key::O, Mod_Ctrl | Mod_Shift}};
ui::Command k_first = {.label = "Porta da Orbit &1\xE2\x80\xA6", .icon = ui::Icon::Import}; // only where that one was: it is not in the list of the keys
ui::Command k_one = {.label = "&Una chat alla volta", .icon = ui::Icon::Fit, .keys = {Key::F11}};
ui::Command k_arrange = {.label = "&Layout delle chat", .icon = ui::Icon::Grid, .keys = {Key::L, Mod_Ctrl | Mod_Shift}};
ui::Command k_next = {.label = "Repository &successivo", .icon = ui::Icon::ArrowRight, .keys = {Key::Tab, Mod_Ctrl}};
ui::Command k_previous = {.label = "Repository &precedente", .icon = ui::Icon::ArrowLeft, .keys = {Key::Tab, Mod_Ctrl | Mod_Shift}};
ui::Command k_resume = {"&Resume chat\xE2\x80\xA6", ui::Icon::Refresh, {Key::R, Mod_Ctrl | Mod_Shift}};
ui::Command k_rename = {"R&inomina", ui::Icon::Edit, {Key::F2, 0}};
ui::Command k_waiting = {"&Vai a chi ti aspetta", ui::Icon::Bell, {Key::J, Mod_Ctrl | Mod_Shift}};
ui::Command k_to_left = {.label = "Alla chat di sinistra", .keys = {Key::Left, Mod_Alt}};
ui::Command k_to_right = {.label = "Alla chat di destra", .keys = {Key::Right, Mod_Alt}};
ui::Command k_to_above = {.label = "Alla chat di sopra", .keys = {Key::Up, Mod_Alt}};
ui::Command k_to_below = {.label = "Alla chat di sotto", .keys = {Key::Down, Mod_Alt}};
ui::Command k_all = {"&Tutte le chat", ui::Icon::List, {Key::A, Mod_Ctrl | Mod_Shift}};
ui::Command k_reading = {"Leggi la c&hat", ui::Icon::Eye, {Key::D, Mod_Ctrl | Mod_Shift}}; // and back to its terminal
ui::Command k_away = {"In una &finestra sua", ui::Icon::Detach, {Key::W, Mod_Ctrl | Mod_Shift}}; // the chat in front; from there, back in its place
ui::Command k_git = {"&Git", ui::Icon::Branch, {Key::G, Mod_Ctrl | Mod_Shift}};
ui::Command k_commit = {"Co&mmit", ui::Icon::Check, {Key::K, Mod_Ctrl | Mod_Shift}};
ui::Command k_beside = {"Scratch&pad", ui::Icon::Edit, {Key::E, Mod_Ctrl | Mod_Shift}};
ui::Command k_run = {"Run / Stop", ui::Icon::Play, {Key::F5, Mod_Ctrl}}; // what the play button says
ui::Command k_find = {"&Cerca nel file", ui::Icon::Search, {Key::F, Mod_Ctrl}}; // or in the notes: whichever is in front
ui::Command k_replace = {"S&ostituisci nel file", ui::Icon::Edit, {Key::H, Mod_Ctrl}};
ui::Command k_line = {.label = "Vai alla ri&ga", .keys = {Key::G, Mod_Ctrl}};
ui::Command k_read = {.label = "Leggi come &pagina", .icon = ui::Icon::Eye, .keys = {Key::V, Mod_Ctrl | Mod_Shift}}; // a Markdown; and back to its text
ui::Command k_again = {.label = "Ricarica la pagina", .icon = ui::Icon::Refresh, .keys = {Key::F5}}; // an HTML, or a site
ui::Command k_wrap = {.label = "Righe lunghe a ca&po", .keys = {Key::Z, Mod_Alt}};
ui::Command k_change_next = {.label = "Alle righe cambiate &dopo", .icon = ui::Icon::ArrowDown, .keys = {Key::F7}, .repeats = true}; // in a file
ui::Command k_change_before = {.label = "Alle righe cambiate p&rima", .icon = ui::Icon::ArrowUp, .keys = {Key::F7, Mod_Shift}, .repeats = true};
ui::Command k_close = {"Chiudi il fi&le", ui::Icon::Close, {Key::W, Mod_Ctrl}};
ui::Command k_search = {"Cerca nei &file", ui::Icon::Search, {Key::F, Mod_Ctrl | Mod_Shift}};
ui::Command k_search_name = {"Cerca un file per n&ome", ui::Icon::File, {Key::P, Mod_Ctrl | Mod_Shift}};
ui::Command k_settings = {"S&ettings\xE2\x80\xA6", ui::Icon::Adjust, {Key::Comma, Mod_Ctrl}};
ui::Command k_quiet = {.label = "Non dist&urbare", .icon = ui::Icon::BellOff}; // no notice of anything, until it is taken away
ui::Command k_send = {"&Manda alla chat", ui::Icon::ArrowRight, {Key::Enter, Mod_Ctrl}}; // while one is in the notes
ui::Command k_save = {"&Salva", ui::Icon::Save, {Key::S, Mod_Ctrl}};                       // in a file, or in the notes

namespace {

using In = CommandEntry::Terminal;
constexpr const char* k_words[k_commands] = { // in the session: they never change
    "new-chat", "new-terminal", "resume", "waiting", "all", "read-chat", "rename", "one", "arrange", "left", "right", "above", "below", "window", "open", "next", "previous", "run", "git", "commit", "search-name", "search", "notes", "send", "save", "close-file", "find", "replace", "line", "change-next", "change-before", "page", "reload", "wrap", "settings", "quiet"};

} // namespace

const CommandEntry k_entries[k_commands] = {
    {&k_new_chat, CommandGroup::Chats, In::Leaves},
    {&k_new_shell, CommandGroup::Chats, In::Leaves},
    {&k_resume, CommandGroup::Chats, In::Leaves},
    {&k_waiting, CommandGroup::Chats, In::Leaves},
    {&k_all, CommandGroup::Chats, In::Leaves},
    {&k_reading, CommandGroup::Chats, In::Leaves},
    {&k_rename, CommandGroup::Chats, In::LeavesIfAsked},
    {&k_one, CommandGroup::Chats, In::Leaves},
    {&k_arrange, CommandGroup::Chats, In::Leaves},
    {&k_to_left, CommandGroup::Chats, In::Leaves},
    {&k_to_right, CommandGroup::Chats, In::Leaves},
    {&k_to_above, CommandGroup::Chats, In::Leaves},
    {&k_to_below, CommandGroup::Chats, In::Leaves},
    {&k_away, CommandGroup::Chats, In::Leaves},
    {&k_open, CommandGroup::Repository, In::Leaves},
    {&k_next, CommandGroup::Repository, In::Leaves},
    {&k_previous, CommandGroup::Repository, In::Leaves},
    {&k_run, CommandGroup::Repository, In::Leaves},
    {&k_git, CommandGroup::Repository, In::Leaves},
    {&k_commit, CommandGroup::Repository, In::Leaves},
    {&k_search_name, CommandGroup::Repository, In::Leaves},
    {&k_search, CommandGroup::Repository, In::Leaves},
    {&k_beside, CommandGroup::Files, In::Leaves},
    {&k_send, CommandGroup::Files, In::Has},
    {&k_save, CommandGroup::Files, In::Has},
    {&k_close, CommandGroup::Files, In::Has},
    {&k_find, CommandGroup::Files, In::Has},
    {&k_replace, CommandGroup::Files, In::Has},
    {&k_line, CommandGroup::Files, In::Has},
    {&k_change_next, CommandGroup::Files, In::Has},
    {&k_change_before, CommandGroup::Files, In::Has},
    {&k_read, CommandGroup::Files, In::Has},
    {&k_again, CommandGroup::Files, In::Has},
    {&k_wrap, CommandGroup::Files, In::Has},
    {&k_settings, CommandGroup::Window, In::Leaves},
    {&k_quiet, CommandGroup::Window, In::Leaves},
};

const KeyOwner* command_owners() {
    static KeyOwner owners[k_commands];
    if (!owners[0].now) // the first time the keys are those written above
        for (u32 i = 0; i < k_commands; ++i) owners[i] = {k_words[i], &k_entries[i].command->keys, k_entries[i].command->keys};
    return owners;
}

void commands_name(const ui::Command& c, char (&out)[64]) {
    usize at = 0;
    for (const char* p = c.label; *p && at + 1 < sizeof(out); ++p)
        if (*p != '&') out[at++] = *p;
    if (at > 3 && Str(out + at - 3, 3).ptr[0] == '\xE2') at -= 3; // the three dots
    out[at] = 0;
}

void commands_choose(const KeyChoices& c) { keys_apply(c, command_owners(), k_commands); }

const ui::Keys* commands_kept(bool renames, u32* count) {
    constexpr ui::Keys k_always[] = {{Key::F12, 0}, {Key::F12, Mod_Ctrl}, {Key::Num1, Mod_Ctrl}, {Key::Num2, Mod_Ctrl}, {Key::Num3, Mod_Ctrl}, {Key::Num4, Mod_Ctrl},
                                     {Key::Num5, Mod_Ctrl}, {Key::Num6, Mod_Ctrl}, {Key::Num7, Mod_Ctrl}, {Key::Num8, Mod_Ctrl}, {Key::Num9, Mod_Ctrl},
                                     {Key::Plus, Mod_Ctrl}, {Key::Minus, Mod_Ctrl}, {Key::Num0, Mod_Ctrl}};
    constexpr u32 k_fixed = CELERE_ARRAY_COUNT(k_always);
    ui::Keys* const kept = static_cast<ui::Keys*>(ui::frame_alloc((k_fixed + k_commands) * sizeof(ui::Keys)));
    u32 n = 0;
    for (const ui::Keys& k : k_always) kept[n++] = k;
    for (const CommandEntry& e : k_entries)
        if (e.command->keys.key != Key::Unknown && (e.terminal == In::Leaves || (renames && e.terminal == In::LeavesIfAsked))) kept[n++] = e.command->keys;
    *count = n;
    return kept;
}

Str with_keys(Str words, const ui::Command& c) {
    if (c.keys.key == Key::Unknown) return ui::frame_str(words);
    Scratch scratch;
    return ui::frame_str(push_strf(scratch.arena, "%s (%s)", words, ui::keys_text(c.keys)));
}

} // namespace orbit
