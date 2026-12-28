#include "celere/core/arena.h"
#include "disk.h"
#include "test.h"

#include <filesystem>

using namespace celere;
using namespace orbit;

TEST(disk_knows_what_can_be_a_name) {
    const char* const good[] = {"tema.cpp", ".gitignore", "con uno spazio.txt", "citt\xC3\xA0.md", "console.h", "com10.txt", "a", "a..b"};
    for (const char* name : good) CHECK(!name_problem(name));
    const char* const bad[] = {"", "a/b", "a\\b", "a:b", "che?.txt", "\"x\"", "a|b", "fine.", "fine ", " inizio", "con", "NUL.txt", "Com1.log", "lpt9", ".git", ".GIT", "a\tb"};
    for (const char* name : bad) CHECK(name_problem(name) != nullptr);
}

TEST(disk_makes_and_renames_and_covers_nothing) {
    Scratch scratch;
    char folder[700], a[900], b[900], capital[900], inside[900], moved[900];
    format(folder, sizeof(folder), "%s/tests_disk", os::exe_dir(scratch.arena)); // of this build: the others run at the same time
    std::filesystem::remove_all(folder);
    CHECK(os::dir_create(folder));
    format(a, sizeof(a), "%s/a.txt", folder);
    format(capital, sizeof(capital), "%s/A.txt", folder);
    format(b, sizeof(b), "%s/b", folder);
    format(inside, sizeof(inside), "%s/b/a.txt", folder);
    format(moved, sizeof(moved), "%s/c", folder);
    CHECK(!disk_do(DiskWork::NewFile, "", a) && os::path_kind(a) == os::PathKind::File);
    CHECK(os::file_write(a, "qui", 3));
    CHECK(disk_do(DiskWork::NewFile, "", a) != nullptr); // it is there: what is in it stays
    Str text;
    CHECK(os::file_read(a, scratch.arena, &text) && str_eq(text, "qui"));
    CHECK(!disk_do(DiskWork::NewFolder, "", b) && os::path_kind(b) == os::PathKind::Folder);
    CHECK(disk_do(DiskWork::NewFolder, "", b) != nullptr && disk_do(DiskWork::Rename, a, b) != nullptr);
    CHECK(!disk_do(DiskWork::Rename, a, capital)); // only a capital letter: it is that very file
    const os::DirList list = os::dir_list(folder, scratch.arena);
    bool there = false;
    for (u32 i = 0; i < list.count; ++i) there = there || str_eq(list.entries[i].name, "A.txt");
    CHECK(there);
    char small[900], grave[900]; // the capital of a letter with an accent: the same file for Windows too, and nothing else is covered
    format(small, sizeof(small), "%s/\xC3\xA9.txt", folder);
    format(grave, sizeof(grave), "%s/\xC3\x89.txt", folder);
    CHECK(!disk_do(DiskWork::NewFile, "", small) && !disk_do(DiskWork::Rename, small, grave));
    // Letters that are the same word for whoever reads, and two files for Windows: the other one stays.
    const char* const pairs[][2] = {{"\xCF\x83", "\xCF\x82"}, {"\xC5\xBF", "s"}, {"\xE2\x84\xAA", "k"}, {"\xC4\xB1", "i"}, {"\xC3\x9F", "\xE1\xBA\x9E"}, {"\xCE\xBC", "\xC2\xB5"}}; // the two small sigmas, a long s, the sign of Kelvin, an i without its point, sharp s, mu
    for (const auto& pair : pairs) {
        char one[900], other[900];
        format(one, sizeof(one), "%s/%s.txt", folder, pair[0]);
        format(other, sizeof(other), "%s/%s.txt", folder, pair[1]);
        CHECK(os::file_write(one, "uno", 3));
        if (os::path_kind(other) != os::PathKind::None) continue; // for Windows they are one
        CHECK(os::file_write(other, "due", 3));
        CHECK(disk_do(DiskWork::Rename, one, other) != nullptr);
        CHECK(os::file_read(other, scratch.arena, &text) && str_eq(text, "due"));
    }
    CHECK(!disk_do(DiskWork::Rename, capital, inside));
    CHECK(!disk_do(DiskWork::Rename, b, moved)); // a folder, with what it holds
    format(inside, sizeof(inside), "%s/c/a.txt", folder);
    CHECK(os::file_read(inside, scratch.arena, &text) && str_eq(text, "qui"));
    CHECK(disk_do(DiskWork::Rename, a, b) != nullptr);  // there is nothing there any more
    CHECK(!disk_do(DiskWork::Trash, a, ""));            // and somebody else has thrown it away already
    std::filesystem::remove_all(folder);
}
