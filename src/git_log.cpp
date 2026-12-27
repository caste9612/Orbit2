#include "git_log.h"

#include "files.h"

namespace orbit {

namespace {
void end_history(void* user) {
    GitLog* g = static_cast<GitLog*>(user);
    history_end(&g->next, &g->next_arena);
}
} // namespace

bool git_log_update(GitLog* g, const char* folder, const char* arguments, Str last, bool wanted) {
    bool another = false;
    if (wanted && !g->command && !g->ends && !str_eq(g->last, last)) {
        format(g->last, sizeof(g->last), "%s", last);
        if (!g->next_arena.base) g->next_arena = arena_create(CELERE_MB(256));
        arena_reset(&g->next_arena);
        g->next = History{};
        g->command = git_start(folder, arguments);
        if (!g->command) g->known = another = true;
    }
    if (g->command) {
        Scratch scratch;
        Str* lines = nullptr;
        const u32 count = os::command_lines(g->command, scratch.arena, &lines);
        for (u32 i = 0; i < count; ++i) history_line(&g->next, &g->next_arena, lines[i]);
        if (!g->whole && g->next.count > g->history.count + 1) { // the first time one sees them as they come; the last one is not whole yet
            g->history = g->next;
            --g->history.count;
            g->known = another = true;
        }
        if (os::command_ended(g->command)) { // (with no commit yet it says so with an error, and there are none)
            os::command_close(g->command);
            g->command = nullptr;
            g->ends = true;
            g->ending = job_start(end_history, g);
        }
    }
    if (g->ends && job_done(g->ending)) {
        g->ends = false;
        const Arena was = g->arena;
        g->arena = g->next_arena;
        g->next_arena = was;
        g->history = g->next;
        g->next = History{};
        g->known = g->whole = another = true;
        app::request_frame(); // there may have been a commit meanwhile
    }
    return another;
}

void git_log_close(GitLog* g) {
    if (g->command) os::command_close(g->command);
    if (g->ends) job_wait(g->ending);
    if (g->arena.base) arena_destroy(&g->arena);
    if (g->next_arena.base) arena_destroy(&g->next_arena);
    *g = GitLog{};
}

} // namespace orbit
