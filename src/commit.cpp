#include "commit.h"

#include "git_hands.h"
#include "git_start.h"
#include "notifying.h"
#include "said.h"
#include "talk_line.h"
#include "wrote.h"

namespace orbit {
namespace {

constexpr i32 k_none = -2; // no chat, and not those of none either

struct Tick { // what the user has said of a file
    u64 path = 0;
    bool on = false;
};

// What was being written for a commit, in a repository one has gone away from.
struct Left {
    char repository[600] = ""; // empty: nothing
    char message[400] = "", problem[400] = "", suggested[128] = "";
    Arena arena;
    Tick* ticks = nullptr;
    u32 tick_count = 0;
    i32 first = k_none;
    bool first_known = false;
};

Left g_left[k_most_repos];

struct State {
    Commit c;
    u32 next_left = 0;
    bool in_sight = false; // how it ends is seen where it was asked
    bool closing = false;
    Arena files_arena, ticks_arena, work_arena;
    Tick* ticks = nullptr;
    u32 tick_count = 0, tick_room = 0;
    u32 changed = 0;     // another number at each tick
    i32 first = k_none;  // the chat whose files are ticked from the beginning: the one the user was in
    bool first_known = false;
    char suggested[128] = ""; // the message, if the user has not written another
    u64 made_of = 0;     // what the rows are of

