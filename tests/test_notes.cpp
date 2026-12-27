#include "notes.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {

struct Notes {
    edit::Document d;
    explicit Notes(Str text) {
        edit::document_init(&d);
        edit::document_new(&d, "Appunti.md");
        edit::document_set_text(&d, text);
    }
    ~Notes() { edit::document_destroy(&d); }
    bool sends(u32 line, Str text) {
        Scratch scratch;
        return str_eq(piece_text(d, piece_at(&d, line), scratch.arena), text);
    }
};

} // namespace

TEST(notes_without_titles_are_divided_by_empty_lines) {
    Notes n("uno\ndue\n\n\ntre\n  \nquattro");
    CHECK(n.sends(0, "uno\ndue") && n.sends(1, "uno\ndue"));
    CHECK(n.sends(2, "uno\ndue")); // just under it: one has given Enter, and it is still that
    CHECK(n.sends(3, ""));
    CHECK(n.sends(4, "tre") && n.sends(5, "tre") && n.sends(6, "quattro") && n.sends(99, "quattro"));
    const Piece piece = piece_at(&n.d, 1);
    CHECK(piece.from == 0 && piece.to == 2 && piece.body == 0);
}

TEST(notes_under_a_title_go_together_without_it) {
    Notes n("prima\n\n# Tema chiaro\n\nuno\n\ndue\n\n## Per dopo\ntre\n# Vuoto\n");
    CHECK(n.sends(0, "prima") && n.sends(1, "prima"));
    for (u32 line = 2; line < 8; ++line) CHECK(n.sends(line, "uno\n\ndue"));
    const Piece piece = piece_at(&n.d, 5);
    CHECK(piece.from == 2 && piece.body == 3 && piece.to == 7); // the title is seen to be part of it
    CHECK(n.sends(8, "tre") && n.sends(9, "tre") && n.sends(10, "") && n.sends(11, ""));
}

TEST(notes_keep_code_whole) { // a '#' and an empty line in it divide nothing
    Notes n("prova questo:\n```\n# commento\n\nls\n```\nfine\n\n#senza spazio");
    CHECK(n.sends(0, "prova questo:\n```\n# commento\n\nls\n```\nfine") && n.sends(3, "prova questo:\n```\n# commento\n\nls\n```\nfine"));
    CHECK(n.sends(8, "#senza spazio"));
    Notes empty("");
    CHECK(empty.sends(0, ""));
}
