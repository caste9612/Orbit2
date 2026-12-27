#include "files.h"

#include "celere/core/parse.h"

#include <algorithm>

namespace orbit {
namespace {

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

bool name_before(Str a, Str b) {
    const usize n = min_of(a.len, b.len);
    for (usize i = 0; i < n; ++i) {
        const u8 x = static_cast<u8>(lower(a.ptr[i])), y = static_cast<u8>(lower(b.ptr[i]));
        if (x != y) return x < y;
    }
    return a.len < b.len;
}

Str name_of(Str path) {
    usize at = path.len;
    while (at && path.ptr[at - 1] != '/') --at;
    return Str(path.ptr + at, path.len - at);
}
Str folder_of(Str path) { // "" for what is in the repository itself
    const usize name = name_of(path).len;
    return Str(path.ptr, path.len > name ? path.len - name - 1 : 0);
}
bool begins(Str text, Str with) { return text.len >= with.len && std::memcmp(text.ptr, with.ptr, with.len) == 0; }

struct Entry {
    Str name;
    bool folder = false;
};

struct Folder {
    bool used = false, open = false;
    bool old = true;      // to be read (again)
    bool ready = false;   // read at least once
    bool reading = false;
    char path[520] = "";
    char whole[1200] = "";
    Arena arena, next; // what is shown, and what the job is reading
    Entry *entries = nullptr, *next_entries = nullptr;
    u32 count = 0, next_count = 0;
    bool next_ok = false;
    JobHandle job;
};

void read_folder(void* user) {
    Folder* f = static_cast<Folder*>(user);
    if (!f->next.base) f->next = arena_create(CELERE_MB(64));
    arena_reset(&f->next);
    Scratch scratch;
    const os::DirList list = os::dir_list(f->whole, scratch.arena);
    f->next_ok = list.ok;
    f->next_count = 0;
    f->next_entries = push_array<Entry>(&f->next, max_of(list.count, 1u));
    for (u32 i = 0; i < list.count; ++i) {
        const os::DirEntry& e = list.entries[i];
        if (str_eq(e.name, ".git")) continue;
        f->next_entries[f->next_count++] = {push_str_copy(&f->next, e.name), e.is_dir};
    }
    std::sort(f->next_entries, f->next_entries + f->next_count, [](const Entry& a, const Entry& b) {
        if (a.folder != b.folder) return a.folder;
        return name_before(a.name, b.name);
    });
}

enum class Step : u8 { None, Where, Status, Lines, Count }; // what is being asked to git, one thing after the other

struct Lit {
    char path[520] = "";
    f64 until = 0;
};

constexpr const char* k_unwatched[] = {".git/objects", ".git/logs", ".git/lfs", "node_modules"};

} // namespace

struct Files {
    Arena arena; // this, and the folders
    char repository[600] = "";
    Folder* folders[k_most_folders] = {};
    u32 folder_count = 0;
    u32 watch = 0;
    bool in_view = false;
    bool invented = false;

    // git
    Arena news_arena, next_arena;
    GitNews news, next;
    bool in_git = false, asked_once = false;
    bool git_old = true;
    Step step = Step::None;
    os::Command* command = nullptr;
    char below[520] = ""; // the folder that was opened, from the root of its repository
    bool where_known = false;
    f64 git_started = 0, git_due = 0;
    JobHandle counting;

    // what is shown
    Arena rows_arena;
    FileRow* rows = nullptr;
    u32 row_count = 0;
    bool rows_old = true;
    char chosen[520] = "";
    bool reveal = false;
    Lit lit[24];

