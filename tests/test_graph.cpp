#include "graph.h"
#include "test.h"

#include "celere/core/parse.h"

using namespace celere;
using namespace orbit;

namespace {

Graph read(Arena* arena, Str text) {
    Graph g;
    for (Str rest = text, line; next_line(&rest, &line);) graph_line(&g, arena, line);
    graph_end(&g, arena);
    return g;
}

i32 day_of(i64 when) { return static_cast<i32>(20260000 + when / 100); }

// main: M(1) comes back from "notifiche" (n1 n2) that left at c4; "menu" is alive, and left at c2.
constexpr const char* k_log = "\x01h0\th2\t905\ta@x\tAda\trefs/heads/menu\t\tIl menu\n"
                              "\x01h1\th2 n1\t904\ta@x\tAda\tHEAD -> refs/heads/main\t\tMerge branch 'notifiche'\n"
                              "\x01h2\th4\t800\ta@x\tAda\trefs/remotes/origin/main, refs/remotes/origin/HEAD, tag: refs/tags/v1\tClaude Opus <noreply@anthropic.com>\tDue\tmonitor\n"
                              "\x01n1\tn2\t790\tb@x\tBea\t\t\tSilenzia\n"
                              "\x01n2\th4\t780\tb@x\tBea\t\t\tNotifiche\n"
                              "\x01h4\t\t700\ta@x\tAda\t\t\tLa prima\n";

u32 row_of(const GraphRows& r, RowKind kind, u32 at) {
    for (u32 i = 0; i < r.count; ++i)
        if (r.rows[i].kind == kind && r.rows[i].at == at) return i;
    return k_nowhere;
}

} // namespace

TEST(graph_knows_the_lines_and_what_is_inside_a_merge) {
    Scratch scratch;
    const Graph g = read(scratch.arena, k_log);
    CHECK(g.count == 6 && g.line_count == 3 && g.server);
    const GraphCommit& due = g.commits[2];
    CHECK(str_eq(due.subject, "Due\tmonitor") && due.claude && due.sent && due.ref_count == 2);
    CHECK(due.refs[0].kind == RefKind::Remote && str_eq(due.refs[0].name, "main") && due.refs[1].kind == RefKind::Tag && str_eq(due.refs[1].name, "v1"));
    CHECK(!g.commits[0].sent && !g.commits[1].sent && g.commits[5].sent && !g.commits[3].sent);
    CHECK(str_eq(g.lines[0].name, "main") && g.lines[0].tip == 1 && g.lines[0].first == 5 && g.lines[0].count == 3 && g.lines[0].color == 0);
    const GraphLine &menu = g.lines[g.commits[0].line], &notes = g.lines[g.commits[3].line];
    CHECK(str_eq(menu.name, "menu") && menu.alive && menu.from == 2 && menu.into == k_nowhere);
    CHECK(str_eq(notes.name, "notifiche") && !notes.alive && notes.from == 5 && notes.into == 1 && notes.color != menu.color && notes.color);
    CHECK(g.commits[3].inside == 1 && g.commits[4].inside == 1 && g.commits[1].holds == 2);
    CHECK(g.commits[2].inside == k_nowhere && g.commits[5].inside == k_nowhere); // the others lead there too
    CHECK(graph_find(g, "h2") == k_nowhere); // too short to be one
}

TEST(graph_rows_are_those_that_are_open) {
    Scratch scratch;
    const Graph g = read(scratch.arena, k_log);
    const GraphWork works[2] = {{4, 1, 2, 3}, {5, 1, 0, 0}};
    GraphView view;
    view.works = works;
    view.work_count = 2;
    view.date_of = day_of;
    GraphRows r;
    graph_rows(g, view, scratch.arena, &r);
    CHECK(r.count == 2 + 3 + 4); // the works, three days, and the commits but for those inside the merge
    CHECK(r.rows[0].kind == RowKind::Work && r.rows[0].lane == 1 && r.rows[1].lane == 0 && r.rows[2].kind == RowKind::Day);
    const u32 main = row_of(r, RowKind::Commit, 1), menu = row_of(r, RowKind::Commit, 0);
    CHECK(r.rows[main].lane == 0 && r.rows[menu].lane == 2); // beside the works, that go down to where they began
    CHECK(r.edges[0].work && r.edges[0].to == main && r.edges[1].to == main);
    CHECK(row_of(r, RowKind::Commit, 3) == k_nowhere && !graph_seen(g, view, 3));
    const u32 open[1] = {1};
    view.open = open;
    view.open_count = 1;
    graph_rows(g, view, scratch.arena, &r);
    CHECK(r.count == 2 + 3 + 6 && graph_seen(g, view, 3));
    const u32 inside = row_of(r, RowKind::Commit, 3);
    CHECK(r.rows[inside].lane != 0 && r.rows[row_of(r, RowKind::Commit, 5)].lane == 0);
    CHECK(r.height == 8 * k_graph_row + 3 * k_graph_day);
}

