#include "chats.h"

#include <cstdlib>
#include <random>

namespace orbit {
namespace {

// What a chat of Claude Code leaves in the environment of the programs it starts. If Orbit was started by one, its own
// chats must not take themselves for a part of that one.
constexpr const char* k_environment = "CLAUDECODE=\nCLAUDE_CODE_CHILD_SESSION=\nCLAUDE_CODE_SESSION_ID=\nCLAUDE_PID=\nCLAUDE_EFFORT=\n"
                                      "CLAUDE_CODE_MESSAGING_SOCKET=\nCLAUDE_CODE_MESSAGING_TOKEN=\nCLAUDE_CODE_CHILD_NOTES_DIR=\n"
                                      "CLAUDE_CODE_SESSION_ATTENDED=\nCLAUDE_CODE_STARTER_READS_FOLDER_SETTINGS=\nCLAUDE_CODE_ENTRYPOINT=\n"
                                      "CLAUDE_CODE_EXECPATH=\nAI_AGENT=";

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
    if (!claude_folder_name(repo.folder, folder, sizeof(folder))) return true; // it cannot be told: Claude Code says so itself
    format(path, sizeof(path), "%s/projects/%s/%s.jsonl", m.config, folder, chat.session);
    return os::path_kind(path) == os::PathKind::File;
}

void read_note(void* user) {
    Chat* chat = static_cast<Chat*>(user);
    Scratch scratch;
    Str text;
    chat->read_ok = os::file_read(chat->file, scratch.arena, &text) && claude_note_read(text, &chat->read);
}

void forget_program(Chat* chat) {
    os::watch_end(chat->watch);
    job_wait(chat->reading);
    if (chat->terminal) term::terminal_destroy(chat->terminal);
    chat->terminal = nullptr;
    chat->watch = 0;
    chat->read_asked = chat->read_going = false;
    chat->ended = chat->unseen = false;
    chat->doing = Doing::Unknown;
    chat->view = ui::TerminalState{};
}

void take_note(Model* m, Chat* chat) {
    const ClaudeNote& note = chat->read;
    if (chat->doing == Doing::Working && note.doing != Doing::Working) chat->unseen = true;
    if (note.doing == Doing::Working) chat->unseen = false;
    if (note.doing != Doing::Unknown) chat->doing = note.doing;
    if (!str_eq(chat->session, note.session)) { // cleared, or another one resumed from inside
        format(chat->session, sizeof(chat->session), "%s", note.session);
        m->changed = true;
    }
}

struct Saving {
    Arena arena;
    Str text;
    char path[700];
    JobHandle job;
};
Saving g_saving;

void collect(const Model& m, SavedSession* s) {
    for (u32 r = 0; r < m.count; ++r) {
        const Repo& repo = m.repos[r];
        SavedRepo& to = s->repos[s->count++];
        format(to.folder, sizeof(to.folder), "%s", repo.folder);
        to.current = repo.current;
        for (u32 c = 0; c < repo.count; ++c) {
            const Chat& chat = m.chats[repo.chats[c]];
            SavedChat& kept = to.chats[to.count++];
            kept.claude = chat.claude;
            format(kept.session, sizeof(kept.session), "%s", chat.session);
            format(kept.name, sizeof(kept.name), "%s", chat.name);
        }
    }
    s->current = m.current;
}

void save(Model* m) {
    if (!m->changed || !m->saved_in[0] || !job_done(g_saving.job)) return; // (a finished job gives a frame: then it is tried again)
    m->changed = false;
    Scratch scratch;
    SavedSession* s = push_new<SavedSession>(scratch.arena);
    collect(*m, s);
    if (!g_saving.arena.base) g_saving.arena = arena_create(CELERE_MB(4));
    arena_reset(&g_saving.arena);
    g_saving.text = session_write(*s, &g_saving.arena);
    format(g_saving.path, sizeof(g_saving.path), "%s", m->saved_in);
    g_saving.job = job_start([](void*) { os::file_write_atomic(g_saving.path, g_saving.text.ptr, g_saving.text.len); }, nullptr);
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
    return static_cast<i32>(r.count - 1);
}

i32 repo_add(Model* m, Str folder) {
    if (m->count == k_most_repos || !folder.len || folder.len >= sizeof(Repo::folder)) return -1;
    Repo& r = m->repos[m->count];
    r = Repo{};
    format(r.folder, sizeof(r.folder), "%s", folder);
    usize from = folder.len;
    while (from && folder.ptr[from - 1] != '\\' && folder.ptr[from - 1] != '/') --from;
    format(r.name, sizeof(r.name), "%s", from < folder.len ? Str(folder.ptr + from, folder.len - from) : folder); // "C:\" has no name of its own
    return static_cast<i32>(m->count++);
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
    Scratch scratch;
    Str text;
    if (!os::file_read(saved_in, scratch.arena, &text)) return;
    SavedSession* s = push_new<SavedSession>(scratch.arena);
    session_read(text, s);
    for (u32 r = 0; r < s->count; ++r) {
        const SavedRepo& from = s->repos[r];
        const i32 at = repo_add(m, from.folder);
        if (at < 0) continue;
        for (u32 c = 0; c < from.count; ++c) {
            const i32 place = chat_add(m, static_cast<u32>(at), from.chats[c].claude);
            if (place < 0) break;
            Chat& chat = chat_at(m, static_cast<u32>(at), static_cast<u32>(place));
            format(chat.session, sizeof(chat.session), "%s", from.chats[c].session);
            format(chat.name, sizeof(chat.name), "%s", from.chats[c].name);
        }
        m->repos[at].current = min_of(from.current, max_of(m->repos[at].count, 1u) - 1);
    }
    m->current = m->count ? min_of(s->current, m->count - 1) : 0;
}

void model_update(Model* m) {
    for (Chat& chat : m->chats) {
        if (!chat.used || !chat.terminal) continue;
        if (!chat.ended && term::terminal_ended(chat.terminal, &chat.exit_code)) {
            chat.ended = true;
            chat.unseen = false;
        }
        char title[256];
        if (term::terminal_take_title(chat.terminal, title, sizeof(title)) && chat.claude) {
            const Str name = title_name(title); // (that of a shell is a path, and says nothing)
            if (name.len && !str_eq(name, chat.name)) {
                usize fits = min_of(name.len, sizeof(chat.name) - 1);
                while (fits < name.len && fits && (static_cast<u8>(name.ptr[fits]) & 0xC0) == 0x80) --fits; // not in the middle of a letter
                format(chat.name, sizeof(chat.name), "%s", Str(name.ptr, fits));
                m->changed = true;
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
    save(m);
}

void model_save_now(Model* m) {
    job_wait(g_saving.job);
    save(m);
    job_wait(g_saving.job);
}

void model_close(Model* m) {
    for (Chat& chat : m->chats)
        if (chat.used) forget_program(&chat);
    if (g_saving.arena.base) arena_destroy(&g_saving.arena);
}

i32 repo_open(Model* m, Str folder) {
    while (folder.len > 3 && (folder.ptr[folder.len - 1] == '\\' || folder.ptr[folder.len - 1] == '/')) --folder.len;
    char path[600];
    if (folder.len >= sizeof(path)) return -1;
    format(path, sizeof(path), "%s", folder);
    if (os::path_kind(path) != os::PathKind::Folder) return -1;
    for (u32 i = 0; i < m->count; ++i)
        if (str_eq(m->repos[i].folder, path)) return static_cast<i32>(i);
    const i32 at = repo_add(m, path);
    if (at >= 0) m->changed = true;
    return at;
}

void repo_close(Model* m, u32 repo) {
    while (m->repos[repo].count) chat_close(m, repo, m->repos[repo].count - 1);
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

void chat_wake(Model* m, u32 repo, u32 place) {
    Chat& chat = chat_at(m, repo, place);
    const Repo& r = m->repos[repo];
    if (!m->starts_programs) return;
    forget_program(&chat);
    char line[1000] = "";
    if (!chat.claude) {
        // (below)
    } else if (chat.session[0] && conversation_exists(*m, r, chat)) {
        format(line, sizeof(line), "%s --resume %s", m->claude, chat.session);
    } else {
        new_session_id(chat.session);
        chat.name[0] = 0;
        m->changed = true;
        format(line, sizeof(line), "%s --session-id %s", m->claude, chat.session);
    }
    term::TerminalDesc desc;
    desc.command = line;
    desc.folder = r.folder;
    desc.environment = k_environment;
    desc.wake = [](void*) { app::request_frame(); };
    if (chat.claude) chat.terminal = term::terminal_create(desc);
    for (usize i = 0; !chat.claude && !chat.terminal && i < CELERE_ARRAY_COUNT(k_shells); ++i) {
        desc.command = k_shells[i].line;
        if (os::command_found(k_shells[i].name)) chat.terminal = term::terminal_create(desc);
    }
    chat.problem = chat.terminal ? nullptr : os::path_kind(r.folder) != os::PathKind::Folder ? "La cartella non c'\xC3\xA8 pi\xC3\xB9" : chat.claude ? "Claude Code non si avvia" : "Il terminale non si avvia";
    if (!chat.terminal || !chat.claude) return;
    format(chat.file, sizeof(chat.file), "%s/sessions/%u.json", m->config, term::terminal_process_id(chat.terminal));
    // The system gives the number of a process again: a file that is there already was left by another.
    chat.watch = os::file_watch(app::window(), chat.file, os::file_stamp(chat.file));
}

void chat_close(Model* m, u32 repo, u32 place) {
    Repo& r = m->repos[repo];
    Chat& chat = chat_at(m, repo, place);
    forget_program(&chat);
    chat.used = false;
    for (u32 i = place; i + 1 < r.count; ++i) r.chats[i] = r.chats[i + 1];
    --r.count;
    if (r.current > place || r.current >= r.count) r.current = r.current ? r.current - 1 : 0;
    if (r.count < 2) r.one = false;
    m->changed = true;
}

} // namespace orbit
