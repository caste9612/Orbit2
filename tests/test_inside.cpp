#include "celere/core/arena.h"
#include "inside.h"
#include "test.h"

#include <cstring>

using namespace celere;
using namespace orbit;

namespace {
bool take(Found* f, const char* path, const char* line, const char* column, Str text) { // as git writes it, with a zero between one and the other
    char all[2000];
    usize at = 0;
    const Str parts[] = {path, line, column};
    for (Str p : parts) {
        std::memcpy(all + at, p.ptr, p.len);
        at += p.len;
        all[at++] = 0;
    }
    std::memcpy(all + at, text.ptr, text.len);
    return found_take(f, Str(all, at + text.len));
}
Str hit(const FoundLine& l) { return Str(l.text.ptr + l.from, l.to - l.from); }
} // namespace

TEST(inside_puts_the_lines_under_their_file) {
    Found f;
    found_begin(&f, "tema");
    CHECK(take(&f, "src/a.cpp", "12", "9", "        tema = 1;\r"));
    CHECK(take(&f, "src/a.cpp", "40", "1", "Tema()"));
    CHECK(take(&f, "docs/b c.md", "3", "7", "\tun\ttema"));
    CHECK(f.file_count == 2 && f.line_count == 3);
    CHECK(str_eq(f.files[0].path, "src/a.cpp") && f.files[0].first == 0 && f.files[0].count == 2);
    CHECK(str_eq(f.files[1].path, "docs/b c.md") && f.files[1].first == 2 && f.files[1].count == 1);
    CHECK(str_eq(f.lines[0].text, "tema = 1;") && f.lines[0].line == 11 && f.lines[0].column == 8);
    CHECK(str_eq(hit(f.lines[0]), "tema") && str_eq(hit(f.lines[1]), "Tema"));
    CHECK(str_eq(f.lines[2].text, "un tema"));

    Found again; // looked for once more: what was closed stays so
    f.files[1].closed = true;
    found_begin(&again, "tema");
    take(&again, "docs/b c.md", "3", "7", "\tun\ttema");
    take(&again, "src/a.cpp", "12", "9", "        tema = 1;");
    found_keep_closed(f, &again);
    CHECK(again.files[0].closed && !again.files[1].closed);
    arena_destroy(&f.arena);
    arena_destroy(&again.arena);
}

TEST(inside_shows_the_words_of_a_long_line) {
    Found f;
    found_begin(&f, "tema");
    static char text[1500];
    for (usize i = 0; i + 1 < sizeof(text); i += 2) std::memcpy(text + i, "\xC3\xA8", 2); // two bytes a letter: never cut in the middle
    std::memcpy(text + 900, "tema", 4);
    CHECK(take(&f, "a.txt", "1", "901", Str(text, 1400)));
    const FoundLine& l = f.lines[0];
    CHECK(str_eq(hit(l), "tema") && l.text.len < 260 && l.column == 900);
    CHECK((static_cast<u8>(l.text.ptr[0]) & 0xC0) != 0x80);
    CHECK((l.text.len - 4) % 2 == 0);
    arena_destroy(&f.arena);
}

TEST(inside_takes_any_line) {
    Found f;
    found_begin(&f, "tema");
    CHECK(!found_take(&f, "") && !found_take(&f, "fatal: not a git repository") && !found_take(&f, Str("a\0b\0c", 5)));
    CHECK(!take(&f, "a.txt", "0", "1", "x") && !take(&f, "a.txt", "1", "", "x") && !take(&f, "", "1", "1", "x"));
    CHECK(f.line_count == 0 && f.file_count == 0);
    CHECK(take(&f, "a.txt", "1", "99", "x")); // a place beyond the end: the line, and nothing lit
    CHECK(f.lines[0].from == f.lines[0].to || f.lines[0].to <= f.lines[0].text.len);
    for (u32 i = f.line_count; i < k_most_found; ++i) CHECK(take(&f, "b.txt", "2", "1", "tema"));
    CHECK(!f.more && !take(&f, "c.txt", "2", "1", "tema") && f.more && f.line_count == k_most_found);
    arena_destroy(&f.arena);
}

TEST(inside_gives_the_words_to_git_as_they_are) {
    char out[100];
    const auto as = [&](Str words) {
        grep_words(words, out, sizeof(out));
        return Str(out);
    };
    CHECK(str_eq(as("due parole"), "\"due parole\""));
    CHECK(str_eq(as("a\"b"), "\"a\\\"b\""));
    CHECK(str_eq(as("C:\\x\\"), "\"C:\\x\\\\\""));
    CHECK(str_eq(as("\\\""), "\"\\\\\\\"\""));
}