TEST(graph_reads_how_much_each_commit_has_changed) {
    Scratch scratch;
    Graph g = read(scratch.arena, k_log);
    constexpr Str k_said = "\x01h0\n\n 1 file changed, 5 insertions(+)\n\x01h1\n\x01new\n\n 9 files changed, 9 insertions(+)\n\x01h2\n\n 2 files changed, 1 deletion(-)\n"
                           "\x01n1\n\n 1 file changed, 10 insertions(+), 4 deletions(-)\n\x01n2\n\n 3 files changed, 7 insertions(+)\n";
    for (Str rest = k_said, line; next_line(&rest, &line);) graph_size_line(&g, line);
    graph_sizes_end(&g);
    CHECK(g.commits[0].files == 1 && g.commits[0].added == 5 && !g.commits[0].removed && g.commits[0].counted);
    CHECK(g.commits[2].files == 2 && !g.commits[2].added && g.commits[2].removed == 1);
    CHECK(g.commits[1].files == 4 && g.commits[1].added == 17 && g.commits[1].removed == 4); // what came with it
    CHECK(!g.commits[5].counted);
    DayPace days[3] = {{day_of(904)}, {day_of(800)}, {day_of(790)}};
    graph_pace(g, day_of, days, 3);
    CHECK(days[0].commits == 2 && days[0].added == 5 && days[1].removed == 1 && days[2].commits == 3 && days[2].added == 17);
}

TEST(graph_reads_the_name_of_what_was_merged) {
    CHECK(str_eq(merged_name("Merge branch 'notifiche'"), "notifiche"));
    CHECK(str_eq(merged_name("Merge branch 'origin/x' into main"), "x"));
    CHECK(str_eq(merged_name("Merge remote-tracking branch 'origin/a/b'"), "a/b"));
    CHECK(str_eq(merged_name("Merge pull request #12 from ada/tema-chiaro"), "tema-chiaro"));
    CHECK(!merged_name("Merge pull request #12").len && !merged_name("Unito 'x'").len && !merged_name("Merge '").len);
}

TEST(graph_map_goes_from_left_to_right) {
    Scratch scratch;
    const Graph g = read(scratch.arena, k_log);
    GraphMap m;
    graph_map(g, 100, day_of, scratch.arena, &m);
    CHECK(m.line_count == 3 && m.day_count == 3 && m.days[0].date == day_of(700) && m.days[2].to == m.width);
    CHECK(m.x[5] < m.x[4] && m.x[1] < m.x[0]);
    for (u32 i = 0; i < m.line_count; ++i) {
        const GraphLine& l = g.lines[m.lines[i].line];
        CHECK((m.lines[i].level == 0) == (m.lines[i].line == 0));
        CHECK(m.lines[i].back == (l.into == k_nowhere ? 0 : m.x[l.into]) && m.lines[i].last == m.x[l.tip]);
    }
    graph_map(g, 2, day_of, scratch.arena, &m); // only the last two
    CHECK(m.x[2] < 0 && m.lines[0].first == m.x[1]);
}

