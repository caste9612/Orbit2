#include "session.h"

#include "celere/core/arena.h"
#include "celere/core/parse.h"
#include "claude_files.h"

namespace orbit {
namespace {

bool take_word(Str* line, Str word) { // "chat ..." -> "...", for the word "chat"
    if (line->len < word.len || !str_eq(Str(line->ptr, word.len), word)) return false;
    if (line->len > word.len && line->ptr[word.len] != ' ') return false;
    const usize taken = min_of(word.len + 1, line->len);
    *line = Str(line->ptr + taken, line->len - taken);
    return true;
}

template <usize N>
void name_into(Str name, char (&out)[N]) {
    format(out, sizeof(out), "%s", name);
}

// On one line, and back.
usize folded(Str text, char* out) {
    usize at = 0;
    for (usize i = 0; i < text.len; ++i) {
        const char c = text.ptr[i];
        if (c == '\r') continue;
        if (c == '\n' || c == '\\') out[at++] = '\\';
        out[at++] = c == '\n' ? 'n' : c;
    }
    return at;
}

Str unfolded(Str line, Arena* arena) {
    char* const out = static_cast<char*>(arena_push(arena, line.len + 1, 1));
    usize at = 0;
    for (usize i = 0; i < line.len; ++i) {
        const bool sign = line.ptr[i] == '\\' && i + 1 < line.len;
        if (sign) ++i;
        out[at++] = sign && line.ptr[i] == 'n' ? '\n' : line.ptr[i];
    }
    return Str(out, at);
}

usize place_line(const char* word, LinePlace at, char* out, usize room) { return at.top || at.caret ? format(out, room, "%s %u %u\n", word, at.top, at.caret) : 0; }

LinePlace place_of(Str line) {
    LinePlace at;
    i64 number = 0;
    const usize length = parse_i64(line, &number);
    if (!length || number < 0) return at;
    at.top = static_cast<u32>(min_of<i64>(number, 1u << 30));
    if (line.len > length + 1 && parse_i64(Str(line.ptr + length + 1, line.len - length - 1), &number) && number >= 0) at.caret = static_cast<u32>(min_of<i64>(number, 1u << 30));
    return at;
}

} // namespace

u64 key_of_path(Str text) {
    u64 key = k_hash_seed;
    for (usize i = 0; i < text.len; ++i) {
        const char c = text.ptr[i] == '\\' ? '/' : text.ptr[i] >= 'A' && text.ptr[i] <= 'Z' ? static_cast<char>(text.ptr[i] + 32) : text.ptr[i];
        key = hash_mix(key ^ static_cast<u8>(c));
    }
    return key;
}

bool session_whole(Str text) { // "front" is written after every repository
    for (Str line; next_line(&text, &line);)
        if (take_word(&line, "front")) return true;
    return false;
}

Str session_write(const SavedSession& s, Arena* arena) {
    constexpr usize k_line = 1500;
    usize room = 768 + k_most_key_choices * 64; // with the notices, the keys, the cursor
    for (u32 r = 0; r < s.count; ++r) {
        room += k_line * 3 + (s.repos[r].count + s.repos[r].file_count) * k_line;
        for (u32 c = 0; c < s.repos[r].count; ++c) room += s.repos[r].chats[c].writes.len * 2 + 16;
        for (usize i = 0; i < s.repos[r].folders.len; ++i) room += s.repos[r].folders.ptr[i] == '\n' ? 9 : 1;
        room += 9;
    }
    char* out = static_cast<char*>(arena_push(arena, room, 1));
    usize at = 0;
    for (u32 r = 0; r < s.count; ++r) {
        const SavedRepo& repo = s.repos[r];
        at += format(out + at, room - at, "repo %s\n", repo.folder);
        if (repo.color) at += format(out + at, room - at, "color %u\n", repo.color);
        if (repo.columns) at += format(out + at, room - at, "columns %u\n", repo.columns);
        const u32* const sizes[2] = {repo.wide, repo.tall};
        for (u32 k = 0; k < 2 && repo.wide[0]; ++k) {
            at += format(out + at, room - at, "%s", k ? "tall" : "wide");
            for (u32 i = 0; i < k_most_in_repo; ++i) at += format(out + at, room - at, " %u", sizes[k][i]);
            at += format(out + at, room - at, "\n");
        }
        for (u32 c = 0; c < repo.count; ++c) {
            const SavedChat& chat = repo.chats[c];
            if (chat.claude) at += format(out + at, room - at, "chat %s %s\n", chat.session, chat.name);
            else at += format(out + at, room - at, "shell\n");
            if (chat.own[0]) at += format(out + at, room - at, "named %s\n", chat.own);
            if (chat.reads) at += format(out + at, room - at, "reads\n");
            if (chat.writes.len) {
                at += format(out + at, room - at, "writes ");
                at += folded(chat.writes, out + at);
                out[at++] = '\n';
            }
            if (chat.heard) at += format(out + at, room - at, "heard %08x\n", chat.heard);
            if (chat.asks[0]) at += format(out + at, room - at, "asks %s\n", chat.asks);
            if (chat.talked) at += format(out + at, room - at, "talked\n");
            if (chat.cut) at += format(out + at, room - at, "cut\n");
            if (chat.folder[0]) at += format(out + at, room - at, "in %s\n", chat.folder);
            if (const Away& w = chat.away; w.width > 0) at += format(out + at, room - at, "%s %d %d %d %d%s%s\n", w.is ? "away" : "was-away", w.x, w.y, w.width, w.height, w.row ? " row" : "", w.above ? "" : " under");
        }
        if (repo.current) at += format(out + at, room - at, "current %u\n", repo.current);
        if (repo.one) at += format(out + at, room - at, "one\n");
        if (repo.beside) at += format(out + at, room - at, "beside %u%s\n", repo.beside, repo.beside_open ? " open" : "");
        at += place_line("notes", repo.notes, out + at, room - at);
        for (u32 f = 0; f < repo.file_count; ++f) {
            at += format(out + at, room - at, "file %s\n", repo.files[f]);
            at += place_line("at", repo.at[f], out + at, room - at);
        }
        if (repo.sheet) at += format(out + at, room - at, "sheet %u\n", repo.sheet);
        Str folders = repo.folders;
        for (Str line; next_line(&folders, &line);)
            if (line.len) at += format(out + at, room - at, "folder %s\n", line);
        if (repo.below) at += format(out + at, room - at, "below %u\n", repo.below);
        if (repo.run.command[0]) {
            at += format(out + at, room - at, "run %s\n", repo.run.name);
            if (repo.run.folder[0]) at += format(out + at, room - at, "run-in %s\n", repo.run.folder);
            at += format(out + at, room - at, "run-does ");
            at += folded(repo.run.command, out + at);
            out[at++] = '\n';
        }
    }
    at += format(out + at, room - at, "front %u\n", s.current);
    if (s.explorer) at += format(out + at, room - at, "explorer %u\n", s.explorer);
    if (s.lettering.size != k_text_size) at += format(out + at, room - at, "text %u\n", s.lettering.size);
    if (s.lettering.family[0]) at += format(out + at, room - at, "font %s\n", s.lettering.family);
    if (s.editor.size != k_text_size) at += format(out + at, room - at, "editor %u\n", s.editor.size);
    if (s.editor.family[0]) at += format(out + at, room - at, "editor-font %s\n", s.editor.family);
    if (s.as_text) at += format(out + at, room - at, "markdown text\n");
    if (s.wrap) at += format(out + at, room - at, "lines wrapped\n");
    if (!s.updates_itself) at += format(out + at, room - at, "updates asked\n");
    at += notices_write(s.notices, out + at, room - at);
    at += keys_write(s.keys, out + at, room - at);
    at += look_write(s.look, out + at, room - at);
    at += cursor_write(s.cursor, out + at, room - at);
    return Str(out, at);
}

static Away away_of(Str line, bool is) {
    Away w;
    i32* const numbers[] = {&w.x, &w.y, &w.width, &w.height};
    for (i32* n : numbers) {
        i64 value = 0;
        const usize length = parse_i64(line, &value);
        if (!length || value < -100000 || value > 100000) return {}; // of no window
        *n = static_cast<i32>(value);
        line = str_trim(str_part(line, length));
    }
    if (w.width < 100 || w.height < 100) return {};
    w.is = is;
    w.row = str_begins(line, "row");
    w.above = !str_ends(line, "under");
    return w;
}

void session_read(Str text, SavedSession* out, Arena* arena) {
    new (out) SavedSession(); // in its place: it is too large to go by the stack
    SavedRepo* repo = nullptr;
    for (Str line; next_line(&text, &line);) {
        if (line.len && line.ptr[line.len - 1] == '\r') --line.len;
        i64 number = 0;
        if (take_word(&line, "repo")) {
            repo = nullptr;
            if (!line.len || line.len >= sizeof(repo->folder) || out->count == k_most_repos) continue;
            repo = &out->repos[out->count++];
            format(repo->folder, sizeof(repo->folder), "%s", line);
        } else if (take_word(&line, "front")) {
            if (parse_i64(line, &number) && number > 0) out->current = static_cast<u32>(min_of<i64>(number, k_most_repos));
        } else if (take_word(&line, "explorer")) {
            if (parse_i64(line, &number) && number > 0) out->explorer = static_cast<u32>(min_of<i64>(number, 4000));
        } else if (take_word(&line, "text")) {
            if (parse_i64(line, &number)) out->lettering.size = static_cast<u32>(clamp<i64>(number, k_smallest_text, k_largest_text));
        } else if (take_word(&line, "font")) {
            if (line.len < sizeof(out->lettering.family)) format(out->lettering.family, sizeof(out->lettering.family), "%s", line);
        } else if (take_word(&line, "editor")) {
            if (parse_i64(line, &number)) out->editor.size = static_cast<u32>(clamp<i64>(number, k_smallest_text, k_largest_text));
        } else if (take_word(&line, "editor-font")) {
            if (line.len < sizeof(out->editor.family)) format(out->editor.family, sizeof(out->editor.family), "%s", line);
        } else if (take_word(&line, "markdown")) {
            out->as_text = str_eq(line, "text");
        } else if (take_word(&line, "lines")) {
            out->wrap = str_eq(line, "wrapped");
        } else if (take_word(&line, "updates")) {
            out->updates_itself = !str_eq(line, "asked");
        } else if (notices_read(line, &out->notices) || keys_read(line, &out->keys) || look_read(line, &out->look) || cursor_read(line, &out->cursor)) {
            continue;
        } else if (!repo) {
            continue;
        } else if (take_word(&line, "chat")) {
            const Str id(line.ptr, min_of<usize>(line.len, 36));
            if (!is_session_id(id) || repo->count == k_most_in_repo) continue;
            SavedChat& chat = repo->chats[repo->count++];
            format(chat.session, sizeof(chat.session), "%s", id);
            if (line.len > 37) name_into(Str(line.ptr + 37, line.len - 37), chat.name);
        } else if (take_word(&line, "named")) {
            if (repo->count) name_into(line, repo->chats[repo->count - 1].own);
        } else if (take_word(&line, "talked")) {
            if (repo->count) repo->chats[repo->count - 1].talked = true;
        } else if (take_word(&line, "cut")) {
            if (repo->count) repo->chats[repo->count - 1].cut = true;
        } else if (take_word(&line, "in")) {
            if (repo->count && line.len < sizeof(SavedChat::folder)) name_into(line, repo->chats[repo->count - 1].folder);
        } else if (const bool away = take_word(&line, "away"); away || take_word(&line, "was-away")) {
            if (repo->count) repo->chats[repo->count - 1].away = away_of(line, away);
        } else if (take_word(&line, "asks")) {
            if (repo->count) name_into(line, repo->chats[repo->count - 1].asks);
        } else if (take_word(&line, "reads")) {
            if (repo->count) repo->chats[repo->count - 1].reads = true;
        } else if (take_word(&line, "writes")) {
            if (repo->count) repo->chats[repo->count - 1].writes = unfolded(line, arena);
        } else if (take_word(&line, "one")) {
            repo->one = true;
        } else if (take_word(&line, "shell")) {
            if (repo->count < k_most_in_repo) repo->chats[repo->count++].claude = false;
        } else if (take_word(&line, "heard")) {
            u32 heard = 0;
            for (usize i = 0; i < line.len && i < 8; ++i) {
                const char c = line.ptr[i];
                heard = heard * 16 + static_cast<u32>(c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0);
            }
            if (repo->count) repo->chats[repo->count - 1].heard = heard;
        } else if (take_word(&line, "color")) {
            if (parse_i64(line, &number) && number > 0) repo->color = static_cast<u32>(min_of<i64>(number, 1000));
        } else if (take_word(&line, "columns")) {
            if (parse_i64(line, &number) && number > 0) repo->columns = static_cast<u32>(min_of<i64>(number, k_most_in_repo));
        } else if (const bool wide = take_word(&line, "wide"); wide || take_word(&line, "tall")) {
            f64 sizes[k_most_in_repo];
            if (!parse_list(line, ' ', sizes, k_most_in_repo)) continue;
            for (u32 i = 0; i < k_most_in_repo; ++i) (wide ? repo->wide : repo->tall)[i] = static_cast<u32>(clamp(sizes[i], 50.0, 20000.0));
        } else if (take_word(&line, "beside")) {
            const usize length = parse_i64(line, &number);
            if (!length || number <= 0) continue;
            repo->beside = static_cast<u32>(clamp<i64>(number, 100, 900));
            repo->beside_open = str_eq(Str(line.ptr + length, line.len - length), " open");
        } else if (take_word(&line, "file")) {
            if (line.len && line.len < sizeof(repo->files[0]) && repo->file_count < k_most_files) format(repo->files[repo->file_count++], sizeof(repo->files[0]), "%s", line);
        } else if (take_word(&line, "notes")) {
            repo->notes = place_of(line);
        } else if (take_word(&line, "at")) {
            if (repo->file_count) repo->at[repo->file_count - 1] = place_of(line);
        } else if (take_word(&line, "folder")) {
            if (!line.len) continue;
            if (!repo->folders.len) repo->folders.ptr = static_cast<char*>(arena_push(arena, text.len + line.len + 1, 1)); // there cannot be more of them
            char* const list = const_cast<char*>(repo->folders.ptr) + repo->folders.len;
            std::memcpy(list, line.ptr, line.len);
            list[line.len] = '\n';
            repo->folders.len += line.len + 1;
        } else if (take_word(&line, "below")) {
            if (parse_i64(line, &number) && number > 0) repo->below = static_cast<u32>(clamp<i64>(number, 100, 900));
        } else if (take_word(&line, "run")) {
            name_into(line, repo->run.name);
        } else if (take_word(&line, "run-in")) {
            if (line.len < sizeof(repo->run.folder)) name_into(line, repo->run.folder);
        } else if (take_word(&line, "run-does")) {
            const Str command = unfolded(line, arena);
            if (command.len < sizeof(repo->run.command)) name_into(command, repo->run.command);
        } else if (take_word(&line, "sheet")) {
            if (parse_i64(line, &number) && number > 0) repo->sheet = static_cast<u32>(min_of<i64>(number, k_most_files));
        } else if (take_word(&line, "current")) {
            if (parse_i64(line, &number) && number > 0) repo->current = static_cast<u32>(min_of<i64>(number, k_most_in_repo));
        }
    }
    if (out->current >= out->count) out->current = 0;
    for (u32 r = 0; r < out->count; ++r) {
        if (out->repos[r].current >= out->repos[r].count) out->repos[r].current = 0;
        if (out->repos[r].sheet > out->repos[r].file_count) out->repos[r].sheet = 0;
    }
}

} // namespace orbit
