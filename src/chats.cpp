#include "chats.h"

#include "clock.h"
#include "commit.h"
#include "lines_in.h"
#include "open_ones.h"
#include "patient.h"
#include "reading.h"

#include "celere/core/parse.h"
#include "celere/core/text.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <random>

namespace orbit {
namespace {

void new_session_id(char (&out)[40]) { // a random one: version 4
    std::random_device random;
    u32 r[4] = {random(), random(), random(), random()};
    r[1] = (r[1] & 0xFFFF0FFFu) | 0x4000u;
    r[2] = (r[2] & 0x3FFFFFFFu) | 0x80000000u;
    format(out, sizeof(out), "%08x-%04x-%04x-%04x-%04x%08x", r[0], r[1] >> 16, r[1] & 0xFFFF, r[2] >> 16, r[2] & 0xFFFF, r[3]);
}

// The shells there may be, the best first. One that is there may still not start: then the next is tried.
constexpr struct {
    const char *name, *line;
} k_shells[] = {{"pwsh.exe", "pwsh.exe -NoLogo"}, {"powershell.exe", "powershell.exe -NoLogo"}, {"cmd.exe", "cmd.exe"}};

// Whether there is something to go back to. A chat that was opened and never written in has no file, and Claude Code
// refuses to resume it.
bool conversation_exists(const Model& m, const Repo& repo, const Chat& chat) {
    char folder[256], path[1200];
    const Str its = chat_folder(repo, chat);
    if (!claude_folder_name(its, folder, sizeof(folder))) return true; // it cannot be told: Claude Code says so itself
    format(path, sizeof(path), "%s/projects/%s/%s.jsonl", m.config, folder, chat.session);
    if (os::path_kind(path) == os::PathKind::File) return true;
    for (usize i = 0; i < its.len; ++i)
        if (static_cast<u8>(its.ptr[i]) >= 0x80) return true; // (how it writes these has never been seen on a disk)
    return false;
}

void read_note(void* user) {
    Chat* chat = static_cast<Chat*>(user);
    chat->read_ok = note_read(chat->file, &chat->read);
}

} // namespace

// An agent that a chat has sent to work writes a conversation of its own, in a folder of that of the chat.
struct Helper {
    u64 name = 0;
    u64 at = 0; // how far it has been read
};
constexpr u32 k_most_helpers = 64; // since the chat was asked

// A conversation is read from where the reading had come to: it only grows. The first time, no more than its last part.
struct Conversation {
    Conversation* next_free = nullptr;
    char path[1200] = "";
    char helpers[1200] = ""; // the folder of theirs: there is none until there is one of them
    u32 watch = 0, helpers_watch = 0;
    bool watch_tried = false; // there may be no room for another: not asked at every frame
    JobHandle reading;
    bool asked = false, going = false;
    bool known = false; // it has been read
    u32 grown = 0;    // how many times it has been read
    u64 at = 0;       // from here on the job's, while it is going
    Helper helper[k_most_helpers];
    u32 helper_count = 0;
    i64 helpers_since = 0; // of what was asked then
    Talk talk, next;  // what is shown, and what the job is making
};

namespace {

Arena g_conversations;
Conversation* g_free_conversations = nullptr;

constexpr u64 k_first = CELERE_MB(8); // of a conversation, the first time

void read_conversation(void* user) {
    Conversation* c = static_cast<Conversation*>(user);
    lines_in(c->path, &c->at, k_first, [c](Str line) { talk_line(&c->next, line); });
    if (!c->next.began) return;
    if (c->helpers_since != c->next.began) { // asked anew: those of before are of no interest, and one that goes on is read again
        c->helpers_since = c->next.began;
        c->helper_count = 0;
    }
    Scratch scratch;
    const os::DirList list = os::dir_list(c->helpers, scratch.arena);
    for (u32 i = 0; i < list.count; ++i) {
        const os::DirEntry& entry = list.entries[i];
        const Str end = ".jsonl";
        if (entry.is_dir || entry.modified < c->next.began || entry.name.len < end.len || !str_eq(Str(entry.name.ptr + entry.name.len - end.len, end.len), end)) continue;
        const u64 name = hash_str(entry.name, 0);
        u32 h = 0;
        while (h < c->helper_count && c->helper[h].name != name) ++h;
        if (h == k_most_helpers) continue;
        if (h == c->helper_count) c->helper[c->helper_count++] = Helper{name, 0};
        char path[1500];
        format(path, sizeof(path), "%s/%s", c->helpers, entry.name);
        lines_in(path, &c->helper[h].at, k_first, [c](Str line) { helper_line(&c->next, line); });
    }
}

void conversation_end(Chat* chat) {
    Conversation* c = chat->conversation;
    if (!c) return;
    os::watch_end(c->watch);
    os::watch_end(c->helpers_watch);
    job_wait(c->reading);
    c->next_free = g_free_conversations;
    g_free_conversations = c;
    chat->conversation = nullptr;
}

void conversation_begin(const Model& m, const Repo& repo, Chat* chat) {
    char folder[256];
    if (!chat->session[0] || !claude_folder_name(chat_folder(repo, *chat), folder, sizeof(folder))) return;
    if (!g_conversations.base) g_conversations = arena_create(CELERE_MB(16));
    Conversation* c = g_free_conversations;
    if (c) g_free_conversations = c->next_free;
    else c = push_new<Conversation>(&g_conversations);
    new (c) Conversation();
    chat->conversation = c;
    format(c->path, sizeof(c->path), "%s/projects/%s/%s.jsonl", m.config, folder, chat->session);
    format(c->helpers, sizeof(c->helpers), "%s/projects/%s/%s/subagents", m.config, folder, chat->session);
    c->asked = true;
}

u32 question_key(Str question) { return static_cast<u32>(hash_bytes(question.ptr, question.len)) | 1; }

// `follow`: it is in view, or goes on. Of the others nothing changes, and there is not room to watch them all.
void conversation_update(Conversation* c, bool follow) {
    if (follow && !c->watch && !c->watch_tried) {
        c->watch = os::file_watch(app::window(), c->path, os::FileStamp{}); // if it is there it has changed: it is read
        static constexpr const char* k_skip[] = {"model-calls"}; // large, and nothing of this is in there
        c->helpers_watch = os::tree_watch(app::window(), c->helpers, {.skip = k_skip, .skip_count = 1});
        c->watch_tried = true;
        c->asked = true;
    } else if (!follow) {
        os::watch_end(c->watch);
        os::watch_end(c->helpers_watch);
        c->watch = c->helpers_watch = 0;
        c->watch_tried = false;
    }
    if (c->watch && os::watch_changed(c->watch)) c->asked = true;
    if (c->helpers_watch) {
        Scratch scratch;
        os::TreeChanges changes;
        if (os::tree_changed(c->helpers_watch, scratch.arena, &changes)) c->asked = true;
    }
    if (c->going && job_done(c->reading)) {
        c->going = false;
        c->known = true;
        ++c->grown;
        c->talk = c->next;
    }
    if (c->asked && !c->going) {
        c->asked = false;
        c->going = true;
        c->reading = job_start(read_conversation, c);
    }
}

// ---- what a shell is running

std::atomic<bool> g_wrote[k_most_chats]; // the terminal of that place has written since it was looked at

// The programs in it say something else of themselves. (Those of Claude Code are the same things as in its file, that says more.)
void hear_programs(Chat* chat) {
    Scratch scratch;
    telling_read(&chat->tells, term::terminal_statuses(chat->terminal, scratch.arena), !chat->unseen || chat->noted, time_now());
    app::request_frame();
    if (chat->noted) return;
    const Tells is = chat->tells.is;
    chat->doing = is == Tells::Waits ? Doing::Asking : is == Tells::Works ? Doing::Working : is == Tells::Nothing ? Doing::Unknown : Doing::Resting;
    chat->unseen = chat->tells.news;
}

// Where a shell has gone: it is opened there the next time.
void keep_place(Model* m, const Repo& repo, Chat* chat) {
    char now[sizeof(chat->folder)];
    if (!term::terminal_folder(chat->terminal, now, sizeof(now))) return; // it has not said, or it is on another computer
    if (path_same(now, repo.folder)) now[0] = 0;
    if (str_eq(now, chat->folder)) return;
    format(chat->folder, sizeof(chat->folder), "%s", now);
    m->changed = true;
}

// What a shell ran by hand has ended: it is a shell again.
void shell_again(Model* m, Chat* chat) {
    conversation_end(chat);
    chat->claude = chat->by_hand = chat->talked = chat->reads = chat->unseen = chat->noted = false;
    chat->going = chat->cut = chat->go_on = false;
    chat->tells.is = Tells::Nothing;
    chat->session[0] = chat->name[0] = chat->asks[0] = chat->folder[0] = 0;
    chat->heard = 0;
    chat->enter_at = 0;
    chat->doing = Doing::Unknown;
    m->changed = true;
    app::request_frame();
}

// Another program in a shell. If it is Claude Code it has a file of its own, as those that are started from here: when that
// is there, the shell is a chat (take_note), and the next time it is resumed as they are.
void look_for_claude(Model* m, Chat* chat, u32 process) {
    if (chat->by_hand) shell_again(m, chat);
    job_wait(chat->reading);
    os::watch_end(chat->watch);
    chat->watch = 0;
    chat->read_going = false;
    chat->process = process;
    chat->read_asked = process != 0; // it may be there already
    if (!process) return;
    format(chat->file, sizeof(chat->file), "%s/sessions/%u.json", m->config, process);
    chat->watch = os::file_watch(app::window(), chat->file, os::file_stamp(chat->file));
}

void look_at_shell(Model* m, Chat* chat, std::atomic<bool>* wrote) {
    constexpr f64 k_often = 0.3, k_a_while = 0.6, k_seldom = 1.0; // seconds
    const f64 now = ui::now();
    const bool news = wrote->load() || !str_eq(chat->running, chat->passing);
    if (const f64 wait = chat->looked_at + (news ? k_often : k_seldom) - now; wait > 0 && chat->looked_at > 0) {
        if (news) ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
        return; // (one that is not in view tells of its first news only: it is looked at when there is a frame for something else)
    }
    chat->looked_at = now;
    wrote->store(false);
    char name[sizeof(chat->passing)];
    u32 process = 0;
    if (term::terminal_running(chat->terminal, name, sizeof(name), &process) && !process) { // the system does not say which, now
        wrote->store(true);
        chat->looked_at = now + k_seldom - k_often;
        ui::request_frame_in(static_cast<f32>(k_seldom) + 0.01f);
        return;
    }
    const bool ended = chat->process && !process;
    if (process != chat->process) look_for_claude(m, chat, process);
    if (ended && chat->tells.is != Tells::Nothing) {
        telling_program_ended(&chat->tells);
        hear_programs(chat);
    }
    if (!str_eq(name, chat->passing)) {
        format(chat->passing, sizeof(chat->passing), "%s", name);
        chat->passing_since = now;
    }
    if (str_eq(chat->running, chat->passing)) return;
    if (now - chat->passing_since >= k_a_while) {
        format(chat->running, sizeof(chat->running), "%s", chat->passing);
        app::request_frame();
    } else {
        ui::request_frame_in(static_cast<f32>(k_often) + 0.01f);
    }
}

// Its program ends, or has ended: if it was in the middle of a turn, it has come as far as that.
void stops_there(Chat* chat) {
    chat->cut = chat->cut || chat->going;
    chat->going = chat->go_on = false;
}

void forget_program(Chat* chat) {
    stops_there(chat);
    conversation_end(chat);
    os::watch_end(chat->watch);
    job_wait(chat->reading);
    if (chat->terminal) term::terminal_destroy(chat->terminal);
    chat->terminal = nullptr;
    chat->watch = 0;
    chat->read_asked = chat->read_going = false;
    chat->ended = chat->unseen = chat->noted = false;
    chat->tells = Telling{};
    chat->running[0] = chat->passing[0] = 0;
    chat->looked_at = 0;
    chat->by_hand = false;
    chat->process = chat->also = 0;
    chat->doing = Doing::Unknown;
    chat->view = ui::TerminalState{};
}

void reading_end(Chat* chat) {
    reading_free(chat->page);
    chat->page = nullptr;
}

void take_note(Model* m, Chat* chat) {
    const ClaudeNote& note = chat->read;
    if (!chat->claude) {
        if (!chat->process || (note.started && note.started < chat->started)) return; // the system gives the number of a process again: it was of another
        chat->claude = chat->by_hand = true;
        for (u32 r = 0; r < m->count; ++r)
            for (u32 c = 0; c < m->repos[r].count; ++c)
                if (&m->chats[m->repos[r].chats[c]] == chat) format(chat->folder, sizeof(chat->folder), "%s", path_same(m->repos[r].folder, note.folder) ? "" : note.folder);
    }
    if (chat->doing == Doing::Working && note.doing != Doing::Working) chat->unseen = true;
    if (note.doing == Doing::Working) chat->unseen = false;
    if (note.doing != Doing::Unknown) {
        if (chat->doing != note.doing) chat->rests_since = ui::now();
        chat->doing = note.doing;
        chat->noted = true;
    }
    if (chat->conversation) chat->conversation->asked = true; // also where it is not watched
    if (!str_eq(chat->session, note.session)) { // cleared, or another one resumed from inside
        format(chat->session, sizeof(chat->session), "%s", note.session);
        conversation_end(chat);
        chat->asks[0] = 0;
        chat->talked = chat->going = chat->cut = chat->go_on = false;
        m->changed = true;
    }
}

struct Saving {
    Arena arena;
    Str text;
    char path[700];
    char copy[760] = ""; // where what is there now goes first, if that day has none yet; empty: nowhere
    bool aside = false; // what is there could not be read, and goes aside before
    bool failed = false;
    JobHandle job;
};
Saving g_saving, g_closing; // what is open; a repository that is taken away
Arena g_kept;               // what was read of the last time, that is looked at later

constexpr u32 k_most_copies = 14; // days

// One for each day there was something open: as it was at the first change of that day.
void copy_away(const Saving& s) {
    if (!s.copy[0] || os::path_kind(s.copy) == os::PathKind::File) return;
    Scratch scratch;
    Str was;
    if (!os::file_read(s.path, scratch.arena, &was) || !session_whole(was) || !str_begins(was, "repo ")) return;
    if (!os::file_write_atomic(s.copy, was.ptr, was.len)) return;
    char folder[760];
    format(folder, sizeof(folder), "%s", path_folder(s.copy));
    const os::DirList list = os::dir_list(folder, scratch.arena);
    const auto is_copy = [&](u32 i) { return !list.entries[i].is_dir && str_begins(list.entries[i].name, "session-"); };
    for (u32 i = 0; i < list.count; ++i) { // the oldest go: their names are in the order of the days
        u32 newer = 0;
        for (u32 j = 0; j < list.count; ++j) newer += is_copy(j) && str_order(list.entries[j].name, list.entries[i].name) > 0;
        if (!is_copy(i) || newer < k_most_copies) continue;
        char path[1000];
        format(path, sizeof(path), "%s/%s", folder, list.entries[i].name);
        os::file_delete(path);
    }
}

void write_away(void* user) {
    Saving* s = static_cast<Saving*>(user);
    for (u32 i = 0; i < 5; ++i) { // somebody may be holding it
        if (i) os::sleep_ms(40);
        copy_away(*s);
        if (s->aside && os::path_kind(s->path) == os::PathKind::File && !put_aside(s->path)) continue;
        s->aside = false;
        s->failed = !os::file_write_atomic(s->path, s->text.ptr, s->text.len);
        if (!s->failed) return;
    }
    s->failed = true;
}

// What a repository that was taken away had in it: it is nowhere else, and is tried again until it is written. False: it is not yet.
bool closing_done() {
    job_wait(g_closing.job);
    if (g_closing.failed) write_away(&g_closing);
    return !g_closing.failed;
}

void try_closing_again() {
    static f64 due = 0;
    if (!job_done(g_closing.job) || !g_closing.failed) due = 0;
    else if (due == 0) due = ui::now() + 1;
    if (due == 0) return;
    if (const f64 wait = due - ui::now(); wait > 0) return ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
    due = 0;
    g_closing.job = job_start(write_away, &g_closing);
}

void begin_writing(Saving* s, const SavedSession& what) {
    if (!s->arena.base) s->arena = arena_create(CELERE_MB(16));
    arena_reset(&s->arena);
    s->text = session_write(what, &s->arena);
    s->job = job_start(write_away, s);
}

// The file of a repository that is not open any more.
void closed_path(const Model& m, Str folder, char (&out)[1000]) {
    const Str name = path_name(folder);
    format(out, sizeof(out), "%sclosed/%s-%08x.txt", m.kept_in, name.len ? name : Str("disco"), static_cast<u32>(key_of_path(folder)));
}

void collect_repo(const Model& m, const Repo& repo, SavedRepo* out, Arena* arena) {
    SavedRepo& to = *out;
    format(to.folder, sizeof(to.folder), "%s", repo.folder);
    to.current = repo.current;
    to.color = repo.color;
    to.one = repo.one;
    to.columns = repo.columns;
    for (u32 i = 0; i < k_most_in_repo && repo.wide[0] > 0; ++i) {
        to.wide[i] = static_cast<u32>(repo.wide[i] * 1000.0f);
        to.tall[i] = static_cast<u32>(repo.tall[i] * 1000.0f);
    }
    to.folders = repo.files ? files_folders(repo.files, arena) : repo.folders;
    to.run = repo.runs ? repo.runs->chosen : repo.run;
    to.below = repo.runs ? static_cast<u32>(repo.runs->share * 1000.0f) : repo.below;
    if (repo.sheets) {
        to.beside = static_cast<u32>(repo.share * 1000.0f);
        to.beside_open = repo.beside || repo.will_be_beside; // (if it falls again before anybody has answered, all of it is still there)
        to.notes = sheet_place(*repo.sheets->items[0]);
        for (u32 i = 1; i < repo.sheets->count; ++i) {
            const Sheet& sheet = *repo.sheets->items[i];
            if (sheet.passing || sheet.closing || to.file_count == k_most_files) continue; // one that is only looked at is not kept
            to.at[to.file_count] = sheet_place(sheet);
            format(to.files[to.file_count++], sizeof(to.files[0]), "%s", sheet.path);
            if (i == repo.sheets->current) to.sheet = to.file_count;
        }
    }
    for (u32 c = 0; c < repo.count; ++c) {
        const Chat& chat = m.chats[repo.chats[c]];
        SavedChat& kept = to.chats[to.count++];
        kept.claude = chat.claude;
        kept.talked = chat.talked;
        kept.cut = chat.cut || chat.going;
        format(kept.folder, sizeof(kept.folder), "%s", chat.folder);
        format(kept.session, sizeof(kept.session), "%s", chat.session);
        format(kept.name, sizeof(kept.name), "%s", chat.name);
        format(kept.own, sizeof(kept.own), "%s", chat.own);
        kept.heard = chat.heard;
        format(kept.asks, sizeof(kept.asks), "%s", chat.asks);
        kept.reads = chat.reads;
        kept.away = chat.away;
        if (chat.page) kept.writes = Str(chat.page->draft);
    }
}

void collect(const Model& m, SavedSession* s, Arena* arena) {
    for (u32 r = 0; r < m.count; ++r) collect_repo(m, m.repos[r], &s->repos[s->count++], arena);
    s->current = m.current;
    s->explorer = static_cast<u32>(m.explorer);
    s->lettering = m.lettering;
    s->editor = m.editor;
    s->as_text = m.as_text;
    s->wrap = m.wrap;
    s->updates_itself = m.updates_itself;
    s->notices = m.notices;
    s->keys = m.keys;
    s->look = m.look;
    s->cursor = m.cursor;
}

void save(Model* m) {
    try_closing_again();
    if (!m->saved_in[0] || !job_done(g_saving.job)) return; // (a finished job gives a frame: then it is tried again)
    if (g_saving.failed) { // what is open now would be lost with the window
        g_saving.failed = false;
        m->changed = true;
        m->save_after = ui::now() + 1;
    }
    if (!m->changed) return;
    if (const f64 wait = m->save_after - ui::now(); wait > 0) return ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
    m->changed = false;
    Scratch scratch;
    SavedSession* s = push_new<SavedSession>(scratch.arena);
    collect(*m, s, scratch.arena);
    format(g_saving.path, sizeof(g_saving.path), "%s", m->saved_in);
    g_saving.aside = g_saving.aside || m->unread_there; // (until it is)
    m->unread_there = false;
    format(g_saving.copy, sizeof(g_saving.copy), "%scopies/session-%d.txt", m->kept_in, today());
    begin_writing(&g_saving, *s);
}

i32 free_chat(Model* m) {
    for (u32 i = 0; i < k_most_chats; ++i)
        if (!m->chats[i].used) return static_cast<i32>(i);
    return -1;
}

i32 chat_add(Model* m, u32 repo, bool claude) {
    Repo& r = m->repos[repo];
    const i32 at = r.count < k_most_in_repo ? free_chat(m) : -1;
    if (at < 0) return -1;
    m->chats[at] = Chat{};
    m->chats[at].used = true;
    m->chats[at].claude = claude;
    r.chats[r.count++] = static_cast<u32>(at);
    repo_sizes_forget(&r);
    return static_cast<i32>(r.count - 1);
}

i32 repo_add(Model* m, Str folder) {
    if (m->count == k_most_repos || !folder.len || folder.len >= sizeof(Repo::folder)) return -1;
    Repo& r = m->repos[m->count];
    r = Repo{};
    format(r.folder, sizeof(r.folder), "%s", folder);
    const Str name = path_name(folder);
    format(r.name, sizeof(r.name), "%s", name.len ? name : folder); // "C:\" has no name of its own
    // The first color that nobody has, or the one that is had by fewest.
    u32 had[k_colors] = {};
    for (u32 i = 0; i < m->count; ++i) ++had[m->repos[i].color % k_colors];
    for (u32 c = 1; c < k_colors; ++c)
        if (had[c] < had[r.color]) r.color = c;
    return static_cast<i32>(m->count++);
}

// What is in front is one that is in view, if there is one.
void front_in_view(const Model& m, Repo* r) {
    if (!r->count || !m.chats[r->chats[r->current]].away.is) return;
    const InView v = chats_in_view(m, *r);
    for (u32 i = v.count; i-- > 0;)
        if (v.place[i] < r->current || i == 0) {
            r->current = v.place[i];
            return;
        }
}

bool restore_chat(Model* m, u32 repo, const SavedChat& kept) {
    const i32 place = chat_add(m, repo, kept.claude);
    if (place < 0) return false;
    Chat& chat = chat_at(m, repo, static_cast<u32>(place));
    chat.talked = kept.talked;
    chat.cut = kept.cut;
    format(chat.folder, sizeof(chat.folder), "%s", kept.folder);
    format(chat.session, sizeof(chat.session), "%s", kept.session);
    format(chat.name, sizeof(chat.name), "%s", kept.name);
    format(chat.own, sizeof(chat.own), "%s", kept.own);
    chat.heard = kept.heard;
    format(chat.asks, sizeof(chat.asks), "%s", kept.asks);
    chat.reads = kept.reads;
    chat.away = kept.away;
    if (const Str writes = kept.writes; writes.len && writes.len < sizeof(Reading::draft)) {
        chat.page = reading_make();
        std::memcpy(chat.page->draft, writes.ptr, writes.len);
        chat.page->draft[writes.len] = 0;
    }
    return true;
}

// As it was when it was left; -1: there is no room.
i32 restore_repo(Model* m, Str folder, const SavedRepo& from) {
    const i32 at = repo_add(m, folder);
    if (at < 0) return at;
    for (u32 c = 0; c < from.count; ++c) {
        const SavedChat& kept = from.chats[c];
        bool elsewhere = false; // it has been opened again since, in another repository
        for (const Chat& other : m->chats) elsewhere = elsewhere || (kept.claude && other.used && other.claude && str_eq(other.session, kept.session));
        if (elsewhere) continue;
        if (!restore_chat(m, static_cast<u32>(at), kept)) break;
    }
    Repo& repo = m->repos[at];
    repo.color = from.color;
    repo.columns = from.columns;
    for (u32 i = 0; i < k_most_in_repo && from.wide[0] && from.tall[0]; ++i) {
        repo.wide[i] = static_cast<f32>(from.wide[i]) / 1000.0f;
        repo.tall[i] = static_cast<f32>(from.tall[i]) / 1000.0f;
    }
    repo.current = min_of(from.current, max_of(repo.count, 1u) - 1);
    front_in_view(*m, &repo);
    repo.one = from.one && chats_in_view(*m, repo).count > 1;
    repo.run = from.run;
    repo.below = from.below;
    if (from.folders.len) {
        if (!g_kept.base) g_kept = arena_create(CELERE_MB(64));
        repo.folders = push_str_copy(&g_kept, from.folders);
    }
    if (from.beside) {
        Sheets* sheets = repo_sheets(m, &repo);
        repo.beside = from.beside_open && !m->held;
        repo.will_be_beside = from.beside_open && m->held;
        repo.share = static_cast<f32>(from.beside) / 1000.0f;
        sheets_restore(sheets, from);
    }
    return at;
}

// What was open the last time. If it cannot be read, the copy of the last day there is one of: and the file that could not
// be read is put aside, since it is about to be written over.
bool read_session(Model* m, Arena* arena, Str* text) {
    const os::FileRead read = os::file_read_patiently(m->saved_in, arena, text);
    const bool there = read != os::FileRead::None;
    if (read == os::FileRead::Whole && session_whole(*text)) return true;
    char folder[760], path[1000];
    format(folder, sizeof(folder), "%scopies", m->kept_in);
    const os::DirList list = os::dir_list(folder, arena);
    Str best;
    for (u32 i = 0; i < list.count; ++i) {
        const os::DirEntry& e = list.entries[i];
        i64 day = 0;
        Str its;
        if (e.is_dir || !str_begins(e.name, "session-") || !parse_i64(Str(e.name.ptr + 8, e.name.len - 8), &day) || day <= m->copy_of || day > 99999999) continue;
        format(path, sizeof(path), "%s/%s", folder, e.name);
        if (!os::file_read(path, arena, &its) || !session_whole(its)) continue;
        m->copy_of = static_cast<i32>(day);
        best = its;
    }
    m->unread = there || m->copy_of;
    m->unread_there = there && !put_aside(m->saved_in);
    *text = best;
    return m->copy_of != 0;
}

// What it asks, for when it will be asleep. (Not a choice: that ends with its program.)
void keep_question(Model* m, Chat* chat) {
    if (!chat->terminal || chat->ended || !chat->conversation->known) return;
    const Str asks = chat->conversation->talk.chooses ? Str() : chat_question(*chat);
    if (str_eq(chat->asks, asks)) return;
    format(chat->asks, sizeof(chat->asks), "%s", asks);
    m->changed = true;
}

// What is on its screen, as a number.
u64 screen_signs(term::Terminal* t) {
    const term::Screen* const s = term::terminal_lock(t);
    const term::ScreenState& state = term::screen_state(s);
    u64 all = 14695981039346656037ull;
    for (u32 row = 0; row < state.rows; ++row) {
        const term::Line line = term::screen_line(s, state.first + state.history + row);
        for (u32 i = 0; i < line.count; ++i) all = (all ^ line.cells[i].sign) * 1099511628211ull;
        all = (all ^ 0xFFFFFFFFu) * 1099511628211ull;
    }
    term::terminal_unlock(t);
    return all;
}

// That there is something to go back to.
void keep_talked(Model* m, Chat* chat) {
    const Conversation& c = *chat->conversation;
    if (chat->talked || !c.known || !(c.talk.asked[0] || c.talk.said[0] || c.talk.recap[0])) return;
    chat->talked = m->changed = true;
}

// Whether it is in the middle of a turn: kept while it goes, since a PC that is switched off does not say so first.
void keep_turn(Model* m, Chat* chat) {
    const Talk& talk = chat->conversation->talk;
    if (!chat->terminal || !chat->conversation->known) return;
    const bool open = talk.asked[0] && !talk.ended, since = talk.when >= chat->started; // (what it has left of another time is not this turn)
    const bool works = chat->doing == Doing::Working || chat->doing == Doing::Asking;
    if (const bool going = open && !chat->ended && since && (works || chat->going); going != chat->going) {
        chat->going = going;
        m->changed = true;
    }
    if (chat->cut && (!open || talk.began >= chat->started)) { // it had come to the end after all; or it was asked something else
        chat->cut = false;
        m->changed = true;
    }
}

// What the user wants it to go on with: said once it is ready to hear it.
void take_up(Model* m, Chat* chat) {
    constexpr i64 k_silent = 5; // seconds: of a Claude Code that does not say what it is doing
    constexpr f64 k_quiet = 1.0; // of a long conversation it may ask first whether to take it up whole: that is not for these words to answer
    if (!chat->go_on) return;
    if (!chat->cut || chat->ended) {
        chat->go_on = false;
        return;
    }
    if (!chat->conversation->known || chat->doing == Doing::Asking || chat->doing == Doing::Working) return;
    if (chat->doing == Doing::Unknown && time_now() < chat->started + k_silent) {
        ui::request_frame_in(1);
        return;
    }
    if (const f64 wait = chat->rests_since + k_quiet - ui::now(); chat->doing == Doing::Resting && wait > 0) {
        ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
        return;
    }
    if (!chat_say(chat, k_go_on)) return;
    if (chat->page) reading_sends(chat->page, k_go_on, false);
    chat->go_on = chat->cut = false;
    m->changed = true;
}

// Its program, in a terminal. `line`: that of Claude Code; of a shell, nothing.
void begin_program(Model* m, const Repo& r, Chat* its, Str line) {
    Chat& chat = *its;
    chat.elsewhere = 0;
    chat.problem = nullptr;
    char command[1000];
    format(command, sizeof(command), "%s", line);
    term::TerminalDesc desc;
    desc.command = command;
    desc.folder = chat_folder(r, chat);
    desc.environment = k_not_of_a_chat;
    desc.wake = [](void* wrote) { // one frame: what moves more than the lines of a terminal asks for the other by itself
        static_cast<std::atomic<bool>*>(wrote)->store(true);
        app::request_repaint();
    };
    desc.user = &g_wrote[&chat - m->chats];
    if (chat.claude) chat.terminal = term::terminal_create(desc);
    desc.mark_commands = true; // where each command begins and ends: a shell says it if it is asked to
    desc.command = m->shell;
    if (!chat.claude && m->shell[0]) chat.terminal = term::terminal_create(desc);
    for (usize i = 0; !chat.claude && !chat.terminal && !m->shell[0] && i < CELERE_ARRAY_COUNT(k_shells); ++i) {
        desc.command = k_shells[i].line;
        if (os::command_found(k_shells[i].name)) chat.terminal = term::terminal_create(desc);
    }
    chat.problem = chat.terminal ? nullptr : os::path_kind(chat_folder(r, chat)) != os::PathKind::Folder ? "La cartella non c'\xC3\xA8 pi\xC3\xB9" : chat.claude ? "Claude Code non si avvia" : "Il terminal non si avvia";
    chat.started = time_now();
    if (!chat.terminal || !chat.claude) return;
    format(chat.file, sizeof(chat.file), "%s/sessions/%u.json", m->config, term::terminal_process_id(chat.terminal));
    // The system gives the number of a process again: a file that is there already was left by another.
    chat.watch = os::file_watch(app::window(), chat.file, os::file_stamp(chat.file));
}

// Whether another Claude Code is in those that are about to start, asked of its files by a job: one look for all of them. One that has just been
// closed may be still leaving, when Orbit is opened again at once.
struct Others {
    JobHandle job;
    bool going = false;
    bool asked = false; // also of those that run already
    f64 began = 0, again_at = 0;
    char folder[700] = "";
    OpenOne ones[k_most_open];
    u32 count = 0;
    bool unsure = false;
};
Others g_others;

void others_update(Model* m) {
    constexpr f64 k_leaving = 2, k_again = 0.3; // seconds
    Others& o = g_others;
    bool looks = o.asked && m->starts_programs;
    for (const Chat& chat : m->chats) looks = looks || (chat.used && chat.looked_for > 0);
    if (!looks && !o.going) return;
    if (o.going && job_done(o.job)) {
        o.going = false;
        o.again_at = 0;
        for (u32 r = 0; r < m->count; ++r)
            for (u32 c = 0; c < m->repos[r].count; ++c) {
                Chat& chat = chat_at(m, r, c);
                if (chat.claude && chat.terminal && !chat.ended) {
                    const u32 own = chat.by_hand ? chat.process : term::terminal_process_id(chat.terminal);
                    bool says = false; // that this one is in it too: else it has gone on somewhere else by itself
                    for (u32 i = 0; i < o.count; ++i) says = says || (o.ones[i].process == own && str_eq(o.ones[i].session, chat.session));
                    const OpenOne* const other = says ? open_one(o.ones, o.count, chat.session, own) : nullptr;
                    if (const u32 also = other ? other->process : 0; also != chat.also) {
                        chat.also = also;
                        app::request_frame();
                    }
                }
                if (!(chat.looked_for > 0) || chat.looked_for > o.began) continue; // (asked after that look: of the next one)
                const OpenOne* const one = open_one(o.ones, o.count, chat.session);
                if (!one && o.unsure && ui::now() - chat.looked_for < k_leaving) {
                    o.again_at = ui::now() + k_again; // it may be in this one
                } else if (!one) {
                    char line[1000];
                    format(line, sizeof(line), "%s --resume %s", m->claude, chat.session);
                    chat.looked_for = 0;
                    begin_program(m, m->repos[r], &chat, line);
                } else if (chat.elsewhere || ui::now() - chat.looked_for >= k_leaving) {
                    chat.looked_for = 0;
                    chat.elsewhere = one->process;
                    chat.problem = k_elsewhere;
                    chat.go_on = false; // it would be told later, when nobody expects it
                } else {
                    o.again_at = ui::now() + k_again;
                }
                app::request_frame();
            }
        looks = o.asked;
        for (const Chat& chat : m->chats) looks = looks || (chat.used && chat.looked_for > 0);
    }
    if (!looks || o.going) return;
    if (ui::now() < o.again_at) return ui::request_frame_in(static_cast<f32>(o.again_at - ui::now()));
    format(o.folder, sizeof(o.folder), "%s/sessions", m->config);
    o.began = ui::now();
    o.going = true;
    o.asked = false;
    o.job = job_start(
        [](void*) {
            g_others.count = open_ones(g_others.folder, g_others.ones, &g_others.unsure);
            app::request_frame();
        },
        nullptr);
}

} // namespace

void model_init(Model* m, const char* saved_in) {
    char* own = nullptr;
    usize length = 0;
    if (_dupenv_s(&own, &length, "CLAUDE_CONFIG_DIR") == 0 && own && own[0]) {
        format(m->config, sizeof(m->config), "%s", own);
    } else {
        Scratch scratch;
        format(m->config, sizeof(m->config), "%s/.claude", os::user_folder(os::UserFolder::Home, scratch.arena));
    }
    std::free(own);
    if (!saved_in) return;
    format(m->saved_in, sizeof(m->saved_in), "%s", saved_in);
    usize folder = std::strlen(saved_in);
    while (folder && saved_in[folder - 1] != '/' && saved_in[folder - 1] != '\\') --folder;
    format(m->kept_in, sizeof(m->kept_in), "%s", Str(saved_in, folder));
    format(m->notes_in, sizeof(m->notes_in), "%snotes", m->kept_in);
    os::dir_create(m->notes_in);
    for (const char* const one : {"closed", "copies"}) {
        char path[760];
        format(path, sizeof(path), "%s%s", m->kept_in, one);
        os::dir_create(path);
    }
    Scratch scratch;
    Str text;
    if (!read_session(m, scratch.arena, &text)) return;
    SavedSession* s = push_new<SavedSession>(scratch.arena);
    session_read(text, s, scratch.arena);
    m->as_text = s->as_text; // (before their files are there)
    m->wrap = s->wrap;
    m->updates_itself = s->updates_itself;
    m->notices = s->notices;
    m->keys = s->keys;
    m->look = s->look;
    m->cursor = s->cursor;
    for (u32 r = 0; r < s->count; ++r) restore_repo(m, s->repos[r].folder, s->repos[r]);
    m->current = m->count ? min_of(s->current, m->count - 1) : 0;
    if (s->explorer) m->explorer = static_cast<f32>(s->explorer);
    m->lettering = s->lettering;
    m->editor = s->editor;
}

void model_update(Model* m) {
    others_update(m);
    for (Chat& chat : m->chats) {
        if (!chat.used || !chat.terminal) continue;
        if (chat.enter_at > 0) {
            constexpr f64 k_late = 3; // seconds: one that shows nothing of what it is given
            if (chat.doing == Doing::Asking && !chat.ended) {
                // It would answer what Claude has asked meanwhile: it goes after that.
            } else if (ui::now() >= chat.enter_at && !chat.ended && ui::now() < chat.enter_at + k_late && screen_signs(chat.terminal) == chat.enter_over) {
                ui::request_frame_in(0.05f);
            } else if (ui::now() >= chat.enter_at) {
                chat.enter_at = 0;
                if (!chat.ended) term::terminal_send(chat.terminal, "\r");
            } else {
                ui::request_frame_in(static_cast<f32>(chat.enter_at - ui::now()));
            }
        }
        if (!chat.ended && term::terminal_take_status_change(chat.terminal)) hear_programs(&chat);
        if (!chat.ended && term::terminal_ended(chat.terminal, &chat.exit_code)) {
            chat.ended = true;
            stops_there(&chat);
            chat.unseen = false;
            chat.running[0] = chat.passing[0] = 0;
            app::request_frame();
        }
        if ((!chat.claude || chat.by_hand) && !chat.ended && m->starts_programs) look_at_shell(m, &chat, &g_wrote[&chat - m->chats]);
        char title[256];
        if (term::terminal_take_title(chat.terminal, title, sizeof(title)) && chat.claude) {
            const Str name = title_name(title); // (that of a shell is a path, and says nothing)
            if (name.len && !str_eq(name, chat.name)) {
                format(chat.name, sizeof(chat.name), "%s", name);
                m->changed = true;
                app::request_frame();
            }
        }
        if (chat.watch && os::watch_changed(chat.watch)) chat.read_asked = true;
        if (chat.read_going && job_done(chat.reading)) {
            chat.read_going = false;
            if (chat.read_ok) take_note(m, &chat);
        }
        if (chat.read_asked && !chat.read_going) {
            chat.read_asked = false;
            chat.read_going = true;
            chat.reading = job_start(read_note, &chat);
        }
    }
    // Of every chat that is there, what it was asked and what it has come to; of the repository in view, its files too.
    for (u32 r = 0; r < m->count; ++r) {
        Repo& repo = m->repos[r];
        for (u32 c = 0; c < repo.count && m->starts_programs; ++c) {
            Chat& chat = m->chats[repo.chats[c]];
            if (!chat.claude && chat.terminal && !chat.ended) keep_place(m, repo, &chat);
            if (chat.claude && chat.terminal && !chat.conversation) conversation_begin(*m, repo, &chat);
            if (!chat.conversation) continue;
            const bool goes_on = !chat.ended && (chat.doing != Doing::Resting || !chat.conversation->talk.ended);
            conversation_update(chat.conversation, r == m->current || goes_on);
            keep_question(m, &chat);
            keep_talked(m, &chat);
            keep_turn(m, &chat);
            take_up(m, &chat);
        }
        if (r != m->current) {
            if (repo.runs) runs_update(repo.runs, nullptr);
            if (repo.files) files_leave(repo.files);
            if (repo.sheets) sheets_leave(repo.sheets);
            continue;
        }
        if (!repo.files) {
            repo.files = files_open(repo.folder, m->kept_in);
            files_folders_again(repo.files, repo.folders);
            repo.turned = files_turned(repo.files);
        }
        files_update(repo.files);
        if (!repo.runs && m->starts_programs) {
            repo.runs = runs_open(repo.folder);
            repo.runs->chosen = repo.run;
            if (repo.below) repo.runs->share = static_cast<f32>(repo.below) / 1000.0f;
        }
        if (repo.runs) {
            const FilesTold told = files_told(repo.files);
            runs_update(repo.runs, m->all ? nullptr : &told);
            m->changed = m->changed || repo.runs->changed;
            repo.runs->changed = false;
        }
        if (repo.turned != files_turned(repo.files)) {
            repo.turned = files_turned(repo.files);
            m->changed = true;
        }
        if (repo.past && (repo.git || files_commit(repo.files).len) && files_in_git(repo.files) && !files_reading(repo.files))
            past_update(repo.past, files_news(repo.files).last, files_answered(repo.files));
        if (repo.sheets) {
            repo.sheets->with_gone = repo.git;
            sheets_update(repo.sheets, repo.files, repo_sheet(repo));
            m->changed = m->changed || repo.sheets->changed;
            repo.sheets->changed = false;
        }
    }
    save(m);
}

void model_go_on(Model* m) {
    m->held = false;
    for (u32 r = 0; r < m->count; ++r) {
        m->repos[r].beside = m->repos[r].beside || m->repos[r].will_be_beside;
        m->repos[r].will_be_beside = false;
    }
    app::request_frame();
}

void model_save_now(Model* m) {
    for (u32 r = 0; r < m->count; ++r)
        if (m->repos[r].sheets) {
            sheets_save_now(m->repos[r].sheets);
            m->changed = true; // the place where one is in each: it is not written at every turn of the wheel
        }
    for (const Chat& chat : m->chats)
        if (chat.used && chat.page && chat.page->draft_kept_at > 0) m->changed = true;
    for (u32 i = 0; i < 3; ++i) {
        job_wait(g_saving.job);
        m->save_after = 0;
        if (i && !g_saving.failed) break;
        m->changed = m->changed || g_saving.failed;
        g_saving.failed = false;
        save(m);
    }
    job_wait(g_saving.job);
    for (u32 i = 0; i < 5 && !closing_done(); ++i) {}
}

void model_close(Model* m) {
    if (g_others.going) job_wait(g_others.job);
    for (Chat& chat : m->chats)
        if (chat.used) {
            forget_program(&chat);
            reading_end(&chat);
        }
    for (u32 r = 0; r < m->count; ++r) {
        runs_close(m->repos[r].runs);
        if (m->repos[r].files) files_close(m->repos[r].files);
        if (m->repos[r].past) past_close(m->repos[r].past);
        if (m->repos[r].sheets) sheets_free(m->repos[r].sheets);
    }
    if (g_conversations.base) arena_destroy(&g_conversations);
    for (Arena* a : {&g_saving.arena, &g_closing.arena, &g_kept})
        if (a->base) arena_destroy(a);
}

i32 repo_open(Model* m, Str folder) {
    while (folder.len > 3 && (folder.ptr[folder.len - 1] == '\\' || folder.ptr[folder.len - 1] == '/')) --folder.len;
    char path[600];
    if (folder.len >= sizeof(path)) return -1;
    format(path, sizeof(path), "%s", folder);
    if (os::path_kind(path) != os::PathKind::Folder) return -1;
    for (u32 i = 0; i < m->count; ++i)
        if (path_same(m->repos[i].folder, path)) return static_cast<i32>(i);
    Scratch scratch;
    SavedSession* s = push_new<SavedSession>(scratch.arena);
    char closed[1000];
    closed_path(*m, path, closed);
    Str text;
    os::FileRead read = os::FileRead::None;
    if (!closing_done() && str_eq(g_closing.path, closed)) { // it was taken away just now, and is still here
        text = g_closing.text;
        read = os::FileRead::Whole;
        g_closing.failed = false;
    } else if (m->kept_in[0]) read = os::file_read_patiently(closed, scratch.arena, &text);
    m->repo_held = read == os::FileRead::Held || (read == os::FileRead::Whole && !session_whole(text) && !put_aside(closed));
    if (m->repo_held) return -1; // opened as a new one, what was in it would be written over when it is taken away again
    if (read == os::FileRead::Whole && session_whole(text)) session_read(text, s, scratch.arena);
    else if (read == os::FileRead::Whole) ui::toast("Che cosa c'era aperto l\xC3\xAC non si legge pi\xC3\xB9: si riparte da capo", ui::TagKind::Warn);
    const i32 at = s->count ? restore_repo(m, s->repos[0].folder, s->repos[0]) : repo_add(m, path); // (written as it was: the folder of its conversations is called so)
    if (at >= 0) m->changed = true;
    return at;
}

void repo_close(Model* m, u32 repo) {
    if (!closing_done()) return ui::toast("Un altro repository tolto adesso non \xC3\xA8 ancora salvato: riprova fra un momento", ui::TagKind::Warn);
    if (m->kept_in[0]) { // for when it is opened again
        Scratch scratch;
        SavedSession* s = push_new<SavedSession>(scratch.arena);
        collect_repo(*m, m->repos[repo], &s->repos[s->count++], scratch.arena);
        char path[1000];
        closed_path(*m, m->repos[repo].folder, path);
        format(g_closing.path, sizeof(g_closing.path), "%s", path);
        begin_writing(&g_closing, *s);
    }
    while (m->repos[repo].count) chat_close(m, repo, m->repos[repo].count - 1);
    runs_close(m->repos[repo].runs);
    if (m->repos[repo].files) files_close(m->repos[repo].files);
    if (m->repos[repo].past) past_close(m->repos[repo].past);
    if (m->repos[repo].sheets) sheets_free(m->repos[repo].sheets);
    for (u32 i = repo; i + 1 < m->count; ++i) m->repos[i] = m->repos[i + 1];
    --m->count;
    if (m->current > repo || m->current >= m->count) m->current = m->current ? m->current - 1 : 0;
    m->changed = true;
}

bool chat_open(Model* m, u32 repo, bool claude) {
    const i32 place = chat_add(m, repo, claude);
    if (place < 0) return false;
    m->repos[repo].current = static_cast<u32>(place);
    m->changed = true;
    chat_wake(m, repo, static_cast<u32>(place));
    return true;
}

bool chat_keep(Model* m, u32 repo, const SavedChat& kept) {
    if (!restore_chat(m, repo, kept)) return false;
    m->changed = true;
    return true;
}

void chat_wake(Model* m, u32 repo, u32 place) {
    Chat& chat = chat_at(m, repo, place);
    const Repo& r = m->repos[repo];
    if (!m->starts_programs) return;
    forget_program(&chat);
    chat.lost = false;
    if (!chat.elsewhere) chat.problem = nullptr;
    char line[1000] = "";
    if (!chat.claude) { // (below)
        if (chat.folder[0] && os::path_kind(chat.folder) != os::PathKind::Folder && os::path_kind(r.folder) == os::PathKind::Folder) { // where it was there is nothing any more (and it is not all the disk)
            chat.folder[0] = 0;
            m->changed = true;
        }
    } else if (chat.session[0] && conversation_exists(*m, r, chat)) {
        chat.talked = true;
        chat.looked_for = max_of(ui::now(), 0.001); // (others_update)
        app::request_frame();
        return;
    } else if (chat.talked) { // another in its place, without a word, would look as if this one had forgotten everything
        chat.lost = true;
        chat.elsewhere = 0;
        chat.problem = "La conversazione non c'\xC3\xA8 pi\xC3\xB9";
        chat.asks[0] = 0; // nobody can answer it any more
        chat.cut = false;
        m->changed = true;
        return;
    } else {
        new_session_id(chat.session);
        chat.name[0] = chat.asks[0] = 0; // what it was, and what it had asked, went with the conversation
        chat.cut = false;
        m->changed = true;
        format(line, sizeof(line), "%s --session-id %s", m->claude, chat.session);
    }
    begin_program(m, r, &chat, line);
}

void chats_look_around() { g_others.asked = true; }

void chat_begin_again(Model* m, u32 repo, u32 place) {
    chat_at(m, repo, place).talked = false;
    chat_wake(m, repo, place);
}

void chat_close(Model* m, u32 repo, u32 place) {
    Repo& r = m->repos[repo];
    Chat& chat = chat_at(m, repo, place);
    forget_program(&chat);
    reading_end(&chat);
    chat.used = false;
    for (u32 i = place; i + 1 < r.count; ++i) r.chats[i] = r.chats[i + 1];
    --r.count;
    if (r.current > place || r.current >= r.count) r.current = r.current ? r.current - 1 : 0;
    front_in_view(*m, &r);
    if (chats_in_view(*m, r).count < 2) r.one = false;
    repo_sizes_forget(&r);
    m->changed = true;
}

InView chats_in_view(const Model& m, const Repo& r) {
    InView v;
    for (u32 i = 0; i < r.count; ++i) {
        if (m.chats[r.chats[i]].away.is) continue;
        if (i == r.current) v.current = v.count;
        v.place[v.count++] = i;
    }
    return v;
}

bool chat_go_away(Model* m, u32 repo, u32 place) {
    u32 there = 0;
    for (const Chat& c : m->chats) there += c.used && c.away.is ? 1 : 0;
    if (there >= k_most_away) return false;
    Repo& r = m->repos[repo];
    chat_at(m, repo, place).away.is = true;
    front_in_view(*m, &r);
    if (chats_in_view(*m, r).count < 2) r.one = false;
    repo_sizes_forget(&r);
    m->changed = true;
    app::request_frame();
    return true;
}

void chat_come_back(Model* m, u32 repo, u32 place) {
    Repo& r = m->repos[repo];
    Away& away = chat_at(m, repo, place).away;
    away.is = away.row = false;
    r.current = place;
    repo_sizes_forget(&r);
    m->changed = true;
    app::request_frame();
}

bool chat_runs(const Chat& chat, char* name, usize capacity) {
    constexpr usize k_most_told = 48;
    name[0] = 0;
    if (!chat.terminal || chat.claude || chat.ended) return false;
    char what[400];
    format(what, sizeof(what), "%s", chat.running); // in a picture
    if (term::terminal_process_id(chat.terminal) ? !term::terminal_busy(chat.terminal, what, sizeof(what)) : !what[0]) return false;
    // It is for the title of a question: of a command as long as a page, how it begins.
    const Str whole = str_trim(what);
    usize n = 0;
    while (n < whole.len && n < k_most_told && whole.ptr[n] != '\n' && whole.ptr[n] != '\r') ++n;
    while (n < whole.len && n && (static_cast<u8>(whole.ptr[n]) & 0xC0) == 0x80) --n; // not in the middle of a letter
    format(name, capacity, n < whole.len ? "%s\xE2\x80\xA6" : "%s", n ? Str(whole.ptr, n) : Str("Un programma")); // (the system does not always say which)
    return true;
}

bool chat_resume(Model* m, u32 repo, Str session, Str name, u32* its_repo, u32* its_place) {
    if (!is_session_id(session)) return false;
    for (u32 r = 0; r < m->count; ++r)
        for (u32 c = 0; c < m->repos[r].count; ++c)
            if (str_eq(chat_at(m, r, c).session, session)) {
                *its_repo = r;
                *its_place = c;
                return true;
            }
    const i32 place = chat_add(m, repo, true);
    if (place < 0) return false;
    *its_repo = repo;
    *its_place = static_cast<u32>(place);
    Chat& chat = chat_at(m, repo, *its_place);
    format(chat.session, sizeof(chat.session), "%s", session);
    format(chat.name, sizeof(chat.name), "%s", name);
    chat.talked = m->changed = true;
    chat_wake(m, repo, *its_place);
    return true;
}

void chat_rename(Model* m, Chat* chat, Str name) {
    while (name.len && static_cast<u8>(name.ptr[name.len - 1]) <= ' ') --name.len;
    while (name.len && static_cast<u8>(name.ptr[0]) <= ' ') name = Str(name.ptr + 1, name.len - 1);
    if (str_eq(name, chat->name)) name = Str(); // it calls itself so already
    char own[sizeof(chat->own)];
    format(own, sizeof(own), "%s", name);
    if (str_eq(own, chat->own)) return;
    format(chat->own, sizeof(chat->own), "%s", own);
    m->changed = true;
}

void chats_swap(Model* m, Repo* r, u32 a, u32 b) {
    if (a >= r->count || b >= r->count || a == b) return;
    const u32 was = r->chats[a];
    r->chats[a] = r->chats[b];
    r->chats[b] = was;
    if (r->current == a) r->current = b; // the one the keyboard is in stays that one
    else if (r->current == b) r->current = a;
    m->changed = true;
}

void repo_move(Model* m, u32 from, u32 to) {
    if (from >= m->count || to >= m->count || from == to) return;
    Repo* const a = m->repos + min_of(from, to);
    Repo* const b = m->repos + max_of(from, to) + 1;
    if (from < to) std::rotate(a, a + 1, b);
    else std::rotate(a, b - 1, b);
    if (m->current == from) m->current = to;
    else if (from < m->current && m->current <= to) --m->current;
    else if (to <= m->current && m->current < from) ++m->current;
    m->changed = true;
}

bool chat_listens(const Chat& chat) {
    if (!chat.terminal || chat.ended) return false;
    if (!chat.claude || chat.doing != Doing::Unknown) return true;
    const bool marks = term::screen_state(term::terminal_lock(chat.terminal)).bracketed_paste;
    term::terminal_unlock(chat.terminal);
    return marks;
}

bool chat_say(Chat* chat, Str words) {
    const u64 before = chat->terminal ? screen_signs(chat->terminal) : 0;
    if (!chat_listens(*chat) || !term::terminal_paste(chat->terminal, words)) return false;
    // Together with the text, the Enter would be taken for a part of what is pasted.
    chat->enter_at = ui::now() + 0.15;
    chat->enter_over = before;
    ui::request_frame_in(0.15f);
    return true;
}

bool chat_new(const Chat& chat) {
    const Conversation* c = chat.conversation;
    return chat.claude && c && c->known && !c->talk.asked[0] && !c->talk.said[0] && !c->talk.recap[0] && !chat_works(chat);
}

const Talk* chat_talk(const Chat& chat) { return chat.conversation ? &chat.conversation->talk : nullptr; }

bool chat_conversation(const Chat& chat, const char** path, u32* grown) {
    const Conversation* c = chat.conversation;
    if (!c || !c->path[0]) return false;
    *path = c->path;
    *grown = c->grown;
    return true;
}

Str chat_question(const Chat& chat) {
    if (chat.ended) return {};
    if (!chat.conversation || !chat.conversation->known) return chat.asks; // asleep, or only just awake: as it was left
    const Talk* talk = chat_talk(chat);
    if (!chat.terminal || !talk->question[0]) return {};
    if (talk->chooses) return chat.doing != Doing::Resting ? Str(talk->question) : Str(); // (left open by a program that ended: the terminal has it no more)
    return talk->ended && chat.doing != Doing::Working && question_key(talk->question) != chat.heard ? Str(talk->question) : Str();
}

bool chat_cut(const Chat& c) { return c.cut && c.claude && !c.ended && !c.lost && !c.elsewhere && !c.go_on && c.doing != Doing::Working; }

void chat_go_on(Model* m, u32 repo, u32 place) {
    Chat& chat = chat_at(m, repo, place);
    if (!chat.terminal || chat.ended) chat_wake(m, repo, place);
    chat.go_on = (chat.terminal || chat.looked_for > 0) && chat.cut;
    chat.unseen = false;
    app::request_frame();
}

void chat_question_heard(Model* m, Chat* chat) {
    if (const Str question = chat_question(*chat); question.len) chat->heard = question_key(question);
    chat->asks[0] = 0;
    chat->unseen = chat->cut = false;
    m->changed = true;
    app::request_frame();
}

bool chat_waits(const Chat& c) { return !c.ended && (chat_question(c).len || chat_cut(c) || (c.terminal && (c.doing == Doing::Asking || c.unseen))); }

const Running* chat_busy(const Chat& c, u32* others) {
    constexpr i64 k_a_moment = 4; // seconds
    const Talk* const talk = chat_talk(c);
    if (others) *others = 0;
    if (!chat_works(c)) return nullptr;
    const i64 now = time_now();
    if (chat_tells(c)) {
        const Running& at = c.tells.at;
        ui::request_frame_in(now - at.since < 60 ? 1.0f : 10.0f);
        if (!at.what[0] || now - at.since < k_a_moment) return nullptr;
        if (others) *others = c.tells.others;
        return &at;
    }
    if (!talk) return nullptr;
    const Running* best = nullptr;
    u32 lasting = 0;
    for (u32 i = 0; i < talk->running_count; ++i) {
        const Running& r = talk->running[i];
        if (r.since < c.started) continue; // of a program that has ended, and it with that
        if (now - r.since < k_a_moment) {
            ui::request_frame_in(1.0f);
            continue;
        }
        ++lasting;
        if (!best || (best->task[0] && !r.task[0])) best = &r; // the one it is waiting for, before those that go on by themselves
    }
    if (best) ui::request_frame_in(now - best->since < 60 ? 1.0f : 10.0f); // its time
    if (others && lasting) *others = lasting - 1;
    return best;
}

void chat_tells_invent(Chat* chat, Str sequences, i64 ago) {
    term::terminal_feed(chat->terminal, sequences);
    if (!term::terminal_take_status_change(chat->terminal)) return;
    hear_programs(chat);
    chat->tells.when -= ago;
    chat->tells.at.since -= ago;
}

void chat_talk_invent(Chat* chat, Str lines) {
    if (!g_conversations.base) g_conversations = arena_create(CELERE_MB(16));
    chat->conversation = push_new<Conversation>(&g_conversations);
    chat->conversation->known = true;
    for (Str line; next_line(&lines, &line);) talk_line(&chat->conversation->talk, line);
}

Sheets* repo_sheets(Model* m, Repo* r) {
    if (!r->sheets) r->sheets = sheets_make(r->folder, m->notes_in);
    r->sheets->as_text = m->as_text;
    r->sheets->wrap = m->wrap;
    return r->sheets;
}

// In the middle: over the history while one is with git, which stays under it; or beside the chats.
void show_sheet(Model* m, Repo* r) {
    if (r->git) {
        r->git_file = true;
        return;
    }
    if (!r->beside) m->changed = true;
    r->beside = true;
}

void repo_git(Model* m, Repo* r, bool on) {
    if (r->git == on && !r->git_file) return;
    Sheets* const sheets = repo_sheets(m, r);
    if (repo_sheet(*r) && sheet_now(sheets)->there) sheet_left(sheets, sheet_now(sheets));
    sheets->take_focus = false;
    r->git = on;
    r->git_file = false;
    if (!on && r->files && (files_commit(r->files).len || files_day(r->files))) files_show_day(r->files, 0); // the files are all of them again
    app::request_frame();
}

void repo_close_sheet(Repo* r, u32 which) {
    const Sheet* const front = sheet_now(r->sheets);
    sheet_close(r->sheets, which);
    if (sheet_now(r->sheets) != front) r->git_file = false;
}

void repo_show_file(Model* m, Repo* r, Str path, i32 line, bool stays, Stretch piece) {
    sheet_open(repo_sheets(m, r), path, line, stays, piece);
    show_sheet(m, r);
}

void repo_show_site(Model* m, Repo* r, Str address) {
    sheet_open_site(repo_sheets(m, r), address);
    show_sheet(m, r);
}

void repo_show_change(Model* m, Repo* r, Str path) {
    repo_show_file(m, r, path, -1, false);
    sheet_open_change(r->sheets, path);
}

void repo_sizes_forget(Repo* r) {
    for (u32 i = 0; i < k_most_in_repo; ++i) r->wide[i] = r->tall[i] = 0;
}

} // namespace orbit