TEST(graph_of_nothing_and_of_what_is_not_one) {
    Scratch scratch;
    GraphRows r;
    GraphMap m;
    GraphView view;
    view.date_of = day_of;
    const Graph none = read(scratch.arena, "fatal: your current branch 'main' does not have any commits yet\n\x01\n");
    graph_rows(none, view, scratch.arena, &r);
    graph_map(none, 10, day_of, scratch.arena, &m);
    CHECK(!none.count && !r.count && !m.line_count);
    const Graph alone = read(scratch.arena, "\x01h1\tgone\t5\t\t\tHEAD, refs/stash\t\t\n"); // on no branch, and older ones were not asked for
    graph_rows(alone, view, scratch.arena, &r);
    CHECK(alone.commits[0].ref_count == 1 && alone.commits[0].refs[0].here && r.edge_count == 1 && r.edges[0].to == k_nowhere);
}

// Whatever the history is: every commit is somewhere, nothing goes up, and no line passes over a commit that is not its own.
TEST(graph_rows_of_any_history) {
    u32 seed = 7;
    const auto dice = [&](u32 sides) {
        seed = seed * 1664525 + 1013904223;
        return (seed >> 12) % sides;
    };
    for (u32 round = 0; round < 300; ++round) {
        Scratch scratch;
        const u32 count = 1 + dice(60);
        char* text = push_array<char>(scratch.arena, count * 200 + 1);
        usize n = 0;
        for (u32 i = 0; i < count; ++i) {
            format_append(text, count * 200, &n, "\x01%u%s\t", 1000000 + i, "h");
            const u32 parents = i + 1 == count ? 0 : dice(10) == 0 ? 0 : dice(4) == 0 ? 2 : dice(40) == 0 ? 3 : 1;
            for (u32 k = 0; k < parents; ++k) format_append(text, count * 200, &n, "%s%u%s", k ? " " : "", 1000000 + i + 1 + (k ? dice(12) : dice(5) ? 0 : dice(6)), "h");
            format_append(text, count * 200, &n, "\t%u\t\t\t%s\t\tx\n", 90000 - i * 40, i == count / 3 ? "HEAD -> refs/heads/main" : dice(9) == 0 ? "refs/heads/b" : "");
        }
        const Graph g = read(scratch.arena, Str(text, n));
        CHECK(g.count == count);
        u32 on_lines = 0, held = 0, inside = 0;
        for (u32 i = 0; i < g.line_count; ++i) on_lines += g.lines[i].count;
        for (u32 i = 0; i < count; ++i) {
            held += g.commits[i].inside == k_nowhere ? g.commits[i].holds : 0;
            inside += g.commits[i].inside != k_nowhere;
            CHECK(g.commits[i].inside == k_nowhere || g.commits[i].inside < i);
        }
        CHECK(on_lines == count && held == inside);
        u32 open[60], opened = 0;
        for (u32 i = 0; i < count; ++i)
            if (g.commits[i].holds && dice(2)) open[opened++] = i;
        const GraphWork works[3] = {};
        GraphView view;
        view.works = works;
        view.work_count = dice(4);
        view.open = open;
        view.open_count = opened;
        view.date_of = day_of;
        GraphRows r;
        graph_rows(g, view, scratch.arena, &r);
        f32 y = 0;
        u32 commits = 0;
        for (u32 i = 0; i < r.count; ++i) {
            CHECK(r.rows[i].top == y);
            y += r.rows[i].kind == RowKind::Day ? k_graph_day : k_graph_row;
            commits += r.rows[i].kind == RowKind::Commit;
            CHECK(r.rows[i].kind != RowKind::Commit || graph_seen(g, view, r.rows[i].at));
        }
        u32 seen = 0;
        for (u32 i = 0; i < count; ++i) seen += graph_seen(g, view, i);
        CHECK(commits == seen && r.height == y);
        for (u32 i = 0; i < r.edge_count; ++i) {
            const GraphEdge& e = r.edges[i];
            CHECK(e.to == k_nowhere || e.to > e.from);
            CHECK(e.lane < r.lanes);
            for (u32 row = e.from + 1; row < min_of(e.to, r.count); ++row)
                CHECK(r.rows[row].kind != RowKind::Commit || r.rows[row].lane != e.lane || e.to == k_nowhere);
        }
        GraphMap m;
        graph_map(g, count, day_of, scratch.arena, &m);
        for (u32 i = 0; i < count; ++i) CHECK(m.x[i] > 0 && m.x[i] < m.width);
    }
}
