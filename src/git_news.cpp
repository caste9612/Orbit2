#include "git_news.h"

#include "celere/core/arena.h"
#include "celere/core/parse.h"
#include "talk_line.h"

#include <algorithm>

namespace orbit {
namespace {

Str from(Str text, usize at) { return at < text.len ? Str(text.ptr + at, text.len - at) : Str(); }

// What is after the first `fields` words.
Str after_words(Str line, u32 fields) {
    usize at = 0;
    for (u32 i = 0; i < fields; ++i) {
        while (at < line.len && line.ptr[at] != ' ') ++at;
        ++at;
    }
    return from(line, at);
}

template <class T> T* add_one(T** items, u32* count, u32* room, Arena* arena) {
    if (*count == *room) {
        const u32 more = max_of(*room * 2, 64u);
        T* wider = push_array<T>(arena, more);
        for (u32 i = 0; i < *count; ++i) wider[i] = (*items)[i];
        *items = wider;
        *room = more;
    }
    return &(*items)[(*count)++];
}

void add_file(GitNews* news, Arena* arena, Str path, Change change, Str below) {
    path = git_plain_path(path, arena);
    if (!begins(path, below)) return;
    path = from(path, below.len);
    if (path.len && path.ptr[path.len - 1] == '/') --path.len; // a repository inside this one
    if (!path.len) return;
    *add_one(&news->files, &news->count, &news->room, arena) = FileChange{path, change};
}

} // namespace

Str git_plain_path(Str path, Arena* arena) {
    if (path.len < 2 || path.ptr[0] != '"' || path.ptr[path.len - 1] != '"') return push_str_copy(arena, path);
    char* out = static_cast<char*>(arena_push(arena, path.len, 1));
    usize length = 0;
    for (usize i = 1; i + 1 < path.len; ++i) {
        char c = path.ptr[i];
        if (c == '\\' && i + 2 < path.len) {
            c = path.ptr[++i];
            if (c >= '0' && c <= '7') {
                u32 value = 0;
                usize digits = 0;
                for (; digits < 3 && i + digits + 1 < path.len && path.ptr[i + digits] >= '0' && path.ptr[i + digits] <= '7'; ++digits)
                    value = value * 8 + static_cast<u32>(path.ptr[i + digits] - '0');
                i += digits - 1;
                c = static_cast<char>(value);
            } else if (c == 't') c = '\t';
            else if (c == 'n') c = '\n';
            else if (c == 'r') c = '\r';
        }
        out[length++] = c;
    }
    out[length] = 0;
    return Str(out, length);
}

i32 path_order(Str a, Str b) {
    const i32 order = std::memcmp(a.ptr, b.ptr, min_of(a.len, b.len));
    return order ? order : a.len < b.len ? -1 : a.len > b.len ? 1 : 0;
}

void git_status_line(GitNews* news, Arena* arena, Str line, Str below) {
    if (line.len < 3 || line.ptr[1] != ' ') return;
    switch (line.ptr[0]) {
    case '#':
        if (begins(line, "# branch.head ")) format(news->branch, sizeof(news->branch), "%s", from(line, 14));
        else if (begins(line, "# branch.oid ")) format(news->last, sizeof(news->last), "%s", from(line, 13));
        else if (begins(line, "# branch.ab +")) { // "+2 -1"
            i64 ahead = 0, behind = 0;
            const usize n = parse_i64(from(line, 13), &ahead);
            const Str rest = from(line, min_of(13 + n + 2, line.len));
            news->follows = n && parse_i64(rest, &behind);
            news->ahead = static_cast<u32>(clamp<i64>(ahead, 0, 99999));
            news->behind = static_cast<u32>(clamp<i64>(behind, 0, 99999));
        }
        break;
    case '1': { // 1 XY sub mH mI mW hH hI path
        if (line.len < 4) break;
        const char in_index = line.ptr[2], on_disk = line.ptr[3];
        const Change change = on_disk == 'D' || (in_index == 'D' && on_disk == '.') ? Change::Deleted : in_index == 'A' ? Change::New : Change::Modified;
        add_file(news, arena, after_words(line, 8), change, below);
        break;
    }
    case 'u': add_file(news, arena, after_words(line, 10), Change::Conflict, below); break;
    case '?': add_file(news, arena, from(line, 2), Change::New, below); break;
    case '!': {
        Str path = git_plain_path(from(line, 2), arena);
        if (!begins(path, below)) break;
        path = from(path, below.len);
        if (path.len && path.ptr[path.len - 1] == '/') --path.len;
        if (path.len) *add_one(&news->ignored, &news->ignored_count, &news->ignored_room, arena) = path;
        break;
    }
    default: break;
    }
}

void git_news_sort(GitNews* news) {
    std::sort(news->files, news->files + news->count, [](const FileChange& a, const FileChange& b) { return path_order(a.path, b.path) < 0; });
    std::sort(news->ignored, news->ignored + news->ignored_count, [](Str a, Str b) { return path_order(a, b) < 0; });
    // Taken out of the index and still on the disk, a file is said twice: once as gone and once as new. It is as it was changed.
    u32 kept = 0;
    for (u32 i = 0; i < news->count; ++i) {
        if (kept && str_eq(news->files[kept - 1].path, news->files[i].path)) news->files[kept - 1].change = Change::Modified;
        else news->files[kept++] = news->files[i];
    }
    news->count = kept;
}

void git_numstat_line(GitNews* news, Str line, Str below) {
    i64 added = 0, removed = 0;
    const usize first = parse_i64(line, &added);
    if (!first || first >= line.len || line.ptr[first] != '\t') return; // "-": not a text
    Str rest = from(line, first + 1);
    const usize second = parse_i64(rest, &removed);
    if (!second || second >= rest.len || rest.ptr[second] != '\t') return;
    Scratch scratch;
    const Str path = git_plain_path(from(rest, second + 1), scratch.arena);
    if (!begins(path, below)) return;
    if (FileChange* file = git_find(*news, from(path, below.len))) {
        file->added = static_cast<u32>(clamp<i64>(added, 0, 99999999));
        file->removed = static_cast<u32>(clamp<i64>(removed, 0, 99999999));
        file->counted = true;
    }
}

void git_news_total(GitNews* news) {
    news->added = news->removed = 0;
    for (u32 i = 0; i < news->count; ++i) {
        news->added += news->files[i].added;
        news->removed += news->files[i].removed;
    }
}

bool git_hunk(Str line, LineHunk* out) { // "@@ -12,3 +14,2 @@ what is around": a number alone is of one line
    if (!begins(line, "@@ -")) return false;
    i64 numbers[4] = {0, 1, 0, 1};
    Str rest = from(line, 4);
    for (u32 side = 0; side < 2; ++side) {
        for (u32 k = 0; k < 2; ++k) {
            if (k && (!rest.len || rest.ptr[0] != ',')) break;
            if (k) rest = from(rest, 1);
            const usize length = parse_i64(rest, &numbers[side * 2 + k]);
            if (!length || numbers[side * 2 + k] < 0 || numbers[side * 2 + k] > 0x7FFFFFFF) return false;
            rest = from(rest, length);
        }
        if (!begins(rest, side ? " @@" : " +")) return false;
        rest = from(rest, 2);
    }
    out->removed = static_cast<u32>(numbers[1]);
    out->added = static_cast<u32>(numbers[3]);
    out->line = static_cast<u32>(out->added && numbers[2] ? numbers[2] - 1 : numbers[2]);
    return true;
}

void file_diff_line(FileDiff* diff, Arena* arena, Str line) {
    constexpr u32 k_most_hunks = 200000, k_most_gone = 20000;
    constexpr usize k_longest = 4000, k_most_text = CELERE_MB(6);
    LineHunk hunk;
    if (git_hunk(line, &hunk)) {
        if (diff->count < k_most_hunks) *add_one(&diff->hunks, &diff->count, &diff->room, arena) = hunk;
    } else if (diff->count && begins(line, "-")) { // (before the first hunk it is "--- a/file")
        diff->whole = diff->whole && diff->gone_count < k_most_gone && arena->pos < k_most_text;
        if (!diff->whole) return;
        line = from(line, 1);
        if (line.len && line.ptr[line.len - 1] == '\r') --line.len;
        usize length = min_of(line.len, k_longest);
        while (length && length < line.len && (static_cast<u8>(line.ptr[length]) & 0xC0) == 0x80) --length; // not inside a letter
        *add_one(&diff->gone, &diff->gone_count, &diff->gone_room, arena) = push_str_copy(arena, Str(line.ptr, length));
    }
}

bool file_diff_has_gone(const FileDiff& diff) {
    u64 told = 0;
    for (u32 i = 0; i < diff.count; ++i) told += diff.hunks[i].removed;
    return diff.whole && told && told == diff.gone_count;
}

FileChange* git_find(const GitNews& news, Str path) {
    FileChange* const end = news.files + news.count;
    FileChange* const at = std::lower_bound(news.files, end, path, [](const FileChange& f, Str p) { return path_order(f.path, p) < 0; });
    return at != end && str_eq(at->path, path) ? at : nullptr;
}

bool git_changed_below(const GitNews& news, Str folder) {
    if (!folder.len) return news.count != 0;
    // The first path that is not before "folder/": those in the folder are one after the other.
    u32 low = 0, high = news.count;
    const auto before = [folder](Str p) {
        const i32 order = std::memcmp(p.ptr, folder.ptr, min_of(p.len, folder.len));
        if (order) return order < 0;
        return p.len <= folder.len || static_cast<u8>(p.ptr[folder.len]) < '/';
    };
    while (low < high) {
        const u32 middle = (low + high) / 2;
        if (before(news.files[middle].path)) low = middle + 1;
        else high = middle;
    }
    return low < news.count && news.files[low].path.len > folder.len && begins(news.files[low].path, folder) && news.files[low].path.ptr[folder.len] == '/';
}

bool git_ignores(const GitNews& news, Str path) {
    for (usize length = 1; length <= path.len; ++length) {
        if (length < path.len && path.ptr[length] != '/') continue;
        if (std::binary_search(news.ignored, news.ignored + news.ignored_count, Str(path.ptr, length), [](Str a, Str b) { return path_order(a, b) < 0; })) return true;
    }
    return false;
}

bool branch_name_ok(Str name) { // the rules of git check-ref-format, and nothing that a command line would read in another way
    if (!name.len || name.len > 120 || name.ptr[0] == '-' || name.ptr[0] == '/' || name.ptr[0] == '.' || name.ptr[name.len - 1] == '/' || name.ptr[name.len - 1] == '.') return false;
    if (str_eq(name, "HEAD") || str_eq(name, "@") || contains(name, "..") || contains(name, "//") || contains(name, "/.") || contains(name, "@{") || contains(name, ".lock/")) return false;
    if (name.len >= 5 && str_eq(Str(name.ptr + name.len - 5, 5), ".lock")) return false;
    for (usize i = 0; i < name.len; ++i) {
        const u8 c = static_cast<u8>(name.ptr[i]);
        if (c <= ' ' || c == 127 || c == '~' || c == '^' || c == ':' || c == '?' || c == '*' || c == '[' || c == '\\' || c == '"') return false;
    }
    return true;
}

} // namespace orbit