    // the search
    char words[128] = "";
    Arena names_arena;
    Str* names = nullptr;
    u32 name_count = 0, name_room = 0;
    os::Command* naming = nullptr;
    bool names_old = true;
};

namespace {

Folder* folder_at(const Files* f, Str path) {
    for (u32 i = 0; i < f->folder_count; ++i)
        if (str_eq(f->folders[i]->path, path)) return f->folders[i];
    return nullptr;
}

Folder* folder_open(Files* f, Str path) {
    if (Folder* there = folder_at(f, path)) {
        there->open = true;
        return there;
    }
    if (path.len >= sizeof(Folder::path)) return nullptr;
    Folder* place = nullptr;
    if (f->folder_count < k_most_folders) {
        place = f->folders[f->folder_count++] = push_new<Folder>(&f->arena);
    } else {
        for (u32 i = 1; i < f->folder_count && !place; ++i)
            if (!f->folders[i]->open && !f->folders[i]->reading) place = f->folders[i]; // one that was closed
        if (!place) return nullptr;
    }
    const Arena now = place->arena, next = place->next;
    *place = Folder{};
    place->arena = now;
    place->next = next;
    place->used = place->open = true;
    format(place->path, sizeof(place->path), "%s", path);
    format(place->whole, sizeof(place->whole), "%s%s%s", f->repository, path.len ? "/" : "", path);
    return place;
}

void update_folders(Files* f) {
    for (u32 i = 0; i < f->folder_count; ++i) {
        Folder& d = *f->folders[i];
        if (d.reading && job_done(d.job)) {
            d.reading = false;
            const Arena was = d.arena;
            d.arena = d.next;
            d.next = was;
            d.entries = d.next_entries;
            d.count = d.next_ok ? d.next_count : 0;
            if (!d.next_ok && i) d.open = false; // it is gone
            d.ready = true;
            f->rows_old = true;
        }
        if (d.old && d.open && !d.reading) {
            d.old = false;
            d.reading = true;
            d.job = job_start(read_folder, &d);
        }
    }
}

void light(Files* f, Str path, f64 until) {
    if (path.len >= sizeof(Lit::path)) return;
    Lit* place = &f->lit[0];
    for (Lit& l : f->lit) {
        if (str_eq(l.path, path)) {
            place = &l;
            break;
        }
        if (l.until < place->until) place = &l;
    }
    format(place->path, sizeof(place->path), "%s", path);
    place->until = until;
}

void all_old(Files* f) {
    for (u32 i = 0; i < f->folder_count; ++i) f->folders[i]->old = true;
    f->git_old = f->names_old = true;
}

void take_changes(Files* f) {
    Scratch scratch;
    os::TreeChanges changes;
    if (!f->watch || !os::tree_changed(f->watch, scratch.arena, &changes)) return;
    if (changes.lost) all_old(f);
    for (u32 i = 0; i < changes.count; ++i) {
        const Str path = changes.items[i].path;
        if (begins(path, ".git/") || str_eq(path, ".git")) { // a commit, a file put in the index, another branch
            f->git_old = true;
            continue;
        }
        if (changes.items[i].names) {
            if (Folder* d = folder_at(f, folder_of(path))) d->old = true;
            if (Folder* d = folder_at(f, path)) d->old = true; // a folder that comes back: what it holds is not told
        }
        if (git_ignores(f->news, path)) continue; // what a build writes says nothing of the repository
        if (changes.items[i].names) f->names_old = true;
        f->git_old = true;
        light(f, path, ui::now() + k_lit);
    }
}

// ---- git -------------------------------------------------------------------------------------------------

// New files are not counted by git: here, and not the ones that are not texts or are very large.
void count_new_lines(void* user) {
    Files* f = static_cast<Files*>(user);
    u32 read = 0;
    u64 bytes = 0;
    for (u32 i = 0; i < f->next.count; ++i) {
        FileChange& file = f->next.files[i];
        if (file.change != Change::New || file.counted) continue;
        if (read >= 4000 || bytes >= CELERE_MB(64)) { // so many are not somebody's work: a folder that git should ignore
            f->next.partial = true;
            break;
        }
        Scratch scratch;
        char path[1200];
        format(path, sizeof(path), "%s/%s", f->repository, file.path);
        u64 size = 0;
        Str text;
        if (!os::file_size(path, &size) || size > CELERE_MB(2) || !os::file_read(path, scratch.arena, &text)) continue;
        ++read;
        bytes += size;
        if (std::memchr(text.ptr, 0, min_of<usize>(text.len, 8000))) continue;
        u32 lines = text.len && text.ptr[text.len - 1] != '\n' ? 1 : 0;
        for (const char *at = text.ptr, *end = text.ptr + text.len; at < end && (at = static_cast<const char*>(std::memchr(at, '\n', static_cast<usize>(end - at)))) != nullptr; ++at) ++lines;
        file.added = lines;
        file.counted = true;
    }
    git_news_total(&f->next);
}

void git_finished(Files* f, bool in_git) {
    f->in_git = in_git;
    f->asked_once = true;
    f->step = Step::None;
    if (in_git) {
        const Arena was = f->news_arena;
        f->news_arena = f->next_arena;
        f->next_arena = was;
        f->news = f->next;
    } else {
        f->news = GitNews{};
    }
    f->next = GitNews{};
    f->rows_old = true;
    const f64 took = ui::now() - f->git_started;
    f->git_due = ui::now() + clamp(took * 2.0, 0.3, 10.0); // a very large repository is not asked without a pause
}

void update_git(Files* f) {
    if (f->step == Step::None) {
        if (!f->git_old) return;
        const f64 wait = f->git_due - ui::now();
        if (wait > 0) {
            ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
            return;
        }
        f->git_old = false;
        f->git_started = ui::now();
        if (!f->next_arena.base) f->next_arena = arena_create(CELERE_MB(256));
        arena_reset(&f->next_arena);
        f->next = GitNews{};
        f->step = f->where_known ? Step::Status : Step::Where;
        f->command = git_start(f->repository, f->where_known ? "status --porcelain=v2 --branch --untracked-files=all --ignored=matching --no-renames" : "rev-parse --show-prefix");
        if (!f->command) git_finished(f, false);
        return;
    }
    if (f->step == Step::Count) {
        if (job_done(f->counting)) git_finished(f, true);
        return;
    }
    Scratch scratch;
    Str* lines = nullptr;
    const u32 count = os::command_lines(f->command, scratch.arena, &lines);
    for (u32 i = 0; i < count; ++i) {
        if (f->step == Step::Where) format(f->below, sizeof(f->below), "%s", lines[i]);
        else if (f->step == Step::Status) git_status_line(&f->next, &f->next_arena, lines[i], f->below);
        else git_numstat_line(&f->next, lines[i], f->below);
    }
    i32 code = 0;
    if (!os::command_ended(f->command, &code)) return;
    os::command_close(f->command);
    f->command = nullptr;
    if (code != 0 && f->step != Step::Lines) { // (with no commit yet there is nothing to count from)
        git_finished(f, false);
        return;
    }
    if (f->step == Step::Where) {
        f->where_known = true;
        f->step = Step::Status;
        f->command = git_start(f->repository, "status --porcelain=v2 --branch --untracked-files=all --ignored=matching --no-renames");
    } else if (f->step == Step::Status) {
        git_news_sort(&f->next);
        f->step = Step::Lines;
        f->command = git_start(f->repository, "diff --numstat --no-renames HEAD");
    } else {
        f->step = Step::Count;
        f->counting = job_start(count_new_lines, f);
        return;
    }
    if (!f->command) git_finished(f, false);
}

// ---- the search --------------------------------------------------------------------------------------------

void update_names(Files* f) {
    if (!f->words[0] || f->invented) return;
    if (!f->naming && f->names_old) {
        f->names_old = false;
        if (!f->names_arena.base) f->names_arena = arena_create(CELERE_MB(256));
        arena_reset(&f->names_arena);
        f->names = nullptr;
        f->name_count = f->name_room = 0;
        f->naming = git_start(f->repository, "ls-files --cached --others --exclude-standard");
        return;
    }
    if (!f->naming) return;
    Scratch scratch;
    Str* lines = nullptr;
    const u32 count = os::command_lines(f->naming, scratch.arena, &lines);
    if (f->name_count + count > f->name_room) {
        const u32 room = max_of((f->name_count + count) * 2, 1024u);
        Str* wider = push_array<Str>(&f->names_arena, room);
        for (u32 i = 0; i < f->name_count; ++i) wider[i] = f->names[i];
        f->names = wider;
        f->name_room = room;
    }
    for (u32 i = 0; i < count; ++i) f->names[f->name_count++] = push_str_copy(&f->names_arena, lines[i]);
    if (count) f->rows_old = true;
    if (os::command_ended(f->naming)) {
        os::command_close(f->naming);
        f->naming = nullptr;
    }
}

bool has_words(Str text, Str words) { // lower and upper case are the same
    for (usize at = 0; at + words.len <= text.len; ++at) {
        usize i = 0;
        while (i < words.len && lower(text.ptr[at + i]) == lower(words.ptr[i])) ++i;
        if (i == words.len) return true;
    }
    return false;
}

// ---- the rows --------------------------------------------------------------------------------------------------

struct Rows {
    FileRow* items = nullptr;
    u32 count = 0, room = 0;
};

FileRow* add_row(Rows* rows, Arena* arena) {
    if (rows->count == rows->room) {
        const u32 room = max_of(rows->room * 2, 256u);
        FileRow* wider = push_array<FileRow>(arena, room);
        for (u32 i = 0; i < rows->count; ++i) wider[i] = rows->items[i];
        rows->items = wider;
        rows->room = room;
    }
    rows->items[rows->count] = FileRow{};
    return &rows->items[rows->count++];
}

void describe(const Files* f, FileRow* row) {
    if (const FileChange* c = git_find(f->news, row->path)) {
        row->change = c->change;
        row->added = c->added;
        row->removed = c->removed;
    }
    if (row->folder) row->changed_below = git_changed_below(f->news, row->path);
    row->ignored = git_ignores(f->news, row->path);
}

void add_folder(const Files* f, Rows* rows, Arena* arena, const Folder& d, u32 depth) {
    // The files that are gone, where they would be: git knows them, the disk does not.
    Scratch scratch;
    Str* gone = push_array<Str>(scratch.arena, max_of(f->news.count, 1u));
    u32 gone_count = 0;
    for (u32 i = 0; i < f->news.count; ++i)
        if (f->news.files[i].change == Change::Deleted && str_eq(folder_of(f->news.files[i].path), d.path)) gone[gone_count++] = name_of(f->news.files[i].path);
    std::sort(gone, gone + gone_count, [](Str a, Str b) { return name_before(a, b); });
    u32 next_gone = 0;
    for (u32 i = 0; i <= d.count; ++i) {
        const Entry* e = i < d.count ? &d.entries[i] : nullptr;
        while (next_gone < gone_count && (!e || (!e->folder && name_before(gone[next_gone], e->name)))) {
            FileRow* row = add_row(rows, arena);
            row->name = push_str_copy(arena, gone[next_gone++]);
            row->path = push_strf(arena, "%s%s%s", d.path, d.path[0] ? "/" : "", row->name);
            row->depth = depth;
            describe(f, row);
        }
        if (!e) break;
        const Str path = push_strf(arena, "%s%s%s", d.path, d.path[0] ? "/" : "", e->name);
        const Folder* inside = e->folder ? folder_at(f, path) : nullptr;
        FileRow* row = add_row(rows, arena);
        row->name = push_str_copy(arena, e->name);
        row->path = path;
        row->depth = depth;
        row->folder = e->folder;
        row->open = inside && inside->open;
        describe(f, row);
        if (row->open && inside->ready && depth < 40) add_folder(f, rows, arena, *inside, depth + 1);
    }
}

void make_rows(Files* f) {
    f->rows_old = false;
    if (!f->rows_arena.base) f->rows_arena = arena_create(CELERE_MB(256));
    arena_reset(&f->rows_arena);
    Rows rows;
    if (f->words[0]) {
        // First those whose name has the words, then those that have them in the names of their folders.
        for (u32 pass = 0; pass < 2; ++pass)
            for (u32 i = 0; i < f->name_count && rows.count < 300; ++i) {
                const bool in_name = has_words(name_of(f->names[i]), f->words);
                if (pass == 0 ? !in_name : in_name || !has_words(f->names[i], f->words)) continue;
                FileRow* row = add_row(&rows, &f->rows_arena);
                row->path = push_str_copy(&f->rows_arena, f->names[i]);
                row->name = name_of(row->path);
                describe(f, row);
            }
    } else if (f->folder_count) {
        add_folder(f, &rows, &f->rows_arena, *f->folders[0], 0);
    }
    f->rows = rows.items;
    f->row_count = rows.count;
}

} // namespace

os::Command* git_start(const char* folder, const char* arguments) {
    char line[1000];
    format(line, sizeof(line), "git.exe --no-optional-locks -c core.quotePath=false %s", arguments);
    os::CommandStart start;
    start.folder = folder;
    start.wake = [](void*) { app::request_frame(); };
    return os::command_start(line, start);
}

Files* files_open(const char* repository) {
    Files* f = arena_new_root<Files>(CELERE_MB(16));
    format(f->repository, sizeof(f->repository), "%s", repository);
    folder_open(f, "");
    return f;
}

void files_leave(Files* f) {
    if (!f->in_view) return;
    f->in_view = false;
    os::watch_end(f->watch);
    f->watch = 0;
}

void files_close(Files* f) {
    files_leave(f);
    if (f->command) os::command_close(f->command);
    if (f->naming) os::command_close(f->naming);
    job_wait(f->counting);
    for (u32 i = 0; i < f->folder_count; ++i) {
        job_wait(f->folders[i]->job);
        if (f->folders[i]->arena.base) arena_destroy(&f->folders[i]->arena);
        if (f->folders[i]->next.base) arena_destroy(&f->folders[i]->next);
    }
    for (Arena* a : {&f->news_arena, &f->next_arena, &f->rows_arena, &f->names_arena})
        if (a->base) arena_destroy(a);
    Arena own = f->arena; // it is in there itself
    arena_destroy(&own);
}

void files_update(Files* f) {
    if (!f->invented) {
        if (!f->in_view) {
            f->in_view = true;
            f->watch = os::tree_watch(app::window(), f->repository, {k_unwatched, CELERE_ARRAY_COUNT(k_unwatched)});
            all_old(f);
        }
        take_changes(f);
        update_folders(f);
        update_git(f);
        update_names(f);
    }
    if (f->rows_old) make_rows(f);
    if (f->invented) return;
    f64 next = 0;
    for (const Lit& l : f->lit)
        if (l.until > ui::now() && (next == 0 || l.until < next)) next = l.until;
    if (next > 0) ui::request_frame_in(static_cast<f32>(next - ui::now()) + 0.01f); // to put it out
}

u32 files_rows(const Files* f, const FileRow** rows) {
    *rows = f->rows;
    return f->row_count;
}
const GitNews& files_news(const Files* f) { return f->news; }
bool files_in_git(const Files* f) { return f->in_git; }
bool files_reading(const Files* f) { return f->words[0] ? f->naming != nullptr && !f->row_count : !f->folders[0]->ready; }

bool file_lit(const Files* f, Str path) {
    for (const Lit& l : f->lit)
        if (l.until > 0 && (f->invented || l.until > ui::now()) && str_eq(l.path, path)) return git_find(f->news, path) != nullptr;
    return false;
}

void folder_toggle(Files* f, Str path) {
    Folder* d = folder_at(f, path);
    if (d && d->open) d->open = false;
    else if (Folder* opened = folder_open(f, path)) opened->old = true;
    f->rows_old = true;
}

void folders_close(Files* f) {
    for (u32 i = 1; i < f->folder_count; ++i) f->folders[i]->open = false;
    f->rows_old = true;
}

Str files_chosen(const Files* f) { return f->chosen; }
void files_choose(Files* f, Str path) {
    if (path.len < sizeof(f->chosen)) format(f->chosen, sizeof(f->chosen), "%s", path);
}

void files_reveal(Files* f, Str path) {
    if (!path.len || path.len >= sizeof(f->chosen)) return;
    if (f->words[0]) files_find(f, "");
    files_choose(f, path);
    for (usize i = 0; i < path.len; ++i)
        if (path.ptr[i] == '/') folder_open(f, Str(path.ptr, i));
    f->reveal = f->rows_old = true;
}

bool files_take_reveal(Files* f, u32* row) {
    if (!f->reveal) return false;
    for (u32 i = 0; i < f->row_count; ++i)
        if (str_eq(f->rows[i].path, f->chosen)) {
            f->reveal = false;
            *row = i;
            return true;
        }
    return false;
}

void files_find(Files* f, Str words) {
    if (str_eq(f->words, words)) return;
    if (!f->words[0]) f->names_old = true;
    format(f->words, sizeof(f->words), "%s", words);
    f->rows_old = true;
}

bool path_inside(Str repository, Str path, char* out, usize capacity) {
    const auto same = [](char a, char b) { return lower(a == '\\' ? '/' : a) == lower(b == '\\' ? '/' : b); };
    while (repository.len && (repository.ptr[repository.len - 1] == '\\' || repository.ptr[repository.len - 1] == '/')) --repository.len;
    if (path.len <= repository.len + 1 || !same(path.ptr[repository.len], '/')) return false;
    for (usize i = 0; i < repository.len; ++i)
        if (!same(repository.ptr[i], path.ptr[i])) return false;
    const usize length = path.len - repository.len - 1;
    if (length >= capacity) return false;
    for (usize i = 0; i < length; ++i) out[i] = path.ptr[repository.len + 1 + i] == '\\' ? '/' : path.ptr[repository.len + 1 + i];
    out[length] = 0;
    return true;
}

void files_invent(Files* f, Str paths, Str open_folders, Str status, Str numstat, Str lit) {
    f->invented = f->in_git = f->asked_once = true;
    for (Str line; next_line(&open_folders, &line);) folder_open(f, line);
    for (u32 i = 0; i < f->folder_count; ++i) {
        Folder& d = *f->folders[i];
        if (!d.arena.base) d.arena = arena_create(CELERE_MB(1));
        d.entries = push_array<Entry>(&d.arena, 64);
        d.ready = true;
        for (Str rest = paths, line; next_line(&rest, &line);) {
            const bool folder = line.len && line.ptr[line.len - 1] == '/';
            if (folder) --line.len;
            if (str_eq(folder_of(line), d.path) && d.count < 64) d.entries[d.count++] = {push_str_copy(&d.arena, name_of(line)), folder};
        }
    }
    f->names_arena = arena_create(CELERE_MB(1));
    f->names = push_array<Str>(&f->names_arena, 256);
    for (Str rest = paths, line; next_line(&rest, &line);)
        if (line.len && line.ptr[line.len - 1] != '/' && f->name_count < 256) f->names[f->name_count++] = push_str_copy(&f->names_arena, line);
    f->news_arena = arena_create(CELERE_MB(1));
    for (Str line; next_line(&status, &line);) git_status_line(&f->news, &f->news_arena, line, "");
    git_news_sort(&f->news);
    for (Str line; next_line(&numstat, &line);) git_numstat_line(&f->news, line, "");
    git_news_total(&f->news);
    for (Str line; next_line(&lit, &line);) light(f, line, 1); // (there is no interface yet, and no time)
}

} // namespace orbit
