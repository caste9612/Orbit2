#include "wrote.h"

#include "lines_in.h"

namespace orbit {
namespace {

struct Part { // the conversation of an agent, and how far it has been read
    u64 name = 0, at = 0;
};

struct Reader { // of a chat
    char session[40] = "";
    u32 chat = 0; // its place in Model::chats
    char path[1200] = "", helpers[1200] = "";
    u64 at = 0;
    Part* parts = nullptr;
    u32 count = 0, room = 0;
};

struct Written {
    u64 file = 0;
    i64 when = 0;
    i32 chat = -1;
};

struct State {
    char repository[600] = "";
    Reader readers[k_most_in_repo];
    u32 count = 0;
    Arena arena; // all of it is the job's, while it goes
    Written* files = nullptr;
    u32 file_count = 0, file_room = 0;
    u32 reading = 0; // which of the readers, in the job
    JobHandle job;
    bool going = false;
    u32 now = 0, turn = 0;
    bool known = false;
};
State g;

template <typename T> void make_room(T** items, u32 count, u32* room) {
    if (count < *room) return;
    const u32 more = max_of(*room * 2, 32u);
    T* wider = push_array<T>(&g.arena, more);
    for (u32 i = 0; i < count; ++i) wider[i] = (*items)[i];
    *items = wider;
    *room = more;
}

u64 key_of(Str inside) { // Windows makes no difference between "Main.cpp" and "main.cpp"
    u64 key = k_hash_seed;
    for (usize i = 0; i < inside.len; ++i) {
        const char c = inside.ptr[i];
        key = (key ^ static_cast<u8>(c >= 'A' && c <= 'Z' ? c + 32 : c)) * 0x100000001B3ull;
    }
    return key;
}

void take_file(void*, Str path, i64 when) {
    char inside[1200];
    if (!path_inside(g.repository, path, inside, sizeof(inside))) return;
    const u64 key = key_of(inside);
    u32 i = 0;
    while (i < g.file_count && g.files[i].file != key) ++i;
    if (i == g.file_count) {
        make_room(&g.files, g.file_count, &g.file_room);
        g.files[g.file_count++] = {key, 0, -1};
    }
    if (when < g.files[i].when) return;
    g.files[i].when = when;
    g.files[i].chat = static_cast<i32>(g.readers[g.reading].chat);
}

void read_all(void*) {
    const auto take = [](Str line) { wrote_line(line, nullptr, take_file); };
    for (g.reading = 0; g.reading < g.count; ++g.reading) {
        Reader& r = g.readers[g.reading];
        lines_in(r.path, &r.at, 0, take);
        Scratch scratch;
        const os::DirList list = os::dir_list(r.helpers, scratch.arena);
        for (u32 i = 0; i < list.count; ++i) {
            const Str name = list.entries[i].name, end = ".jsonl";
            if (list.entries[i].is_dir || name.len < end.len || !str_eq(Str(name.ptr + name.len - end.len, end.len), end)) continue;
            const u64 key = hash_str(name);
            u32 p = 0;
            while (p < r.count && r.parts[p].name != key) ++p;
            if (p == r.count) {
                make_room(&r.parts, r.count, &r.room);
                r.parts[r.count++] = {key, 0};
            }
            char path[1500];
            format(path, sizeof(path), "%s/%s", r.helpers, name);
            lines_in(path, &r.parts[p].at, 0, take);
        }
    }
}

bool same_chats(const Model& m, const Repo& r) {
    if (!str_eq(g.repository, r.folder)) return false;
    u32 found = 0;
    for (u32 i = 0; i < r.count; ++i) {
        const Chat& chat = m.chats[r.chats[i]];
        if (!chat.claude || !chat.session[0]) continue;
        if (found == g.count || g.readers[found].chat != r.chats[i] || !str_eq(g.readers[found].session, chat.session)) return false;
        ++found;
    }
    return found == g.count;
}

} // namespace

u32 wrote_update(const Model& m, const Repo& r, u32 now) {
    if (g.going) {
        if (!job_done(g.job)) return 0;
        g.going = false;
        g.known = true;
        ++g.turn;
    }
    const bool same = same_chats(m, r);
    if (same && g.known && g.now == now) return g.turn;
    if (!same) {
        if (!g.arena.base) g.arena = arena_create(CELERE_MB(256));
        arena_reset(&g.arena);
        const u32 turn = g.turn;
        const Arena arena = g.arena;
        g = State{};
        g.arena = arena;
        g.turn = turn;
        format(g.repository, sizeof(g.repository), "%s", r.folder);
        char folder[256];
        if (claude_folder_name(r.folder, folder, sizeof(folder)))
            for (u32 i = 0; i < r.count; ++i) {
                const Chat& chat = m.chats[r.chats[i]];
                if (!chat.claude || !chat.session[0]) continue;
                Reader& reader = g.readers[g.count++];
                reader.chat = r.chats[i];
                format(reader.session, sizeof(reader.session), "%s", chat.session);
                format(reader.path, sizeof(reader.path), "%s/projects/%s/%s.jsonl", m.config, folder, chat.session);
                format(reader.helpers, sizeof(reader.helpers), "%s/projects/%s/%s/subagents", m.config, folder, chat.session);
            }
    }
    g.now = now;
    g.going = true;
    g.job = job_start(read_all, nullptr); // (as it ends it gives a frame)
    return 0;
}

i32 wrote_by(Str path) {
    if (g.going || !g.known) return -1;
    const u64 key = key_of(path);
    for (u32 i = 0; i < g.file_count; ++i)
        if (g.files[i].file == key) return g.files[i].chat;
    return -1;
}

void wrote_close() {
    if (g.going) job_wait(g.job);
    if (g.arena.base) arena_destroy(&g.arena);
    g = State{};
}

} // namespace orbit
