// What there is to commit: whose each file is, how they are listed, and what git says when it does not (commit.h, wrote.h).

#include "commit.h"
#include "test.h"
#include "wrote.h"

using namespace celere;
using namespace orbit;

namespace {

CommitFile file(const char* path, i32 chat) {
    CommitFile f;
    f.path = path;
    f.chat = chat;
    return f;
}

struct Taken {
    char paths[4][200] = {};
    i64 when[4] = {};
    u32 count = 0;
};
void take(void* user, Str path, i64 when) {
    Taken* t = static_cast<Taken*>(user);
    if (t->count == 4) return;
    format(t->paths[t->count], sizeof(t->paths[0]), "%s", path);
    t->when[t->count++] = when;
}
Taken read(Str line) {
    Taken t;
    wrote_line(line, &t, take);
    return t;
}

} // namespace

TEST(commit_lists_the_files_of_each_chat_under_its_name) {
    const CommitFile files[] = {file("a", 4), file("b", -1), file("c", 2), file("d", 4), file("e", 9)}; // 9: a chat that is not there any more has none
    const i32 chats[] = {2, 7, 4};
    CommitRow rows[11];
    CHECK(commit_rows(files, 4, chats, 3, rows) == 7u); // 7 has written nothing: its name is not there
    CHECK(rows[0].file == -1);
    CHECK(rows[0].chat == 2);
    CHECK(rows[1].file == 2);
    CHECK(rows[2].chat == 4);
    CHECK(rows[3].file == 0);
    CHECK(rows[4].file == 3);
    CHECK(rows[5].file == -1);
    CHECK(rows[5].chat == -1);
    CHECK(rows[6].file == 1);
}

TEST(commit_does_not_name_nobody_when_there_is_nobody_else) {
    const CommitFile files[] = {file("a", -1), file("b", -1)};
    CommitRow rows[5];
    CHECK(commit_rows(files, 2, nullptr, 0, rows) == 2u);
    CHECK(rows[0].file == 0);
    CHECK(rows[1].file == 1);
    CHECK(commit_rows(files, 0, nullptr, 0, rows) == 0u);
    const CommitFile of_one[] = {file("a", 3)}; // of a chat it is told, also when it is the only one
    const i32 chats[] = {3};
    CHECK(commit_rows(of_one, 1, chats, 1, rows) == 2u);
}

TEST(commit_says_why_git_has_not_made_it) {
    CHECK(str_eq(commit_problem("hint: x\nfatal: cannot do a partial commit during a merge.\n"), "C'\xC3\xA8 un'unione da finire: prima quella"));
    CHECK(str_eq(commit_problem("fatal: Unable to create 'C:/x/.git/index.lock': File exists.\n\nAnother git process seems to be running\n"), "Un altro programma sta usando git qui: riprova tra poco"));
    CHECK(str_eq(commit_problem("Author identity unknown\n\n*** Please tell me who you are.\n\nfatal: unable to auto-detect email address (got 'a@b.(none)')\n"), "git non sa chi sei: mancano user.name e user.email"));
    CHECK(str_eq(commit_problem("error: pathspec 'a' did not match\n"), "pathspec 'a' did not match"));
    CHECK(str_eq(commit_problem("prove: 3 rosse\nIl commit si ferma qui\nwarning: LF will be replaced\n\n"), "Il commit si ferma qui")); // a hook of the repository
    CHECK(str_eq(commit_problem(""), ""));
}

TEST(wrote_takes_what_is_on_the_disk) {
    Taken t = read(R"({"type":"user","toolUseResult":{"type":"create","filePath":"C:\\Lavoro\\a.cpp","content":"x","structuredPatch":[]},"timestamp":"2026-12-28T10:00:00.000Z"})");
    CHECK(t.count == 1u);
    CHECK(str_eq(t.paths[0], "C:\\Lavoro\\a.cpp"));
    CHECK(t.when[0] == unix_time("2026-12-28T10:00:00.000Z"));
    t = read(R"({"type":"user","toolUseResult":{"stdout":"","bashEditDiff":{"changedFiles":["C:\\Lavoro\\b.cpp","C:\\Lavoro\\c d.h"]}},"timestamp":"2026-12-28T10:00:00.000Z"})");
    CHECK(t.count == 2u);
    CHECK(str_eq(t.paths[1], "C:\\Lavoro\\c d.h"));
}

TEST(wrote_leaves_what_was_only_read_or_refused) {
    CHECK(read(R"({"type":"user","toolUseResult":{"type":"text","file":{"filePath":"C:\\Lavoro\\a.cpp","content":"structuredPatch"}},"timestamp":"2026-12-28T10:00:00.000Z"})").count == 0u);
    CHECK(read(R"({"type":"user","toolUseResult":"Error: refused","timestamp":"2026-12-28T10:00:00.000Z"})").count == 0u);
    CHECK(read(R"({"type":"assistant","message":{"content":[{"type":"tool_use","name":"Write","input":{"file_path":"C:\\Lavoro\\a.cpp"}}]}})").count == 0u);
    CHECK(read("").count == 0u);
    CHECK(read("{\"toolUseResult\":").count == 0u);
}
