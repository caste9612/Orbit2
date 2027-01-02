#include "first_orbit.h"

#include "celere/core/arena.h"
#include "celere/core/json.h"
#include "celere/core/text.h"
#include "celere/core/utf8.h"
#include "claude_files.h"

namespace orbit {
namespace {

u64 turned(u64 v, int by) { return v << by | v >> (64 - by); }
void stir(u64 (&v)[4]) {
    v[0] += v[1];
    v[1] = turned(v[1], 13) ^ v[0];
    v[0] = turned(v[0], 32);
    v[2] += v[3];
    v[3] = turned(v[3], 16) ^ v[2];
    v[0] += v[3];
    v[3] = turned(v[3], 21) ^ v[0];
    v[2] += v[1];
    v[1] = turned(v[1], 17) ^ v[2];
    v[2] = turned(v[2], 32);
}

// SipHash-1-3 with a key of zeros: what names its files.
u64 name_of(Str text) {
    u64 v[4] = {0x736f6d6570736575ull, 0x646f72616e646f6dull, 0x6c7967656e657261ull, 0x7465646279746573ull};
    u64 word = 0;
    for (usize i = 0; i < text.len; ++i) {
        word |= static_cast<u64>(static_cast<u8>(text.ptr[i])) << (8 * (i % 8));
        if (i % 8 != 7) continue;
        v[3] ^= word;
        stir(v);
        v[0] ^= word;
        word = 0;
    }
    word |= static_cast<u64>(text.len) << 56;
    v[3] ^= word;
    stir(v);
    v[0] ^= word;
    v[2] ^= 0xFF;
    for (int i = 0; i < 3; ++i) stir(v);
    return v[0] ^ v[1] ^ v[2] ^ v[3];
}

FirstRepo* repo_of(FirstOrbit* o, Str folder) {
    while (folder.len > 3 && (folder.ptr[folder.len - 1] == '\\' || folder.ptr[folder.len - 1] == '/')) --folder.len;
    if (!folder.len || folder.len >= sizeof(FirstRepo::folder)) return nullptr;
    char path[sizeof(FirstRepo::folder)];
    format(path, sizeof(path), "%s", folder);
    for (u32 i = 0; i < o->count; ++i)
        if (path_same(o->repos[i].folder, path)) return o->repos + i;
    if (o->count == k_most_first_repos) return nullptr;
    FirstRepo* const r = new (o->repos + o->count++) FirstRepo();
    format(r->folder, sizeof(r->folder), "%s", folder);
    return r;
}

bool has_chat(const FirstOrbit& o, Str session) {
    for (u32 r = 0; r < o.count; ++r)
        for (u32 c = 0; c < o.repos[r].count; ++c)
            if (str_eq(o.repos[r].chats[c].session, session)) return true;
    return false;
}

Str with_plain_lines(Str text, Arena* arena) { // and without the mark some put at the beginning, and what is empty at its ends
    if (str_begins(text, "\xEF\xBB\xBF")) text = Str(text.ptr + 3, text.len - 3);
    char* const out = static_cast<char*>(arena_push(arena, text.len + 1, 1));
    usize length = 0;
    for (usize i = 0; i < text.len; ++i)
        if (text.ptr[i] != '\r') out[length++] = text.ptr[i];
    while (length && static_cast<u8>(out[length - 1]) <= ' ') --length;
    usize from = 0;
    while (from < length && out[from] == '\n') ++from;
    return Str(out + from, length - from);
}

} // namespace

bool first_window(Str json, FirstWindow* out) {
    Scratch scratch;
    *out = {};
    const Str key = json_string(json, "key", scratch.arena), folder = json_string(json, "folder", scratch.arena);
    if (!key.len || key.len >= sizeof(out->key)) return false;
    format(out->key, sizeof(out->key), "%s", key);
    if (folder.len < sizeof(out->folder)) format(out->folder, sizeof(out->folder), "%s", folder);
    return true;
}

void first_file(Str key, Str what, char (&out)[32]) {
    char text[sizeof(FirstWindow::key) + sizeof(FirstWindow::folder) + 4];
    format(text, sizeof(text), "%s%s%s\xFF", key, what.len ? "|" : "", what);
    format(out, sizeof(out), "%016llx.json", name_of(text));
}

void first_repos(Str json, FirstOrbit* out) {
    Str repos, one;
    if (!json_member(json, "repos", &repos)) return;
    while (json_next(&repos, &one)) {
        Scratch scratch;
        if (json_kind(one) == JsonKind::Text) repo_of(out, json_unescaped(one, scratch.arena));
    }
}

void first_terminals(Str json, FirstOrbit* out) {
    Str repos, one;
    if (!json_member(json, "repos", &repos)) return;
    while (json_next(&repos, &one)) {
        Scratch scratch;
        FirstRepo* const r = repo_of(out, json_string(one, "root", scratch.arena));
        Str tabs, tab;
        if (!r || !json_member(one, "tabs", &tabs)) continue;
        while (r->count < k_most_first_chats && json_next(&tabs, &tab)) {
            Str chat;
            if (!json_member(tab, "chat", &chat) || json_kind(chat) != JsonKind::Object) continue; // a shell, or one that was never used
            const Str session = json_string(chat, "id", scratch.arena), folder = json_string(chat, "cwd", scratch.arena);
            if (!is_session_id(session) || has_chat(*out, session)) continue;
            SavedChat* const c = new (r->chats + r->count++) SavedChat();
            format(c->session, sizeof(c->session), "%s", session);
            const Str itself = json_string(tab, "autoTitle", scratch.arena), own = json_string(tab, "customTitle", scratch.arena);
            format(c->name, sizeof(c->name), "%s", title_name(itself));
            format(c->own, sizeof(c->own), "%s", own);
            c->talked = true;
            if (folder.len && folder.len < sizeof(c->folder)) {
                format(c->folder, sizeof(c->folder), "%s", folder);
                if (path_same(c->folder, r->folder)) c->folder[0] = 0;
            }
        }
    }
}

Str first_notes(Str ours, Str theirs, Arena* arena) {
    if (!utf8_valid(theirs)) return {};
    const Str more = with_plain_lines(theirs, arena), now = with_plain_lines(ours, arena);
    if (!more.len || str_has(now, more)) return {};
    return push_strf(arena, "%s%s%s\n", now, now.len ? "\n\n" : "", more);
}

} // namespace orbit
