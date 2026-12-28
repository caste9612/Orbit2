#include "resume.h"

#include "celere/core/parse.h"
#include "claude_files.h"
#include "clock.h"

#include <algorithm>
#include <atomic>
#include <cmath>

namespace orbit {
namespace {

constexpr u32 k_most_past = 300;
constexpr f32 k_row = 46;

struct Past {
    char folder[900] = "", sessions[700] = ""; // those that are read
    char wanted[900] = "";                     // the folder asked for while another one was being read
    JobHandle reading;
    bool going = false, ready = false;
    std::atomic<bool> stop = false; // nobody waits for it any more
    PastChat next[k_most_past]; // the job's, while it is going...
    std::atomic<u32> next_count = 0; // ...but for the first ones, which are finished
    PastChat chats[k_most_past]; // the last one first
    u32 count = 0;
    char words[128] = "";
    ui::ListState rows; // that selected is the one that Enter would choose
    bool opens = false, invented = false;
};
Past g;

// The names are written again and again as a conversation goes on: they are in its last part, however long it is. If they are
// not (the last thing it did was to read something very long) a larger part is read.
void read_last_part(const char* path, PastChat* chat) {
    os::FileIn file = os::file_in_open(path);
    if (!file.handle) return;
    for (u64 part = CELERE_KB(96);; part *= 16) {
        Scratch scratch;
        const u64 from = file.size > part ? file.size - part : 0;
        const usize size = static_cast<usize>(file.size - from);
        char* text = static_cast<char*>(arena_push(scratch.arena, max_of<usize>(size, 1), 1));
        if (!os::file_in_read(&file, from, text, size)) break;
        Str rest(text, size), line;
        if (from) next_line(&rest, &line); // half a line
        while (next_line(&rest, &line)) past_line(chat, line);
        if (chat->title[0] || chat->asked[0] || !from || part > CELERE_MB(8)) break;
    }
    os::file_in_close(&file);
}

// Another Claude Code may be in one of them: in a terminal, in another Orbit. Each says it in a file with the number of its
// process, which stays there when the process ends badly.
constexpr u32 k_most_open = 64;
u32 find_open_ones(char (*sessions)[40]) {
    Scratch scratch;
    u32 count = 0;
    const os::DirList list = os::dir_list(g.sessions, scratch.arena);
    for (u32 i = 0; i < list.count && count < k_most_open; ++i) {
        const Str name = list.entries[i].name;
        i64 process = 0;
        if (name.len < 6 || !str_eq(Str(name.ptr + name.len - 5, 5), ".json") || parse_i64(Str(name.ptr, name.len - 5), &process) != name.len - 5) continue;
        char path[1000];
        format(path, sizeof(path), "%s/%s", g.sessions, name);
        Str text;
        ClaudeNote note;
        if (!os::file_read(path, scratch.arena, &text) || !claude_note_read(text, &note)) continue;
        os::ProcessWatch watch = os::process_watch(static_cast<u32>(process));
        os::ProcessUse use;
        if (os::process_use(watch, &use) && use.running) format(sessions[count++], 40, "%s", note.session);
        os::process_unwatch(&watch);
    }
    return count;
}

// The last ones first, a few at a time: each few are shown as soon as they are read. A file that nobody has opened since the
// computer was started is first read by who guards it, and then hundreds of them take seconds.
void read_past(void*) {
    Scratch scratch;
    char open[k_most_open][40];
    const u32 open_count = find_open_ones(open);
    const os::DirList list = os::dir_list(g.folder, scratch.arena);
    std::sort(list.entries, list.entries + list.count, [](const os::DirEntry& a, const os::DirEntry& b) { return a.modified > b.modified; });
    u32 count = 0, few = 16;
    for (u32 at = 0; at < list.count && count < k_most_past && !g.stop; few = 48) {
        const u32 first = count;
        for (; at < list.count && count < min_of(first + few, k_most_past); ++at) {
            const os::DirEntry& e = list.entries[at];
            if (e.is_dir || e.name.len != 42 || !str_eq(Str(e.name.ptr + 36, 6), ".jsonl") || !is_session_id(Str(e.name.ptr, 36))) continue;
            PastChat* chat = new (&g.next[count++]) PastChat();
            format(chat->session, sizeof(chat->session), "%s", Str(e.name.ptr, 36));
            chat->when = e.modified;
            for (u32 i = 0; i < open_count; ++i) chat->elsewhere = chat->elsewhere || str_eq(open[i], chat->session);
        }
        parallel_for(count - first, 2, [first](u32 begin, u32 end, u32) {
            for (u32 i = first + begin; i < first + end; ++i) {
                char path[1000];
                format(path, sizeof(path), "%s/%s.jsonl", g.folder, g.next[i].session);
                read_last_part(path, &g.next[i]);
            }
        });
        u32 kept = first;
        for (u32 i = first; i < count; ++i)
            if (g.next[i].title[0] || g.next[i].asked[0]) g.next[kept++] = g.next[i]; // else nothing was ever said there
        count = kept;
        g.next_count = count;
        app::request_frame();
    }
}

bool is_open(const Model& m, const char* session) {
    for (u32 r = 0; r < m.count; ++r)
        for (u32 c = 0; c < m.repos[r].count; ++c)
            if (str_eq(m.chats[m.repos[r].chats[c]].session, session)) return true;
    return false;
}

bool answers(const PastChat& chat, Str words) { // every word, wherever it is
    while (words.len) {
        usize end = 0;
        while (end < words.len && words.ptr[end] != ' ') ++end;
        const Str word(words.ptr, end);
        if (word.len && !str_has(chat.title, word, Case::Any) && !str_has(chat.asked, word, Case::Any)) return false;
        words = Str(words.ptr + min_of(end + 1, words.len), words.len - min_of(end + 1, words.len));
    }
    return true;
}

void one_past(u32 at, const PastChat& chat) {
    const ui::Theme& t = ui::theme();
    const bool lit = static_cast<i32>(at) == g.rows.selected;
    char time[40], spoken[460];
    if (chat.elsewhere) format(time, sizeof(time), "aperta altrove");
    else time_ago(chat.when, time);
    const Str title = chat.title[0] ? Str(chat.title) : Str(chat.asked);
    format(spoken, sizeof(spoken), "%s, %s", title, time);
    ui::list_row(at, {.id = hash_str(chat.session), .pad = ui::pad(12, 0), .gap = 14, .cut = false, .bg = lit ? t.control_hover : ui::Color{}, .name = ui::frame_str(spoken), .kind = "past"});
    ui::Style words;
    words.w = ui::grow();
    words.gap = 2;
    words.clip = true;
    ui::begin(words, 0, "words");
    ui::TextStyle name;
    name.ellipsis = true;
    name.font = t.font_medium;
    ui::text(title, name);
    ui::TextStyle small = ui::status_style();
    small.ellipsis = true;
    if (chat.title[0] && chat.asked[0]) ui::textf(small, "> %s", chat.asked);
    ui::end();
    ui::text(ui::frame_str(time), ui::status_style());
}

void begin_reading() {
    format(g.folder, sizeof(g.folder), "%s", g.wanted);
    g.wanted[0] = 0;
    g.next_count = 0;
    g.stop = false;
    g.ready = g.ready || !g.folder[0];
    g.going = g.folder[0] != 0;
    if (g.going) g.reading = job_start(read_past, nullptr);
}

} // namespace

void resume_ask(const Model& m, u32 repo) {
    g.opens = true;
    g.words[0] = 0;
    g.rows = {};
    app::request_frame();
    if (g.invented) return;
    char name[256], folder[900] = "";
    if (claude_folder_name(m.repos[repo].folder, name, sizeof(name))) format(folder, sizeof(folder), "%s/projects/%s", m.config, name);
    const bool other = !str_eq(folder, g.folder);
    if (other) {
        g.count = 0;
        g.ready = false;
    }
    if (g.going && !other && !g.stop) return;
    if (!g.sessions[0]) format(g.sessions, sizeof(g.sessions), "%s/sessions", m.config); // (always the same: the job may be reading it)
    format(g.wanted, sizeof(g.wanted), "%s", folder);
    if (g.going) g.stop = true; // it begins when that one has ended
    else begin_reading();
}

bool resume_dialog(const Model& m, f32 height, PastChat* out) {
    if (g.going) {
        const bool done = job_done(g.reading);
        if (!g.stop && (done || !g.ready)) { // (a list that was read before stays as it is until the new one is whole)
            g.count = g.next_count;
            std::memcpy(static_cast<void*>(g.chats), g.next, sizeof(PastChat) * g.count);
        }
        g.going = !done;
        if (done && g.stop) begin_reading();
        else g.ready = g.ready || done;
    }
    if (g.opens) ui::open_dialog("resume");
    if (!ui::begin_dialog("resume", "Riprendi una chat", {.width = 620, .can_leave = true})) {
        g.opens = false;
        return false;
    }
    const ui::Theme& t = ui::theme();
    const u64 field = ui::make_id("##words");
    if (g.opens || !ui::focus()) ui::set_focus(field, true); // a click on nothing takes it away: one goes on writing, and with the arrows
    g.opens = false;
    ui::text_field("##words", g.words, sizeof(g.words), "Cerca");

    u32* found = static_cast<u32*>(ui::frame_alloc(sizeof(u32) * k_most_past, alignof(u32)));
    u32 count = 0;
    for (u32 i = 0; i < g.count; ++i)
        if (answers(g.chats[i], g.words) && !is_open(m, g.chats[i].session)) found[count++] = i;
    ui::Style place;
    place.w = ui::grow();
    place.h = ui::px(k_row * clamp(std::floor((height - 160) / k_row), 2.0f, 8.0f));
    place.bg = t.well;
    ui::begin_list("Conversazioni##list", count, k_row, &g.rows, place, {.field = field, .hover = t.control});
    for (u32 i = g.rows.first; i < g.rows.last; ++i) one_past(i, g.chats[found[i]]);
    if (!count && g.ready) {
        ui::Style none;
        none.pad = ui::pad(12, 14);
        ui::begin(none, 0, "none");
        ui::TextStyle words;
        words.color = t.text_muted;
        ui::text(g.words[0] ? "Nessuna con queste parole" : "Nessuna conversazione vecchia in questo repository", words);
        ui::end();
    }
    ui::end_list();
    const i32 chosen = g.rows.entered >= 0 ? g.rows.entered : g.rows.clicked >= 0 ? g.rows.clicked : ui::dialog_key(Key::Enter) ? g.rows.selected : -1;
    if (chosen >= 0) {
        *out = g.chats[found[chosen]];
        ui::close_dialog();
    }
    ui::end_dialog();
    return chosen >= 0;
}

void resume_close() {
    g.stop = true;
    if (g.going) job_wait(g.reading);
    g.going = false;
}

void resume_invent(const PastChat* chats, u32 count) {
    g.count = min_of(count, k_most_past);
    for (u32 i = 0; i < g.count; ++i) g.chats[i] = chats[i];
    g.ready = g.invented = true;
}

} // namespace orbit
