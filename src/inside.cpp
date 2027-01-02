#include "inside.h"

#include "celere/core/parse.h"
#include "celere/core/utf8.h"
#include "git_start.h"

namespace orbit {
namespace {

constexpr f64 k_rest = 0.15;   // seconds after the last letter
constexpr f64 k_again = 2;     // while files are being written, not more often than this
constexpr usize k_longest = 240;

struct Inside {
    Found found[2]; // what is shown, and what is being read
    u32 shown = 0, filling = 0;
    bool any = false; // there is something to show
    char repository[600] = "";
    char words[256] = "";
    u32 written = 0;
    bool old = false;
    f64 due = 0, started = 0;
    u32 failed = 0; // how many times in a row
    os::Command* command = nullptr;
    bool invented = false;
    char lines[2000] = "";
};
Inside g;

u32 number(Str s) {
    u32 n = 0;
    for (usize i = 0; i < s.len && s.ptr[i] >= '0' && s.ptr[i] <= '9' && n < 100000000; ++i) n = n * 10 + static_cast<u32>(s.ptr[i] - '0');
    return n;
}

void end_command() {
    if (g.command) os::command_close(g.command);
    g.command = nullptr;
}

void show_it() {
    if (g.shown != g.filling && str_eq(g.found[g.shown].words, g.found[g.filling].words)) found_keep_closed(g.found[g.shown], &g.found[g.filling]);
    g.shown = g.filling;
    g.any = true;
}

void start() {
    g.old = false;
    g.started = ui::now();
    if (g.any) g.filling = 1 - g.shown;
    found_begin(&g.found[g.filling], g.words);
    Scratch scratch;
    const Str words = os::command_argument(g.words, scratch.arena);
    g.command = git_start(g.repository, push_strf(scratch.arena, "grep -z -n --column -I -i --untracked --no-color -F -e %s", words).ptr);
    if (!g.command) show_it();
}

void listen() {
    Found* f = &g.found[g.filling];
    Scratch scratch;
    Str* lines = nullptr;
    const u32 count = os::command_lines(g.command, scratch.arena, &lines);
    for (u32 i = 0; i < count; ++i) found_take(f, lines[i]);
    i32 code = 0;
    const bool enough = f->more, ended = enough || os::command_ended(g.command, &code);
    if (ended) end_command();
    if (!ended || enough || code <= 1) g.failed = ended ? 0 : g.failed; // (1: there is none)
    else if (g.failed < k_git_tries) { // it has not looked: what was there stays, and it is asked again
        g.old = true;
        g.due = ui::now() + git_wait_after(&g.failed);
        app::request_frame();
        return;
    }
    // The answer to other words is shown as it comes; that to the same ones, when it is whole: the list does not flicker.
    if (ended || (f->line_count && !(g.any && str_eq(g.found[g.shown].words, f->words)))) show_it();
}

} // namespace

void found_begin(Found* f, Str words) {
    if (!f->arena.base) f->arena = arena_create(CELERE_MB(64));
    const Arena arena = f->arena;
    *f = Found{};
    f->arena = arena;
    arena_reset(&f->arena);
    format(f->words, sizeof(f->words), "%s", words);
}

bool found_take(Found* f, Str line) {
    if (f->more) return false;
    Str part[3];
    usize at = 0;
    for (Str& p : part) {
        const usize from = at;
        while (at < line.len && line.ptr[at]) ++at;
        if (at == line.len) return false;
        p = Str(line.ptr + from, at++ - from);
    }
    const u32 row = number(part[1]), column = number(part[2]);
    if (!part[0].len || !row || !column) return false;
    if (f->line_count == k_most_found) {
        f->more = true;
        return false;
    }
    if (!f->file_count || !str_eq(f->files[f->file_count - 1].path, part[0])) {
        FoundFile* file = push_grow(&f->arena, &f->files, &f->file_count, &f->file_room);
        file->path = push_str_copy(&f->arena, part[0]);
        file->first = f->line_count;
    }
    ++f->files[f->file_count - 1].count;
    const Str text(line.ptr + at, line.len - at);
    usize hit = min_of<usize>(column - 1, text.len), from = 0;
    while (from < hit && (text.ptr[from] == ' ' || text.ptr[from] == '\t')) ++from;
    if (hit - from > 60) { // far on the right: from a little before it
        from = hit - 24;
        while (from < hit && utf8_inside(text.ptr[from])) ++from;
    }
    usize to = text.len;
    if (to - from > k_longest) {
        to = from + k_longest;
        while (to > hit && utf8_inside(text.ptr[to])) --to;
    }
    while (to > from && (text.ptr[to - 1] == '\r' || text.ptr[to - 1] == ' ' || text.ptr[to - 1] == '\t')) --to;
    FoundLine* found = push_grow(&f->arena, &f->lines, &f->line_count, &f->line_room);
    found->text = push_str_copy(&f->arena, Str(text.ptr + from, max_of(to, from) - from));
    for (usize i = 0; i < found->text.len; ++i) // a tab has no width of its own in a line alone
        if (found->text.ptr[i] == '\t') const_cast<char*>(found->text.ptr)[i] = ' ';
    found->line = row - 1;
    found->column = column - 1;
    found->from = static_cast<u32>(min_of(hit - from, found->text.len));
    found->to = static_cast<u32>(min_of(found->from + std::strlen(f->words), found->text.len));
    return true;
}

void found_keep_closed(const Found& before, Found* f) {
    for (u32 i = 0; i < before.file_count; ++i)
        for (u32 k = 0; before.files[i].closed && k < f->file_count; ++k)
            if (str_eq(before.files[i].path, f->files[k].path)) f->files[k].closed = true;
}

Found* inside_search(const char* repository, Str words, u32 written) {
    if (words.len < 2) { // a letter is everywhere
        inside_stop();
        return nullptr;
    }
    if (!str_eq(repository, g.repository) || !str_eq(words, g.words)) {
        if (!str_eq(repository, g.repository)) g.any = false;
        end_command();
        format(g.repository, sizeof(g.repository), "%s", repository);
        format(g.words, sizeof(g.words), "%s", words);
        g.written = written;
        g.failed = 0;
        g.old = true;
        g.due = ui::now() + k_rest;
        if (g.invented) {
            g.old = false;
            found_begin(&g.found[0], words);
            for (Str rest = g.lines, line; next_line(&rest, &line);) {
                char copy[400];
                format(copy, sizeof(copy), "%s", line);
                u32 signs = 0;
                for (usize i = 0; i < line.len && i < sizeof(copy) - 1 && signs < 3; ++i)
                    if (copy[i] == ':') copy[i] = 0, ++signs;
                found_take(&g.found[0], Str(copy, min_of(line.len, sizeof(copy) - 1)));
            }
            g.any = true;
        }
    } else if (written != g.written && !g.old && !g.invented) {
        g.written = written;
        g.old = true;
        g.due = max_of(ui::now() + k_rest, g.started + k_again);
    }
    if (g.command) listen();
    if (g.old && !g.command) {
        const f64 left = g.due - ui::now();
        if (left <= 0) start();
        else ui::request_frame_in(static_cast<f32>(left) + 0.005f);
    }
    return g.any ? &g.found[g.shown] : nullptr;
}

bool inside_searching() { return g.command != nullptr || g.old; }

void inside_stop() {
    if (!g.words[0]) return;
    end_command();
    g.words[0] = 0;
    g.any = g.old = false;
}

void inside_close() {
    end_command();
    for (Found& f : g.found)
        if (f.arena.base) arena_destroy(&f.arena);
    g.any = false;
}

void inside_invent(Str lines) {
    g.invented = true;
    format(g.lines, sizeof(g.lines), "%s", lines);
}

} // namespace orbit
