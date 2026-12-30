#include "cursors.h"

#include "celere/core/text.h"
#include "test.h"

using namespace orbit;

TEST(cursors_come_back_as_they_were_written) {
    char text[300];
    CursorChoice c;
    CHECK(!cursor_write(c, text, sizeof(text)) && cursor_ready(c.moves) == 0);
    c.moves = k_cursors[3].moves;
    c.shape = CursorShape::Block;
    CHECK(str_eq(Str(text, cursor_write(c, text, sizeof(text))), "cursor block repo fade comet medium glides\n"));
    c.moves.warm = true;
    c.color = CursorColor::Text;
    cursor_changed(&c);
    CHECK(c.has_own && c.own == c.moves && cursor_ready(c.moves) == -1);
    c.moves = k_cursors[2].moves; // another in its place: the user's own is still there
    cursor_changed(&c);
    CHECK(c.own.warm && !c.moves.warm);
    const usize length = cursor_write(c, text, sizeof(text));
    CursorChoice back;
    Str rest(text, length);
    for (Str line; next_line(&rest, &line);) CHECK(cursor_read(line, &back));
    CHECK(back == c);
}

TEST(cursors_of_another_version_are_as_near_as_they_can) {
    CursorChoice c;
    CHECK(cursor_read("cursor star plaid fade spiral long glides hums", &c));
    CHECK(c.shape == CursorShape::Line && c.color == CursorColor::Repo && c.moves.blink == CursorBlink::Smooth && c.moves.length == CursorLength::Long);
    CHECK(c.moves.glides && !c.moves.warm && !c.moves.glows && !c.has_own);
    CHECK(!cursor_read("cursors", &c) && !cursor_read("theme night", &c) && !cursor_read("", &c));
    for (u32 i = 0; i < k_ready_cursors; ++i) CHECK(cursor_ready(k_cursors[i].moves) == static_cast<i32>(i)); // no two are the same
}
