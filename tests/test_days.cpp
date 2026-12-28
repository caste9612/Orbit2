#include "days.h"
#include "test.h"

#include "celere/core/arena.h"
#include "celere/core/parse.h"

using namespace celere;
using namespace orbit;

namespace {

History read(Arena* arena, const char* text) {
    History h;
    for (Str rest = text, line; next_line(&rest, &line);) history_line(&h, arena, line);
    history_end(&h, arena);
    return h;
}
constexpr const char* k_log = "\x01"
                              "20261227\taaaa bbbb\tTema chiaro\n\n:100644 100644 a b M\tsrc/tema.cpp\n:000000 100644 0 b A\tsrc/\"x\n9\t2\tsrc/tema.cpp\n24\t0\tsrc/nuovo.h\n:000000 100644 0 b A\tsrc/nuovo.h\n"
                              ":100644 000000 a 0 D\tprova.txt\n0\t3\tprova.txt\n"
                              "\x01"
                              "20261227\tcccc\tPrima prova\n\n:000000 100644 0 b A\tprova.txt\n3\t0\tprova.txt\n:100644 100644 a b M\tsrc/tema.cpp\n1\t1\tsrc/tema.cpp\n"
                              "\x01"
                              "20261225\t\tLa prima\n\n:000000 100644 0 b A\ticona.png\n-\t-\ticona.png\n:000000 100644 0 b A\tsrc/tema.cpp\n10\t0\tsrc/tema.cpp\n";

} // namespace

TEST(days_put_the_commits_of_a_day_together) {
    Scratch scratch;
    const History h = read(scratch.arena, k_log);
    CHECK(h.count == 2 && h.days[0].date == 20261227 && h.days[1].date == 20261225);
    const Day& last = h.days[0];
    CHECK(last.commit_count == 2 && str_eq(last.commits[0], "Tema chiaro") && str_eq(last.commits[1], "Prima prova"));
    CHECK(str_eq(last.before, "cccc")); // what the first of its commits came from
    const FileChange* theme = day_find(last, "src/tema.cpp");
    CHECK(theme && theme->change == Change::Modified && theme->added == 10 && theme->removed == 3);
    CHECK(day_find(last, "src/nuovo.h")->change == Change::New);
    CHECK(!day_find(last, "prova.txt")); // made and taken away on the same day
    CHECK(last.made == 2 && last.changed == 1 && last.gone == 0 && last.added == 34 && last.removed == 3);
    const Day& first = h.days[1];
    CHECK(first.made == 2 && first.added == 10 && str_eq(first.before, "4b825dc642cb6eb9a060e54bf8d69288fbee4904"));
    CHECK(history_day(h, 20261225) == &first && !history_day(h, 20261226));
}

TEST(days_take_what_is_not_committed_yet) {
    Scratch scratch;
    const History h = read(scratch.arena, k_log);
    GitNews news;
    constexpr const char* k_status[] = {"1 .M N 1 1 1 a b src/nuovo.h", "? docs/uso.md", "1 .D N 1 1 1 a b src/tema.cpp"};
    for (const char* line : k_status) git_status_line(&news, scratch.arena, line, "");
    git_news_sort(&news);
    git_numstat_line(&news, "4\t1\tsrc/nuovo.h", "");
    const Day today = day_with_news(&h.days[0], news, 20261227, scratch.arena);
    CHECK(day_find(today, "src/nuovo.h")->change == Change::New && day_find(today, "src/nuovo.h")->added == 28);
    CHECK(day_find(today, "src/tema.cpp")->change == Change::Deleted && day_find(today, "docs/uso.md")->change == Change::New);
    CHECK(today.gone == 1 && today.commit_count == 2 && str_eq(today.before, "cccc"));
    // Of one file alone, as of all of them.
    FileChange both;
    CHECK(changes_together(day_find(h.days[0], "src/nuovo.h"), git_find(news, "src/nuovo.h"), &both) && both.added == 28 && both.change == Change::New);
    CHECK(changes_together(day_find(h.days[0], "src/tema.cpp"), nullptr, &both) && both.added == 10 && !changes_together(nullptr, nullptr, &both));
    const Day alone = day_with_news(nullptr, news, 20261228, scratch.arena);
    CHECK(alone.date == 20261228 && alone.count == 3 && !alone.commit_count && str_eq(alone.before, "HEAD"));
}

TEST(days_take_any_line) {
    Scratch scratch;
    const History h = read(scratch.arena, ":100644 1 a b M\tprima\n5\t5\tprima\n\x01\n\x01"
                                          "abc\tx\ty\n\x01"
                                          "20261227\n\x01"
                                          "20261227\ta\t\n:\n:1\n12\n12\t\n12\t3\n12\t3\t\n\t\n");
    CHECK(h.count == 1 && h.days[0].commit_count == 1 && !h.days[0].count);
    CHECK(days_between(20261226, 20261227) == 1 && days_between(20260228, 20260301) == 1 && days_between(20240228, 20240301) == 2 && days_between(20251231, 20260101) == 1);
}

TEST(the_day_before) {
    CHECK(day_before(20261228) == 20261227 && day_before(20270101) == 20261231 && day_before(20261201) == 20261130);
    CHECK(day_before(20260301) == 20260228 && day_before(20280301) == 20280229 && day_before(21000301) == 21000228);
}
