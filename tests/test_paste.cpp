#include "celere/core/arena.h"
#include "paste.h"
#include "test.h"

#include <cstring>

using namespace celere;
using namespace orbit;

TEST(a_file_of_the_repository_is_named_as_claude_wants) {
    char text[64];
    CHECK(path_as_mention("src/tema.cpp", text, sizeof(text)) == 14 && str_eq(text, "@src/tema.cpp "));
    CHECK(path_as_mention("con uno spazio.txt", text, sizeof(text)) && str_eq(text, "@\"con uno spazio.txt\" "));
    CHECK(path_as_mention("un nome che qui dentro non ci sta tutto, e allora non ci va proprio.txt", text, sizeof(text)) == 0); // half a name is another file
}

TEST(paste_paths_are_words_of_a_command_line) {
    char out[400];
    const Str plain[] = {"C:\\esempio\\src\\main.cpp", "D:\\due.txt"};
    CHECK(paths_as_text(plain, 2, false, out, sizeof(out)) == std::strlen(out));
    CHECK(str_eq(out, "C:\\esempio\\src\\main.cpp D:\\due.txt "));

    const Str spaces[] = {"C:\\Con uno spazio\\a.png", "C:\\Citt\xC3\xA0\\b.png"};
    paths_as_text(spaces, 2, false, out, sizeof(out));
    CHECK(str_eq(out, "\"C:\\Con uno spazio\\a.png\" C:\\Citt\xC3\xA0\\b.png ")); // an accent is a letter

    // PowerShell would look for a variable between double quotes, and its own quote is written twice.
    const Str signs[] = {"C:\\costa $5\\l'altro.txt", "C:\\a&b.txt"};
    paths_as_text(signs, 2, true, out, sizeof(out));
    CHECK(str_eq(out, "'C:\\costa $5\\l''altro.txt' 'C:\\a&b.txt' "));
}

TEST(paste_a_path_is_whole_or_is_not_there) {
    char out[40];
    const Str paths[] = {"C:\\un nome troppo lungo per stare qui dentro.txt", "C:\\b.txt"};
    paths_as_text(paths, 2, false, out, sizeof(out));
    CHECK(str_eq(out, "C:\\b.txt "));
    CHECK(paths_as_text(nullptr, 0, false, out, sizeof(out)) == 0 && !out[0]);
}

TEST(paste_a_picture_has_its_file_and_the_old_ones_go) {
    Scratch scratch;
    char folder[700], old[900], other[900], path[900], second[900];
    format(folder, sizeof(folder), "%s/tests_pictures", os::exe_dir(scratch.arena)); // of this build: the others run at the same time
    CHECK(os::dir_create(folder));
    format(old, sizeof(old), "%s/immagine-20200101-101010.png", folder);
    format(other, sizeof(other), "%s/di-un-altro.png", folder);
    CHECK(os::file_write(old, "x", 1) && os::file_write(other, "x", 1));

    const u8 pixels[2 * 2 * 4] = {0, 0, 255, 255, 0, 255, 0, 255, 255, 0, 0, 255, 255, 255, 255, 255};
    const os::ClipboardImage picture = {pixels, 2, 2, 8};
    const os::DirList before = os::dir_list(folder, scratch.arena);
    CHECK(before.ok && before.count == 2);
    const i64 later = before.entries[0].modified + 31 * 24 * 3600;
    CHECK(picture_keep(folder, picture, later, path, sizeof(path)));
    CHECK(os::path_kind(path) == os::PathKind::File);
    CHECK(os::path_kind(old) == os::PathKind::None);   // more than a month
    CHECK(os::path_kind(other) == os::PathKind::File); // not one of ours
    CHECK(!std::strchr(path, '/'));

    CHECK(picture_keep(folder, picture, before.entries[0].modified, second, sizeof(second)));
    char third[900];
    CHECK(picture_keep(folder, picture, before.entries[0].modified, third, sizeof(third))); // in the same second
    CHECK(!str_eq(second, third) && os::path_kind(second) == os::PathKind::File && os::path_kind(third) == os::PathKind::File);
    const char* made[] = {path, second, third, other};
    for (const char* file : made) CHECK(os::file_delete(file));
}
