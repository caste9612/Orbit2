// What the programs in a terminal say, brought down to one thing (telling.h).

#include "telling.h"
#include "test.h"

using namespace celere;
using namespace orbit;
using term::BlockedOn;
using term::ProgramState;
using term::ProgramStatus;

namespace {

ProgramStatus one(const char* id, ProgramState state, u64 number, const char* message = "") {
    ProgramStatus s;
    s.id = id;
    s.state = state;
    s.number = number;
    s.message = message;
    return s;
}
template <u32 N> void hear(Telling* t, const ProgramStatus (&all)[N], bool seen = false, i64 time = 100) { telling_read(t, {all, N}, seen, time); }

} // namespace

TEST(telling_who_waits_comes_first) {
    Telling t;
    hear(&t, {one("", ProgramState::Working, 9, "Costruisce"), one("a", ProgramState::Blocked, 3, "Scrivo sopra?"), one("b", ProgramState::Error, 8)});
    CHECK(t.is == Tells::Waits && !t.news && str_eq(t.words, "Scrivo sopra?"));
    hear(&t, {one("", ProgramState::Working, 9, "Costruisce"), one("b", ProgramState::Error, 8, "Manca un file")});
    CHECK(t.is == Tells::Failed && t.news && str_eq(t.words, "Non riuscito: Manca un file"));
    hear(&t, {one("", ProgramState::Working, 9, "Costruisce"), one("b", ProgramState::Error, 8, "Manca un file")}, true); // it has been looked at
    CHECK(t.is == Tells::Works && !t.news && str_eq(t.at.what, "Costruisce") && !t.words[0]);
    telling_read(&t, {}, false, 100);
    CHECK(t.is == Tells::Nothing && !t.words[0] && !t.at.what[0]);
}

TEST(telling_what_it_wants) {
    Telling t;
    ProgramStatus s = one("", ProgramState::Blocked, 1);
    hear(&t, {s});
    CHECK(str_eq(t.words, "Chiede qualcosa"));
    s.blocked_on = BlockedOn::Permission;
    hear(&t, {s});
    CHECK(str_eq(t.words, "Chiede il permesso"));
    s.message = "git push";
    hear(&t, {s});
    CHECK(str_eq(t.words, "Chiede il permesso: git push"));
    s.blocked_on = BlockedOn::Auth;
    s.message = {};
    hear(&t, {s});
    CHECK(str_eq(t.words, "Chiede di accedere"));
    s.blocked_on = BlockedOn::Question;
    s.title = "Prove"; // without a message, what this part is called
    hear(&t, {s});
    CHECK(str_eq(t.words, "Prove"));
}

TEST(telling_how_far_it_is) {
    Telling t;
    ProgramStatus s = one("", ProgramState::Working, 1, "Riscrive le prove");
    s.progress = 64;
    hear(&t, {s}, false, 100);
    CHECK(str_eq(t.at.what, "Riscrive le prove") && t.progress == 64 && t.at.since == 100);
    s.progress = 65;
    s.number = 2;
    hear(&t, {s}, false, 130); // it is the same work
    CHECK(t.progress == 65 && t.at.since == 100);
    s.message = {};
    hear(&t, {s});
    CHECK(str_eq(t.at.what, "Lavora") && t.progress == 65);
    s.progress = -1;
    hear(&t, {s});
    CHECK(!t.at.what[0] && t.progress == -1);
    s.state = ProgramState::Done;
    s.progress = 100;
    hear(&t, {s});
    CHECK(t.progress == -1);
}

TEST(telling_the_program_before_its_parts) {
    Telling t;
    hear(&t, {one("", ProgramState::Working, 1, "Tutto"), one("a", ProgramState::Working, 7, "Una"), one("b", ProgramState::Working, 8, "Due")});
    CHECK(str_eq(t.at.what, "Tutto") && t.others == 2);
    hear(&t, {one("a", ProgramState::Working, 9, "Una"), one("b", ProgramState::Working, 8, "Due")});
    CHECK(str_eq(t.at.what, "Una") && t.others == 1);
    hear(&t, {one("a", ProgramState::Done, 10), one("", ProgramState::Working, 1, "Tutto")}); // a part is done: nobody is called for that
    CHECK(t.is == Tells::Works && !t.news && t.others == 0);
}

TEST(telling_an_end_is_news_once) {
    Telling t;
    hear(&t, {one("", ProgramState::Done, 5, "48 prove passate")}, false, 100);
    CHECK(t.is == Tells::Done && t.news && t.when == 100);
    hear(&t, {one("", ProgramState::Done, 5, "48 prove passate"), one("a", ProgramState::Idle, 6)}, false, 110); // nobody has looked yet
    CHECK(t.is == Tells::Done && t.news && t.when == 100);
    hear(&t, {one("", ProgramState::Done, 5, "48 prove passate"), one("a", ProgramState::Idle, 6)}, true, 120);
    CHECK(t.is == Tells::Done && !t.news && str_eq(t.words, "48 prove passate"));
    hear(&t, {one("", ProgramState::Done, 7, "48 prove passate")}, true, 130); // once more
    CHECK(t.is == Tells::Done && t.news && t.when == 130);
}
TEST(telling_who_has_fallen_works_no_more) {
    Telling t;
    hear(&t, {one("", ProgramState::Working, 3, "Costruisce")});
    CHECK(t.is == Tells::Works);
    telling_program_ended(&t);
    hear(&t, {one("", ProgramState::Working, 3, "Costruisce")});
    CHECK(t.is == Tells::Nothing);
    hear(&t, {one("", ProgramState::Working, 4, "Costruisce")}); // another one, in the same terminal
    CHECK(t.is == Tells::Works);
    hear(&t, {one("", ProgramState::Done, 5)});
    telling_program_ended(&t);
    hear(&t, {one("", ProgramState::Done, 5)}); // that it is done stays
    CHECK(t.is == Tells::Done && t.news);
}