    // the work
    Str list, fresh; // the paths that go in, and those of them that git does not know: each ends with a zero
    Said said; // by git
    u32 paths = 0;
    char before[44] = ""; // the commit one was at
    char list_in[800] = "", fresh_in[800] = "", message_in[800] = "", folder[800] = "";
    bool listed = false;
    JobHandle job;
    os::Command* command = nullptr;
    u32 answered = 0;
};
State g;

const Tick* tick_of(Str path) {
    const u64 key = hash_str(path);
    for (u32 i = 0; i < g.tick_count; ++i)
        if (g.ticks[i].path == key) return &g.ticks[i];
    return nullptr;
}

void set_tick(Str path, bool on) {
    ++g.changed;
    if (const Tick* there = tick_of(path)) {
        g.ticks[there - g.ticks].on = on;
        return;
    }
    if (g.tick_count == g.tick_room) {
        if (!g.ticks_arena.base) g.ticks_arena = arena_create(CELERE_MB(16));
        const u32 room = max_of(g.tick_room * 2, 64u);
        Tick* wider = push_array<Tick>(&g.ticks_arena, room);
        for (u32 i = 0; i < g.tick_count; ++i) wider[i] = g.ticks[i];
        g.ticks = wider;
        g.tick_room = room;
    }
    g.ticks[g.tick_count++] = {hash_str(path), on};
}

void forget_ticks() {
    if (g.ticks_arena.base) arena_reset(&g.ticks_arena);
    g.ticks = nullptr;
    g.tick_count = g.tick_room = 0;
    ++g.changed;
}

void leave_it() {
    Left* to = nullptr;
    for (Left& l : g_left)
        if (str_eq(l.repository, g.c.repository)) to = &l;
    for (u32 i = 0; i < k_most_repos && !to; ++i)
        if (!g_left[i].repository[0]) to = &g_left[i];
    if (!to) to = &g_left[g.next_left++ % k_most_repos];
    format(to->repository, sizeof(to->repository), "%s", g.c.repository);
    format(to->message, sizeof(to->message), "%s", g.c.message);
    format(to->problem, sizeof(to->problem), "%s", g.c.problem);
    format(to->suggested, sizeof(to->suggested), "%s", g.suggested);
    to->first = g.first;
    to->first_known = g.first_known;
    to->tick_count = g.tick_count;
    if (!g.tick_count) return;
    if (!to->arena.base) to->arena = arena_create(CELERE_MB(16));
    arena_reset(&to->arena);
    to->ticks = push_array<Tick>(&to->arena, g.tick_count);
    std::memcpy(static_cast<void*>(to->ticks), g.ticks, sizeof(Tick) * g.tick_count);
}

bool take_it_up(Str repository) { // as it was left
    for (Left& l : g_left) {
        if (!l.repository[0] || !str_eq(l.repository, repository)) continue;
        format(g.c.message, sizeof(g.c.message), "%s", l.message);
        format(g.c.problem, sizeof(g.c.problem), "%s", l.problem);
        format(g.suggested, sizeof(g.suggested), "%s", l.suggested);
        g.first = l.first;
        g.first_known = l.first_known;
        if (l.tick_count) {
            if (!g.ticks_arena.base) g.ticks_arena = arena_create(CELERE_MB(16));
            g.ticks = push_array<Tick>(&g.ticks_arena, l.tick_count);
            g.tick_count = g.tick_room = l.tick_count;
            std::memcpy(static_cast<void*>(g.ticks), l.ticks, sizeof(Tick) * l.tick_count);
        }
        l.repository[0] = 0;
        return true;
    }
    return false;
}

// The name of the chat all of whose files these are, and nobody else's: what one would write. Empty: it is not one's.
Str name_of_it(const Model& m) {
    i32 whose = k_none;
    for (u32 i = 0; i < g.c.count; ++i) {
        if (!g.c.files[i].on) continue;
        if (whose != k_none && whose != g.c.files[i].chat) return {};
        whose = g.c.files[i].chat;
    }
    if (whose < 0) return {};
    const Chat& chat = m.chats[whose];
    return chat.own[0] ? Str(chat.own) : Str(chat.name);
}

void make_rows(const Model& m, const Repo& r) {
    const GitNews& news = files_news(r.files);
    if (!g.files_arena.base) g.files_arena = arena_create(CELERE_MB(64));
    arena_reset(&g.files_arena);
    Commit& c = g.c;
    c.known = true;
    c.files = push_array<CommitFile>(&g.files_arena, max_of(news.count, 1u));
    c.count = news.count;
    bool of_first = false, of_one = true;
    for (u32 i = 0; i < news.count; ++i) {
        const FileChange& f = news.files[i];
        const Str path = push_str_copy(&g.files_arena, f.path);
        c.files[i] = {path, f.change, f.added, f.removed, whose_file(m, r, f.path), false};
        of_first |= c.files[i].chat == g.first;
        of_one &= c.files[i].chat == c.files[0].chat;
    }
    if (!g.first_known) { // decided once: another file that comes does not take the ticks away from these
        g.first_known = true;
        if (!of_first) g.first = c.count && of_one ? c.files[0].chat : k_none;
    }
    c.ticked = 0;
    for (u32 i = 0; i < c.count; ++i) {
        const Tick* tick = tick_of(c.files[i].path);
        c.files[i].on = c.files[i].change != Change::Conflict && (tick ? tick->on : c.files[i].chat == g.first);
        c.ticked += c.files[i].on;
    }
    i32 chats[k_most_in_repo];
    for (u32 i = 0; i < r.count; ++i) chats[i] = static_cast<i32>(r.chats[i]);
    c.rows = push_array<CommitRow>(&g.files_arena, c.count * 2 + 1);
    c.row_count = commit_rows(c.files, c.count, chats, r.count, c.rows);
    if (!c.message[0] || str_eq(c.message, g.suggested)) {
        format(g.suggested, sizeof(g.suggested), "%s", name_of_it(m));
        format(c.message, sizeof(c.message), "%s", g.suggested);
    }
}

// ---- the work ----------------------------------------------------------------------------------------------

void write_lists(void*) {
    g.listed = os::dir_create(g.folder) && os::file_write(g.list_in, g.list.ptr, g.list.len) && os::file_write(g.fresh_in, g.fresh.ptr, g.fresh.len) &&
               os::file_write(g.message_in, g.c.message, std::strlen(g.c.message));
}

void work_ends(const char* problem) {
    if (g.command) os::command_close(g.command);
    g.command = nullptr;
    const char* const files[] = {g.list_in, g.fresh_in, g.message_in};
    for (const char* file : files)
        if (file[0]) os::file_delete(file);
    g.c.work = CommitWork::None;
    app::request_frame();
    if (!problem) return;
    format(g.c.problem, sizeof(g.c.problem), "%s", problem);
    if (g.in_sight || g.closing) return;
    char text[600]; // one would believe it done
    format(text, sizeof(text), "%s: il commit non \xC3\xA8 riuscito. %s", path_name(g.c.repository), problem);
    ui::toast(text, ui::TagKind::Error, 9);
    notifying_git(g.c.repository, problem);
}

void start(CommitWork what) {
    char arguments[2400];
    if (what == CommitWork::Adding) format(arguments, sizeof(arguments), "--literal-pathspecs add --intent-to-add --pathspec-from-file=\"%s\" --pathspec-file-nul", g.fresh_in);
    else format(arguments, sizeof(arguments), "--literal-pathspecs commit --only --pathspec-from-file=\"%s\" --pathspec-file-nul --file=\"%s\"", g.list_in, g.message_in);
    g.c.work = what;
    g.said.clear();
    g.command = git_start(g.c.repository, arguments);
    if (!g.command) work_ends("git non parte");
}

void work_goes_on(Repo* r) {
    if (g.c.work == CommitWork::Saving) { // what is open and not saved is saved before: what goes in is what one sees
        if (!r) return work_ends("Il repository non \xC3\xA8 pi\xC3\xB9 aperto");
        for (usize at = 0; r->sheets && at < g.list.len;) {
            const Str path(g.list.ptr + at);
            const Hold held = sheets_saved(r->sheets, path);
            if (held == Hold::Waits) return; // (the end of a save gives a frame)
            if (held == Hold::No) {
                char text[700];
                format(text, sizeof(text), "%s ha modifiche che non sono salvate: prima scegli quali tenere", path);
                return work_ends(text);
            }
            at += path.len + 1;
        }
        g.c.work = CommitWork::Listing;
        g.job = job_start(write_lists, nullptr);
        return;
    }
    if (g.c.work == CommitWork::Listing) {
        if (!job_done(g.job)) return;
        if (!g.listed) return work_ends("Non si riesce a scrivere su disco");
        return start(g.fresh.len ? CommitWork::Adding : CommitWork::Committing);
    }
    if (g.c.work == CommitWork::Looking) {
        if (r && r->files && files_answered(r->files) == g.answered) return;
        g.c.work = CommitWork::None;
        return;
    }
    Scratch scratch;
    Str* lines = nullptr;
    const u32 count = os::command_lines(g.command, scratch.arena, &lines);
    for (u32 i = 0; i < count; ++i) g.said.add(lines[i]);
    i32 code = 0;
    if (!os::command_ended(g.command, &code)) return;
    if (code) {
        const Str why = commit_problem(g.said.all());
        char text[400];
        format(text, sizeof(text), "%s", why.len ? why : Str("git non ha fatto il commit"));
        return work_ends(text);
    }
    if (g.c.work == CommitWork::Adding) {
        os::command_close(g.command);
        return start(CommitWork::Committing);
    }
    work_ends(nullptr);
    hand_committed(g.c.repository, g.before, g.paths);
    forget_ticks();
    g.first = k_none; // the others wait to be chosen
    g.c.message[0] = g.suggested[0] = 0;
    if (r && r->files) {
        g.answered = files_answered(r->files);
        g.c.work = CommitWork::Looking;
        files_ask_again(r->files);
    }
}

} // namespace

// Which chat it is of: the one that is writing it now; else the one whose conversation says so last; else one that has it
// among those of its last turn.
i32 whose_file(const Model& m, const Repo& r, Str path) {
    i32 touched = -1;
    for (u32 i = 0; i < r.count; ++i) {
        const Talk* talk = chat_talk(m.chats[r.chats[i]]);
        char inside[520];
        for (u32 f = 0; talk && f < talk->count; ++f) {
            if (!path_inside(r.folder, talk->files[f].path, inside, sizeof(inside)) || !str_eq(inside, path)) continue;
            if (talk->files[f].writing() && chat_works(m.chats[r.chats[i]])) return static_cast<i32>(r.chats[i]); // (one that was cut writes no more)
            if (touched < 0) touched = static_cast<i32>(r.chats[i]);
        }
    }
    const i32 wrote = wrote_by(path);
    return wrote >= 0 ? wrote : touched;
}

u32 whose_update(const Model& m, const Repo& r) {
    if (!r.files || files_reading(r.files)) return 0;
    const u32 answered = files_answered(r.files);
    u64 of = hash_bytes(&answered, sizeof(answered));
    for (u32 i = 0; i < r.count; ++i) {
        const Talk* talk = chat_talk(m.chats[r.chats[i]]);
        if (!talk || !talk->count) continue;
        const u32 now[] = {i, talk->count, talk->files[0].writing()};
        of = hash_str(talk->files[0].path, hash_bytes(now, sizeof(now), of));
    }
    const u32 read = app::capturing() ? 1 : wrote_update(m, r, static_cast<u32>(of));
    if (!read) return 0;
    of = hash_bytes(&read, sizeof(read), of);
    return max_of(static_cast<u32>(of ^ (of >> 32)), 1u);
}

const Commit& commit_now() { return g.c; }

bool commit_on(const Repo& r) { return g.c.on && str_eq(g.c.repository, r.folder); }

void commit_begin(const Repo& r, i32 chat) {
    if (g.c.work != CommitWork::None && g.c.work != CommitWork::Looking) return;
    char message[sizeof(g.c.message)] = "";
    const bool same = commit_on(r);
    if (same && !str_eq(g.c.message, g.suggested)) format(message, sizeof(message), "%s", g.c.message); // other files, but what is written stays
    if (g.c.on && !same) leave_it();
    g.c.work = CommitWork::None;
    commit_end();
    g.c.on = true;
    format(g.c.repository, sizeof(g.c.repository), "%s", r.folder);
    format(g.c.message, sizeof(g.c.message), "%s", message);
    app::request_frame();
    if (!same && take_it_up(r.folder) && chat == k_chat_here) return;
    forget_ticks();
    g.first_known = false;
    g.first = chat != k_chat_here ? chat : r.count ? static_cast<i32>(r.chats[r.current]) : k_none;
}

void commit_end() {
    if (g.c.work != CommitWork::None && g.c.work != CommitWork::Looking) return; // it is told how it ends
    g.c = Commit{};
    g.first = k_none;
    g.first_known = false;
    g.suggested[0] = 0;
    g.made_of = 0;
    forget_ticks();
    app::request_frame();
}

void commit_update(Model* m) {
    if (!g.c.on) return;
    Repo* r = nullptr;
    for (u32 i = 0; i < m->count; ++i)
        if (str_eq(m->repos[i].folder, g.c.repository)) r = &m->repos[i];
    g.in_sight = r && !m->all && r == &m->repos[m->current] && r->git;
    if (g.c.work != CommitWork::None) work_goes_on(r);
    if (!r) return commit_end();
    if (g.c.work != CommitWork::None || m->all || r != &m->repos[m->current] || !r->files || files_reading(r->files)) return;
    const u32 read = whose_update(*m, *r);
    if (!read) return;
    const u32 more[] = {read, g.changed};
    const u64 of = hash_bytes(more, sizeof(more));
    if (of == g.made_of) return;
    g.made_of = of;
    make_rows(*m, *r);
    if (!g.c.count) commit_end(); // a chat has committed it, or it was the last of it
}

void commit_tick(Str path, bool on) {
    set_tick(path, on);
    app::request_frame();
}

void commit_tick_chat(i32 chat, bool on) {
    for (u32 i = 0; i < g.c.count; ++i)
        if (g.c.files[i].chat == chat) set_tick(g.c.files[i].path, on);
    app::request_frame();
}

char* commit_message(usize* capacity) {
    *capacity = sizeof(g.c.message);
    return g.c.message;
}

bool commit_can() { return g.c.on && g.c.work == CommitWork::None && g.c.ticked && str_trim(g.c.message).len; }

void commit_go(const Model& m, const Repo& r) {
    if (!commit_can() || !commit_on(r) || app::capturing() || !m.notes_in[0]) return;
    if (!g.work_arena.base) g.work_arena = arena_create(CELERE_MB(64));
    arena_reset(&g.work_arena);
    usize length = 0, fresh = 0;
    for (u32 i = 0; i < g.c.count; ++i) length += g.c.files[i].on ? g.c.files[i].path.len + 1 : 0;
    char* list = push_array<char>(&g.work_arena, length);
    char* unknown = push_array<char>(&g.work_arena, length);
    length = 0;
    g.paths = 0;
    for (u32 i = 0; i < g.c.count; ++i) {
        const CommitFile& f = g.c.files[i];
        if (!f.on) continue;
        ++g.paths;
        std::memcpy(list + length, f.path.ptr, f.path.len);
        list[length + f.path.len] = 0;
        length += f.path.len + 1;
        if (f.change != Change::New) continue;
        std::memcpy(unknown + fresh, f.path.ptr, f.path.len);
        unknown[fresh + f.path.len] = 0;
        fresh += f.path.len + 1;
    }
    g.list = Str(list, length);
    g.fresh = Str(unknown, fresh);
    g.c.problem[0] = 0;
    format(g.before, sizeof(g.before), "%s", files_news(r.files).last);
    // In the folder of what Orbit keeps, and not in the repository.
    Str folder = m.notes_in;
    while (folder.len && folder.ptr[folder.len - 1] != '/' && folder.ptr[folder.len - 1] != '\\') --folder.len;
    format(g.folder, sizeof(g.folder), "%s", Str(folder.ptr, folder.len ? folder.len - 1 : 0));
    const char* const names[] = {"files", "new", "message"};
    char* const places[] = {g.list_in, g.fresh_in, g.message_in};
    for (u32 i = 0; i < 3; ++i) format(places[i], sizeof(g.list_in), "%s/commit-%u-%s.txt", g.folder, os::process_id(), names[i]);
    g.c.work = CommitWork::Saving;
    app::request_frame();
}

void commit_close(Model* m) {
    // What was asked is done to its end: to stop git half way would leave the repository locked, and the commit would be missing without a word.
    g.closing = true;
    Repo* r = nullptr;
    for (u32 i = 0; i < m->count; ++i)
        if (str_eq(m->repos[i].folder, g.c.repository)) r = &m->repos[i];
    const auto goes = [] { return g.c.work != CommitWork::None && g.c.work != CommitWork::Looking; };
    if (g.c.work == CommitWork::Saving && r && r->sheets) sheets_save_now(r->sheets);
    for (const f64 until = os::time_seconds() + 10; goes() && os::time_seconds() < until;) {
        work_goes_on(r);
        if (goes()) os::sleep_ms(10);
    }
    if (g.c.work == CommitWork::Listing) job_wait(g.job);
    if (g.c.work != CommitWork::None && g.c.work != CommitWork::Saving) work_ends(nullptr);
    for (Left& l : g_left) {
        if (l.arena.base) arena_destroy(&l.arena);
        l = Left{};
    }
    Arena* const arenas[] = {&g.files_arena, &g.ticks_arena, &g.work_arena};
    for (Arena* arena : arenas)
        if (arena->base) arena_destroy(arena);
    g = State{};
}

} // namespace orbit
