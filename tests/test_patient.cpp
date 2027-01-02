#include "git_start.h"
#include "patient.h"
#include "said.h"
#include "test.h"

#include <filesystem>

using namespace celere;
using namespace orbit;

TEST(patient_tells_a_file_that_is_not_there_from_one_that_is) {
    Scratch scratch;
    char folder[700], path[900], first[900], second[900];
    format(folder, sizeof(folder), "%s/tests.patient", os::exe_dir(scratch.arena)); // (a dot in the folder is not that of the name)
    std::filesystem::remove_all(folder);
    CHECK(os::dir_create(folder));
    format(path, sizeof(path), "%s/session.txt", folder);
    format(first, sizeof(first), "%s/session-unread.txt", folder);
    format(second, sizeof(second), "%s/session-unread-2.txt", folder);
    Str text = "prima";
    CHECK(read_patiently(path, scratch.arena, &text) == Read::None && !text.len);
    CHECK(read_patiently(folder, scratch.arena, &text) == Read::None);
    CHECK(os::file_write(path, "uno", 3) && read_patiently(path, scratch.arena, &text) == Read::Done && str_eq(text, "uno"));
    CHECK(put_aside(path) && os::path_kind(path) == os::PathKind::None && os::path_kind(first) == os::PathKind::File);
    CHECK(os::file_write(path, "due", 3) && put_aside(path)); // what was put aside before stays
    CHECK(read_patiently(first, scratch.arena, &text) == Read::Done && str_eq(text, "uno"));
    CHECK(read_patiently(second, scratch.arena, &text) == Read::Done && str_eq(text, "due"));
    format(path, sizeof(path), "%s/senza", folder);
    format(first, sizeof(first), "%s/senza-unread", folder);
    CHECK(os::file_write(path, "tre", 3) && put_aside(path) && os::path_kind(first) == os::PathKind::File);
    std::filesystem::remove_all(folder);
}

TEST(git_is_looked_for_up_to_the_disk) {
    Scratch scratch;
    char folder[700], inside[900], mark[900];
    format(folder, sizeof(folder), "%s/tests_around", os::exe_dir(scratch.arena));
    format(inside, sizeof(inside), "%s/src/uno", folder);
    format(mark, sizeof(mark), "%s/.git", folder);
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(inside);
    CHECK(os::file_write(mark, "gitdir: altrove", 15)); // as in a worktree, where it is a file
    CHECK(git_is_around(folder) && git_is_around(inside));
    std::filesystem::remove_all(folder);
    CHECK(!git_is_around("") && !git_is_around("Z:/non/c'\xC3\xA8") && !git_is_around("Z:\\") && !git_is_around("//"));
}

TEST(said_keeps_the_end) {
    static Said said;
    CHECK(!said.all().len && !said.last().len);
    said.add("uno");
    said.add("due");
    CHECK(str_eq(said.all(), "uno\ndue\n") && str_eq(said.last(), "uno\ndue"));
    for (u32 i = 0; i < 2000; ++i) said.add("un nome lungo.txt");
    said.add("CONFLICT (content)");
    CHECK(str_has(said.all(), "CONFLICT (content)") && !str_has(said.all(), "due"));
    CHECK(said.length < sizeof(said.text) && !said.text[said.length]);
    static char page[20000];
    for (char& c : page) c = 'x';
    said.add(Str(page, sizeof(page))); // one line longer than all of it
    said.add("fine");
    CHECK(str_has(said.all(), "fine") && said.length < sizeof(said.text) && !said.text[said.length]);
    said.clear();
    CHECK(!said.all().len);
}
