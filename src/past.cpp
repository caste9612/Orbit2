#include "past.h"

#include "celere/core/parse.h"
#include "clock.h"
#include "git_start.h"

namespace orbit {
namespace {

constexpr u32 k_most_open = 64;
constexpr u32 k_most_branches = 600;
constexpr u32 k_most_tips = 14;           // branches whose commits are asked for, beside the one that is worked on
constexpr i64 k_quiet_after = 60 * 86400; // seconds
constexpr u32 k_few = 40;                 // commits that are asked for one by one

enum class PastStep : u8 { None, Server, Branches, Commits, Ending, Sizes };

} // namespace

struct Words { // of one commit, after its first line
    char of[44] = "", text[8000] = "";
    usize length = 0;
    os::Command* command = nullptr;
    bool cut = false;
};

struct Past {
    Arena arena; // this
    char repository[600] = "";
    PastStep step = PastStep::None;
    os::Command* command = nullptr;
    JobHandle ending;
    bool invented = false;

    char server[64] = "", remote[64] = "", me[200] = "";
    bool server_known = false;

    u32 answered = 0;       // when the branches were asked for last
    bool asked = false;
    u32 failed = 0; // how many times in a row
    f64 due = 0;
    u64 key = 0, next_key = 0; // of where all the branches are
    Arena branch_arena, next_branch_arena;
    Branch *branches = nullptr, *next_branches = nullptr;
    u32 branch_count = 0, next_branch_count = 0;

    Arena graph_arena, next_arena;
    Graph graph, next;
    bool known = false;
    u32 left = 0; // to be counted, of the next one
    u32 made = 0, counted = 0;

    u64 open[k_most_open] = {};
    u32 open_count = 0, opened = 0;

