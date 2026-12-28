#include "celere/core/arena.h"
#include "celere/core/parse.h"
#include "git_news.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {
constexpr const char* k_status = "# branch.oid 9f31c2a\n# branch.head main\n# branch.upstream origin/main\n"
                                 "1 .M N... 100644 100644 100644 aaa bbb src/barra.cpp\n"
                                 "1 A. N... 000000 100644 100644 000 bbb src/tema chiaro.h\n"
                                 "1 .D N... 100644 100644 000000 aaa aaa src/vecchio.cpp\n"
                                 "1 D. N... 100644 000000 000000 aaa 000 tolto.txt\n"
                                 "u UU N... 100644 100644 100644 100644 a b c conteso.cpp\n"
                                 "? docs/temi.md\n? src-altro/x\n? \"con \\\"virgolette\\\" e \\303\\240.txt\"\n? dentro/\n! build/\n! src/.cache\n";

GitNews read(Str text, Arena* arena, Str below = {}) {
    GitNews news;
    for (Str line; next_line(&text, &line);) git_status_line(&news, arena, line, below);
    git_news_sort(&news);
    return news;
}
Change of(const GitNews& news, Str path) {
    const FileChange* f = git_find(news, path);
    return f ? f->change : Change::None;
}
} // namespace

TEST(git_says_what_has_changed) {
    Scratch scratch;
    GitNews news = read(k_status, scratch.arena);
    CHECK(str_eq(news.branch, "main") && str_eq(news.last, "9f31c2a") && news.count == 9);
    CHECK(of(news, "src/barra.cpp") == Change::Modified && of(news, "src/tema chiaro.h") == Change::New);
    CHECK(of(news, "src/vecchio.cpp") == Change::Deleted && of(news, "tolto.txt") == Change::Deleted);
    CHECK(of(news, "conteso.cpp") == Change::Conflict && of(news, "docs/temi.md") == Change::New && of(news, "dentro") == Change::New);
    CHECK(of(news, "con \"virgolette\" e \xC3\xA0.txt") == Change::New);
    CHECK(of(news, "src/main.cpp") == Change::None && of(news, "src") == Change::None && of(news, "") == Change::None);
    CHECK(git_changed_below(news, "src") && git_changed_below(news, "docs") && git_changed_below(news, "") && git_changed_below(news, "src-altro"));
    CHECK(!git_changed_below(news, "sr") && !git_changed_below(news, "tests") && !git_changed_below(news, "zz") && !git_changed_below(news, "tolto.txt"));
    CHECK(git_ignores(news, "build") && git_ignores(news, "build/release/a.obj") && git_ignores(news, "src/.cache"));
    CHECK(!git_ignores(news, "build2") && !git_ignores(news, "src") && !git_ignores(news, "") && !git_ignores(news, "src/.cache2"));
}

TEST(git_counts_the_lines) {
    Scratch scratch;
    GitNews news = read(k_status, scratch.arena);
    constexpr const char* k_counts[] = {"12\t4\tsrc/barra.cpp", "24\t0\tsrc/tema chiaro.h", "-\t-\tconteso.cpp", "3\t1\tsrc/altro.cpp", "x", "", "5", "5\t", "5\t6"};
    for (const char* line : k_counts) git_numstat_line(&news, line, {});
    git_news_total(&news);
    CHECK(news.added == 36 && news.removed == 4);
    CHECK(git_find(news, "src/barra.cpp")->counted && !git_find(news, "conteso.cpp")->counted);
}

TEST(git_of_a_folder_inside_a_repository) {
    Scratch scratch;
    GitNews news = read(k_status, scratch.arena, "src/");
    CHECK(news.count == 3 && of(news, "barra.cpp") == Change::Modified && of(news, "tolto.txt") == Change::None);
    git_numstat_line(&news, "12\t4\tsrc/barra.cpp", "src/");
    git_numstat_line(&news, "9\t9\tbarra.cpp", "src/");
    CHECK(git_find(news, "barra.cpp")->added == 12 && git_ignores(news, ".cache") && !git_ignores(news, "build"));
}

TEST(git_lines_cut_short_do_no_harm) {
    Scratch scratch;
    const Str text = k_status;
    for (usize cut = 0; cut < text.len; ++cut) {
        const GitNews news = read(Str(text.ptr + cut, text.len - cut), scratch.arena);
        const GitNews other = read(Str(text.ptr, cut), scratch.arena);
        CHECK(news.count <= 10 && other.count <= 10);
    }
    CHECK(read("? \"\\\"\n? \"\\3\"\n? \"\n1 \n1 .M\n", scratch.arena).count <= 3);
    GitNews twice = read("1 D. N... 1 0 0 a 0 a.txt\n? a.txt\n", scratch.arena);
    CHECK(twice.count == 1 && of(twice, "a.txt") == Change::Modified);
}

