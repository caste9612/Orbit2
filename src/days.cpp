#include "days.h"

#include "celere/core/arena.h"
#include "celere/core/parse.h"

#include <algorithm>

namespace orbit {
namespace {

Str from(Str text, usize at) { return at < text.len ? Str(text.ptr + at, text.len - at) : Str(); }

template <class T> T* add_one(T** items, u32* count, u32* room, Arena* arena) {
    if (*count == *room) {
        const u32 more = max_of(*room * 2, 32u);
        T* wider = push_array<T>(arena, more);
        for (u32 i = 0; i < *count; ++i) wider[i] = (*items)[i];
        *items = wider;
        *room = more;
    }
    return &((*items)[(*count)++] = T{});
}

usize tab_in(Str text) {
    usize at = 0;
    while (at < text.len && text.ptr[at] != '\t') ++at;
    return at;
}

void count(Day* day) {
    day->made = day->changed = day->gone = day->added = day->removed = 0;
    for (u32 i = 0; i < day->count; ++i) {
        const FileChange& f = day->files[i];
        ++(f.change == Change::New ? day->made : f.change == Change::Deleted ? day->gone : day->changed);
        day->added += f.added;
        day->removed += f.removed;
    }
}

// What the commits of a day did to each file, put together. The last commit comes first: how a file ended is the first thing
// said of it, and how it began the last.
void fold(History* h, Arena* arena) {
    if (!h->count) return;
    Day* day = &h->days[h->count - 1];
    std::stable_sort(h->touched, h->touched + h->touched_count, [](const DayFile& a, const DayFile& b) { return path_order(a.path, b.path) < 0; });
    day->files = push_array<FileChange>(arena, max_of(h->touched_count, 1u));
    day->count = 0;
    for (u32 i = 0; i < h->touched_count;) {
        FileChange file;
        file.path = h->touched[i].path;
        char began = 0, ended = 0;
        for (; i < h->touched_count && str_eq(h->touched[i].path, file.path); ++i) {
            const DayFile& t = h->touched[i];
            file.added += t.added;
            file.removed += t.removed;
            if (!t.kind) continue;
            if (!ended) ended = t.kind;
            began = t.kind;
        }
        if (!began || (began == 'A' && ended == 'D')) continue; // it came and went
        file.change = ended == 'D' ? Change::Deleted : began == 'A' ? Change::New : Change::Modified;
        file.counted = true;
        day->files[day->count++] = file;
    }
    h->touched_count = 0;
    count(day);
}

} // namespace

void history_line(History* h, Arena* arena, Str line) {
    if (!line.len) return;
    if (line.ptr[0] == '\x01') { // the date, what it comes from, what it is called
        i64 date = 0;
        line = from(line, 1);
        if (parse_i64(line, &date) != 8 || line.len < 9 || line.ptr[8] != '\t') return;
        const Str rest = from(line, 9);
        const usize parents = tab_in(rest);
        // (Commits brought from another branch may not be in the order of their dates: they go with the day being read.)
        if (!h->count || h->days[h->count - 1].date > date) {
            fold(h, arena);
            add_one(&h->days, &h->count, &h->room, arena)->date = static_cast<i32>(date);
            h->commit_room = 0;
        }
        Day* day = &h->days[h->count - 1];
        usize first = 0;
        while (first < parents && rest.ptr[first] != ' ') ++first;
        // The first commit of all comes from nothing: git has a name for that too.
        format(day->before, sizeof(day->before), "%s", first ? Str(rest.ptr, first) : Str("4b825dc642cb6eb9a060e54bf8d69288fbee4904"));
        *add_one(&day->commits, &day->commit_count, &h->commit_room, arena) = push_str_copy(arena, from(rest, parents + 1));
        return;
    }
    if (!h->count) return;
    if (line.ptr[0] == ':') { // ":100644 100644 a1b2 c3d4 M<tab>path"
        const usize tab = tab_in(line);
        if (tab == line.len || tab < 2) return;
        DayFile* t = add_one(&h->touched, &h->touched_count, &h->touched_room, arena);
        t->kind = line.ptr[tab - 1];
        t->path = git_plain_path(from(line, tab + 1), arena);
        return;
    }
    i64 added = 0, removed = 0;
    const usize first = parse_i64(line, &added);
    if (!first || first >= line.len || line.ptr[first] != '\t') return; // "-": not a text
    const Str rest = from(line, first + 1);
    const usize second = parse_i64(rest, &removed);
    if (!second || second >= rest.len || rest.ptr[second] != '\t') return;
    DayFile* t = add_one(&h->touched, &h->touched_count, &h->touched_room, arena);
    t->added = static_cast<u32>(clamp<i64>(added, 0, 99999999));
    t->removed = static_cast<u32>(clamp<i64>(removed, 0, 99999999));
    t->path = git_plain_path(from(rest, second + 1), arena);
}

void history_end(History* h, Arena* arena) { fold(h, arena); }

const Day* history_day(const History& h, i32 date) {
    for (u32 i = 0; i < h.count; ++i)
        if (h.days[i].date == date) return &h.days[i];
    return nullptr;
}

bool changes_together(const FileChange* committed, const FileChange* open, FileChange* out) {
    if (!committed || !open) {
        if (committed || open) *out = committed ? *committed : *open;
        return committed || open;
    }
    if (committed->change == Change::New && open->change == Change::Deleted) return false;
    *out = *open;
    if (open->change != Change::Deleted && open->change != Change::Conflict) out->change = committed->change == Change::New ? Change::New : Change::Modified;
    out->added += committed->added;
    out->removed += committed->removed;
    return true;
}

Day day_with_news(const Day* day, const GitNews& news, i32 date, Arena* arena) {
    Day out = day ? *day : Day{};
    out.date = date;
    if (!day) format(out.before, sizeof(out.before), "HEAD");
    const u32 of_day = day ? day->count : 0;
    out.files = push_array<FileChange>(arena, max_of(of_day + news.count, 1u));
    out.count = 0;
    for (u32 a = 0, b = 0; a < of_day || b < news.count;) {
        const i32 order = a == of_day ? 1 : b == news.count ? -1 : path_order(day->files[a].path, news.files[b].path);
        if (order < 0) out.files[out.count++] = day->files[a++];
        else if (order > 0) out.files[out.count++] = news.files[b++];
        else { // committed, and changed again since
            if (changes_together(&day->files[a++], &news.files[b++], &out.files[out.count])) ++out.count;
        }
    }
    count(&out);
    return out;
}

const FileChange* day_find(const Day& day, Str path) {
    const FileChange* const end = day.files + day.count;
    const FileChange* const at = std::lower_bound(static_cast<const FileChange*>(day.files), end, path, [](const FileChange& f, Str p) { return path_order(f.path, p) < 0; });
    return at != end && str_eq(at->path, path) ? at : nullptr;
}

i32 days_between(i32 before, i32 after) {
    const auto number = [](i32 date) { // of days, from the first of March of the year 0
        i32 year = date / 10000;
        const i32 month = date / 100 % 100, day = date % 100;
        if (month <= 2) --year;
        return year * 365 + year / 4 - year / 100 + year / 400 + (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    };
    return number(after) - number(before);
}

i32 day_before(i32 date) {
    i32 year = date / 10000, month = date / 100 % 100;
    if (date % 100 > 1) return date - 1;
    if (month == 1) return (year - 1) * 10000 + 1231;
    --month;
    const bool leap = (year % 4 == 0 && year % 100) || year % 400 == 0;
    const i32 last = month == 2 ? (leap ? 29 : 28) : month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31;
    return year * 10000 + month * 100 + last;
}

} // namespace orbit