    Words shown, meant; // two, because both may be there at once: each asks for its own, and does not stop the other
};

namespace {

void end_graph(void* user) {
    Past* p = static_cast<Past*>(user);
    graph_end(&p->next, &p->next_arena);
    Scratch scratch;
    p->left = graph_carry(p->graph, &p->next, scratch.arena);
    graph_sizes_end(&p->next);
}

void fresh(Arena* arena, usize room) {
    if (!arena->base) *arena = arena_create(room);
    arena_reset(arena);
}

void start(Past* p, PastStep step, const char* arguments) {
    p->step = step;
    p->command = git_start(p->repository, arguments);
    if (!p->command) p->step = PastStep::None;
}

void ask_branches(Past* p) {
    fresh(&p->next_branch_arena, CELERE_MB(16));
    p->next_branches = push_array<Branch>(&p->next_branch_arena, k_most_branches);
    p->next_branch_count = 0;
    p->next_key = 0;
    start(p, PastStep::Branches, "for-each-ref --sort=-creatordate --count=600 --format=%(HEAD)%09%(objectname)%09%(creatordate:unix)%09%(symref)%09%(refname) refs/heads refs/remotes refs/tags");
}

void server_line(Past* p, Str line) { // "remote.origin.url<space>https://github.com/a/b.git", "user.email<space>a@b"
    usize space = 0;
    while (space < line.len && line.ptr[space] != ' ') ++space;
    const Str what(line.ptr, space), value(line.ptr + min_of(space + 1, line.len), line.len - min_of(space + 1, line.len));
    if (str_eq(what, "user.email")) format(p->me, sizeof(p->me), "%s", value);
    if (p->server[0] || what.len < 12 || std::memcmp(what.ptr, "remote.", 7)) return;
    const auto has = [&](Str part) {
        for (usize at = 0; at + part.len <= value.len; ++at)
            if (!std::memcmp(value.ptr + at, part.ptr, part.len)) return true;
        return false;
    };
    const Str name = has("github") ? Str("GitHub") : has("gitlab") ? Str("GitLab") : has("bitbucket") ? Str("Bitbucket") : has("azure.com") || has("visualstudio.com") ? Str("Azure") : Str(what.ptr + 7, what.len - 11);
    format(p->server, sizeof(p->server), "%s", name);
    format(p->remote, sizeof(p->remote), "%s", Str(what.ptr + 7, what.len - 11));
}

void branch_line(Past* p, Str line) {
    Str fields[5];
    for (u32 i = 0; i < 5; ++i) {
        usize n = 0;
        while (n < line.len && (line.ptr[n] != '\t' || i == 4)) ++n;
        fields[i] = Str(line.ptr, n);
        line = Str(line.ptr + min_of(n + 1, line.len), line.len - min_of(n + 1, line.len));
    }
    const Str ref = fields[4];
    if (ref.len < 11 || fields[3].len) return; // (the one that only says which is the first one of the server)
    p->next_key = hash_str(ref, hash_str(fields[1], hash_str(fields[0], p->next_key + 1)));
    const bool local = !std::memcmp(ref.ptr, "refs/heads/", 11), remote = ref.len > 13 && !std::memcmp(ref.ptr, "refs/remotes/", 13);
    if ((!local && !remote) || p->next_branch_count == k_most_branches) return;
    usize from = local ? 11 : 13;
    while (remote && from < ref.len && ref.ptr[from] != '/') ++from;
    from += remote;
    const Str name(ref.ptr + min_of(from, ref.len), ref.len - min_of(from, ref.len));
    if (!name.len) return;
    for (u32 i = 0; i < p->next_branch_count; ++i) { // here and on the server, at the same commit: one
        Branch& b = p->next_branches[i];
        if (!str_eq(b.name, name) || !str_eq(b.tip, fields[1])) continue;
        b.local |= local;
        b.server |= remote;
        b.here |= local && fields[0].len && fields[0].ptr[0] == '*';
        return;
    }
    Branch& b = p->next_branches[p->next_branch_count++] = Branch{};
    b.name = push_str_copy(&p->next_branch_arena, name);
    format(b.tip, sizeof(b.tip), "%s", fields[1]);
    parse_i64(fields[2], &b.when);
    b.local = local;
    b.server = remote;
    b.here = local && fields[0].len && fields[0].ptr[0] == '*';
}

void ask_commits(Past* p) {
    char arguments[2300];
    usize n = 0;
    format_append(arguments, &n, "%s HEAD", k_graph);
    u32 tips = 0;
    for (u32 pass = 0; pass < 2; ++pass) // first those that are here
        for (u32 i = 0; i < p->next_branch_count; ++i) {
            Branch& b = p->next_branches[i];
            if (b.here || b.local == (pass == 1)) continue;
            b.quiet = tips == k_most_tips || time_now() - b.when > k_quiet_after;
            if (b.quiet) continue;
            format_append(arguments, &n, " %s", b.tip);
            ++tips;
        }
    for (u32 i = 0; i < p->next_branch_count; ++i) { // where the server is with the one that is worked on, however old
        const Branch& here = p->next_branches[i];
        for (u32 k = 0; here.here && k < p->next_branch_count; ++k) {
            Branch& b = p->next_branches[k];
            if (k == i || !b.quiet || !b.server || !str_eq(b.name, here.name)) continue;
            format_append(arguments, &n, " %s", b.tip);
            b.quiet = false;
        }
    }
    format_append(arguments, &n, " --");
    fresh(&p->next_arena, CELERE_MB(256));
    p->next = Graph{};
    start(p, PastStep::Commits, arguments);
}

void ask_sizes(Past* p) {
    if (!p->left) return;
    char arguments[2300];
    usize n = 0;
    if (p->left <= k_few) {
        format_append(arguments, &n, "log --no-walk=unsorted --ignore-cr-at-eol --shortstat --pretty=tformat:%%x01%%H");
        for (u32 i = 0; i < p->graph.count; ++i)
            if (!p->graph.commits[i].counted) format_append(arguments, &n, " %s", p->graph.commits[i].hash);
    } else {
        format_append(arguments, &n, "%s HEAD", k_graph_sizes);
        for (u32 i = 0; i < p->branch_count; ++i)
            if (!p->branches[i].here && !p->branches[i].quiet) format_append(arguments, &n, " %s", p->branches[i].tip);
    }
    format_append(arguments, &n, " --");
    start(p, PastStep::Sizes, arguments);
}

bool take_words(Words* w) { // true: they are all here, now
    if (!w->command) return false;
    Scratch scratch;
    Str* lines = nullptr;
    const u32 count = os::command_lines(w->command, scratch.arena, &lines);
    for (u32 i = 0; i < count; ++i) {
        w->cut |= w->length + lines[i].len + 1 >= sizeof(w->text);
        format_append(w->text, &w->length, "%s\n", lines[i]);
    }
    i32 code = 0;
    if (!os::command_ended(w->command, &code)) return false;
    os::command_close(w->command);
    w->command = nullptr;
    if (code) { // what it says is not of the commit
        w->length = 0;
        w->text[0] = 0;
        w->cut = true;
    }
    while (w->length && w->text[w->length - 1] == '\n') w->text[--w->length] = 0;
    app::request_frame();
    return true;
}

void unsigned_words(Words* w) { // who signed it is said with a sign, and not with words
    while (w->length) {
        usize at = w->length;
        while (at && w->text[at - 1] == '\n') --at;
        usize from = at;
        while (from && w->text[from - 1] != '\n') --from;
        const Str last(w->text + from, at - from);
        const auto starts = [&](Str with) { return last.len >= with.len && !std::memcmp(last.ptr, with.ptr, with.len); };
        const bool signed_by = starts("Co-Authored-By:") || starts("Co-authored-by:") || starts("Signed-off-by:") || starts("Claude-Session:");
        w->length = signed_by ? from : at;
        w->text[w->length] = 0;
        if (!signed_by) break;
    }
}

bool ask_words(Past* p, Words* w, Str hash) { // true: they are here
    if (!str_eq(w->of, hash) && !p->invented) {
        if (w->command) os::command_close(w->command);
        *w = Words{};
        format(w->of, sizeof(w->of), "%s", hash);
        char arguments[120];
        format(arguments, sizeof(arguments), "log -1 --format=%%b %s --", hash);
        w->command = git_start(p->repository, arguments);
        w->cut = !w->command; // git does not start: nothing is known of it
    }
    return !w->command;
}

} // namespace

Past* past_open(const char* repository) {
    Past* p = arena_new_root<Past>(CELERE_MB(1));
    format(p->repository, sizeof(p->repository), "%s", repository);
    return p;
}

void past_update(Past* p, Str last, u32 answered) {
    CELERE_ZONE("past");
    if (p->invented) return;
    if (take_words(&p->shown)) unsigned_words(&p->shown);
    take_words(&p->meant);
    if (p->step == PastStep::Ending) {
        if (!job_done(p->ending)) return;
        const Arena was = p->graph_arena, branches = p->branch_arena;
        p->graph_arena = p->next_arena;
        p->next_arena = was;
        p->graph = p->next;
        p->branch_arena = p->next_branch_arena;
        p->next_branch_arena = branches;
        p->branches = p->next_branches;
        p->branch_count = p->next_branch_count;
        p->next = Graph{};
        p->next_branches = nullptr;
        p->next_branch_count = 0;
        p->key = p->next_key;
        p->known = true;
        p->failed = 0;
        p->step = PastStep::None;
        ++p->made;
        app::request_frame();
        ask_sizes(p);
        return;
    }
    const bool other = !p->asked || p->answered != answered;
    if (other && (p->step == PastStep::None || p->step == PastStep::Sizes)) {
        if (const f64 wait = p->due - ui::now(); wait > 0) return ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
        if (p->command) os::command_close(p->command); // (what it has said is kept, and the rest asked again)
        p->command = nullptr;
        p->asked = true;
        p->answered = answered;
        p->next_key = 0;
        if (p->server_known) ask_branches(p);
        else start(p, PastStep::Server, "config --get-regexp ^(remote\\..*\\.url|user\\.email)$");
        return;
    }
    if (!p->command) return;
    Scratch scratch;
    Str* lines = nullptr;
    const u32 count = os::command_lines(p->command, scratch.arena, &lines);
    for (u32 i = 0; i < count; ++i) {
        if (p->step == PastStep::Server) server_line(p, lines[i]);
        else if (p->step == PastStep::Branches) branch_line(p, lines[i]);
        else if (p->step == PastStep::Commits) graph_line(&p->next, &p->next_arena, lines[i]);
        else graph_size_line(&p->graph, lines[i]);
    }
    if (count && p->step == PastStep::Sizes) ++p->counted;
    i32 code = 0;
    if (!os::command_ended(p->command, &code)) return;
    os::command_close(p->command);
    p->command = nullptr;
    const bool none_yet = !last.len || last.ptr[0] == '('; // no commit: it says so with an error
    if (code && !(p->step == PastStep::Server && code == 1) && !none_yet && p->failed < k_git_tries) { // (1: it has no server)
        p->due = ui::now() + git_wait_after(&p->failed);
        p->asked = false;
        p->step = PastStep::None;
        app::request_frame();
        return;
    }
    if (p->step == PastStep::Server) {
        p->server_known = true;
        ask_branches(p);
    } else if (p->step == PastStep::Branches) {
        p->next_key = hash_str(last, p->next_key); // on no branch, only this says where one is
        if (p->known && p->next_key == p->key) {
            p->step = PastStep::None;
            if (p->left) ask_sizes(p); // it was in the middle of it
            app::request_frame(); // it may be asked again already
        } else ask_commits(p);
    } else if (p->step == PastStep::Commits) {
        p->step = PastStep::Ending;
        p->ending = job_start(end_graph, p);
    } else {
        p->step = PastStep::None;
        p->left = 0;
        graph_sizes_end(&p->graph);
        ++p->counted;
        app::request_frame();
    }
}

void past_close(Past* p) {
    if (p->command) os::command_close(p->command);
    Words* const asked[] = {&p->shown, &p->meant};
    for (Words* w : asked)
        if (w->command) os::command_close(w->command);
    if (p->step == PastStep::Ending) job_wait(p->ending);
    Arena* const arenas[] = {&p->graph_arena, &p->next_arena, &p->branch_arena, &p->next_branch_arena};
    for (Arena* a : arenas)
        if (a->base) arena_destroy(a);
    arena_delete_root(p);
}

const Graph* past_graph(const Past* p) { return p && p->known ? &p->graph : nullptr; }
u32 past_made(const Past* p) { return p->made; }
u32 past_counted(const Past* p) { return p->counted; }
bool past_reading(const Past* p) { return p->step != PastStep::None && p->step != PastStep::Sizes; }
const Branch* past_branches(const Past* p, u32* count) {
    *count = p->branch_count;
    return p->branches;
}
Str past_server(const Past* p) { return p->server; }
Str past_remote(const Past* p) { return p->remote; }
Str past_me(const Past* p) { return p->me; }

bool past_is_open(const Past* p, Str hash) {
    const u64 key = hash_str(hash);
    for (u32 i = 0; i < p->open_count; ++i)
        if (p->open[i] == key) return true;
    return false;
}

void past_open_merge(Past* p, Str hash, bool open) {
    const u64 key = hash_str(hash);
    ++p->opened;
    u32 n = 0;
    for (u32 i = 0; i < p->open_count; ++i)
        if (p->open[i] != key) p->open[n++] = p->open[i];
    p->open_count = n;
    if (!open) return;
    if (p->open_count == k_most_open) { // the one opened first closes
        for (u32 i = 1; i < k_most_open; ++i) p->open[i - 1] = p->open[i];
        --p->open_count;
    }
    p->open[p->open_count++] = key;
}

u32 past_opened(const Past* p) { return p->opened; }

const char* past_words(Past* p, Str hash) { return ask_words(p, &p->shown, hash) ? p->shown.text : nullptr; }

bool past_message_rest(Past* p, Str hash, Str* rest) {
    if (!ask_words(p, &p->meant, hash)) return false;
    *rest = Str(p->meant.text, p->meant.length);
    return !p->meant.cut;
}

void past_invent(Past* p, Str log, Str sizes, Str branches, Str server, Str words) {
    p->invented = p->known = p->server_known = true;
    fresh(&p->next_branch_arena, CELERE_MB(16));
    p->next_branches = push_array<Branch>(&p->next_branch_arena, k_most_branches);
    for (Str rest = branches, line; next_line(&rest, &line);) branch_line(p, line);
    for (u32 i = 0; i < p->next_branch_count; ++i) p->next_branches[i].quiet = time_now() - p->next_branches[i].when > k_quiet_after;
    p->branches = p->next_branches;
    p->branch_count = p->next_branch_count;
    p->branch_arena = p->next_branch_arena;
    p->next_branch_arena = Arena{};
    p->next_branches = nullptr;
    fresh(&p->graph_arena, CELERE_MB(16));
    for (Str rest = log, line; next_line(&rest, &line);) graph_line(&p->graph, &p->graph_arena, line);
    graph_end(&p->graph, &p->graph_arena);
    for (Str rest = sizes, line; next_line(&rest, &line);) graph_size_line(&p->graph, line);
    graph_sizes_end(&p->graph);
    format(p->server, sizeof(p->server), "%s", server);
    format(p->me, sizeof(p->me), "ada@example.com");
    format(p->shown.text, sizeof(p->shown.text), "%s", words);
    ++p->made;
}

} // namespace orbit