TEST(git_says_where_a_file_differs) {
    LineHunk h;
    CHECK(git_hunk("@@ -12,3 +14,2 @@ void f() {", &h) && h.line == 13 && h.added == 2 && h.removed == 3);
    CHECK(git_hunk("@@ -9 +12 @@", &h) && h.line == 11 && h.added == 1 && h.removed == 1);
    CHECK(git_hunk("@@ -0,0 +1,40 @@", &h) && h.line == 0 && h.added == 40 && h.removed == 0);
    CHECK(git_hunk("@@ -16,2 +18,0 @@", &h) && h.line == 18 && h.added == 0 && h.removed == 2); // taken away after line 18, before what is now the 19th
    CHECK(git_hunk("@@ -1,5 +0,0 @@", &h) && h.line == 0 && h.added == 0);
    const char* const others[] = {"", "@@", "@@ -", "@@ -1", "@@ -1 +", "@@ -1 +2", "@@ -a +2 @@", "@@ -1,x +2 @@", "+@@ -1 +2 @@", "--- a/file", "@@ -99999999999 +1 @@"};
    for (const char* other : others) CHECK(!git_hunk(other, &h));
}

TEST(git_says_which_lines_are_gone) {
    Arena arena = arena_create(CELERE_MB(16));
    FileDiff d;
    const char* const lines[] = {"diff --git a/x.sql b/x.sql", "--- a/x.sql", "+++ b/x.sql", "@@ -3,2 +3 @@ create", "--- un commento", "-  id int,\r", "+  id bigint,", "\\ No newline at end of file",
                                 "@@ -9,0 +9 @@", "+@@ -1 +1 @@", "@@ -12 +12,0 @@", "-"};
    for (const char* line : lines) file_diff_line(&d, &arena, line);
    CHECK(d.count == 3 && d.gone_count == 3 && file_diff_has_gone(d));
    CHECK(str_eq(d.gone[0], "-- un commento") && str_eq(d.gone[1], "  id int,") && !d.gone[2].len);

    FileDiff cut; // it says two, and has one
    file_diff_line(&cut, &arena, "@@ -3,2 +3 @@");
    file_diff_line(&cut, &arena, "-uno");
    CHECK(cut.count == 1 && !file_diff_has_gone(cut));

    FileDiff many; // of too many none is shown; the lines that are new are lit all the same
    file_diff_line(&many, &arena, "@@ -1,30000 +1,2 @@");
    for (u32 i = 0; i < 30000; ++i) file_diff_line(&many, &arena, "-x");
    file_diff_line(&many, &arena, "@@ -30009 +11 @@");
    CHECK(many.count == 2 && !file_diff_has_gone(many));

    char line[4200] = "-a"; // a very long one is cut, not inside a letter
    for (u32 i = 2; i + 1 < sizeof(line); i += 2) line[i] = '\xC3', line[i + 1] = '\xA8';
    FileDiff one;
    file_diff_line(&one, &arena, "@@ -1 +1 @@");
    file_diff_line(&one, &arena, Str(line, sizeof(line)));
    CHECK(one.gone_count == 1 && one.gone[0].len == 3999);
    arena_destroy(&arena);
}

TEST(how_far_from_the_server) {
    Arena arena = arena_create(CELERE_MB(4));
    const GitNews both = read("# branch.head main\n# branch.upstream origin/main\n# branch.ab +2 -13\n", &arena);
    CHECK(both.follows && both.ahead == 2 && both.behind == 13);
    const GitNews even = read("# branch.head main\n# branch.upstream origin/main\n# branch.ab +0 -0\n", &arena);
    CHECK(even.follows && !even.ahead && !even.behind);
    const GitNews alone = read("# branch.head prova\n", &arena); // it goes with none
    CHECK(!alone.follows && !alone.ahead);
    const char* const broken[] = {"# branch.ab +", "# branch.ab +2", "# branch.ab +2 ", "# branch.ab +2 -", "# branch.ab +x -y"};
    for (const char* line : broken) CHECK(!read(line, &arena).follows);
    CHECK(read("# branch.ab +99999999999 -1\n", &arena).ahead == 99999);
    arena_destroy(&arena);
}

TEST(the_name_of_a_branch) {
    const char* const good[] = {"main", "prova/mia", "v2.0", "tema-chiaro", "\xC3\xA8-nuovo", "a@b", "x{y}", "#12"};
    for (const char* name : good) CHECK(branch_name_ok(name));
    const char* const bad[] = {"", "-D", "--force", "/a", "a/", ".a", "a.", "a..b", "a//b", "a/.b", "a@{1}", "a.lock", "a.lock/b", "HEAD", "@", "a b", "a\tb", "a~1", "a^", "a:b", "a?", "a*", "a[b", "a\\b", "a\"b", "a\x7F"};
    for (const char* name : bad) CHECK(!branch_name_ok(name));
    char longest[121];
    for (char& c : longest) c = 'a';
    CHECK(branch_name_ok(Str(longest, 120)) && !branch_name_ok(Str(longest, 121)));
}
