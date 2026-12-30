// What was sent from the page of a chat, until the conversation has it (sent.h).

#include "sent.h"
#include "test.h"

#include <cstring>

using namespace celere;
using namespace orbit;

namespace {

struct Told {
    Story s;
    Arena arena = arena_create(CELERE_MB(8));
    Told() { story_open(&s); }
    ~Told() {
        story_close(&s);
        arena_destroy(&arena);
    }
    void asks(const char* words) { story_line(&s, push_strf(&arena, R"({"type":"user","message":{"content":"%s"},"origin":{"kind":"human"},"timestamp":"2026-12-30T10:00:00.000Z"})", words)); }
    void hears(const char* words) {
        story_line(&s, push_strf(&arena, R"({"type":"attachment","attachment":{"type":"queued_command","prompt":"%s","commandMode":"prompt","origin":{"kind":"human"}},"timestamp":"2026-12-30T10:01:00.000Z"})", words));
    }
};

} // namespace

TEST(sent_is_there_until_the_conversation_has_it) {
    Told t;
    Sent sent;
    t.asks("Va bene.");
    sent_look(&sent, t.s);
    sent_add(&sent, "  Va bene.\n", false, 10);
    CHECK(sent.count == 1 && str_eq(sent.items[0].words, "Va bene.") && sent.items[0].state == SentState::Going);
    sent_look(&sent, t.s); // the same words, but those of before
    CHECK(sent.count == 1);
    t.asks("Va bene.");
    sent_look(&sent, t.s);
    CHECK(sent.count == 0);
}

TEST(sent_while_it_works_is_heard_meanwhile) {
    Told t;
    Sent sent;
    t.asks("Metti i secondi.");
    sent_look(&sent, t.s);
    sent_add(&sent, "Solo se\nlo si chiede.", true, 10);
    sent_add(&sent, "E le prove?", true, 11);
    CHECK(sent.count == 2 && sent.items[1].state == SentState::Queue);
    t.hears("Solo se lo si chiede.");
    sent_look(&sent, t.s);
    CHECK(sent.count == 1 && str_eq(sent.items[0].words, "E le prove?"));
    t.asks("E le prove?");
    sent_look(&sent, t.s);
    CHECK(sent.count == 0);
}

TEST(sent_that_come_together_go_together) {
    Told t;
    Sent sent;
    sent_add(&sent, "ok", true, 1);
    sent_add(&sent, "ok", true, 2);
    sent_add(&sent, "poi le prove", true, 3);
    t.hears("ok");
    sent_look(&sent, t.s);
    CHECK(sent.count == 2); // one of the two
    t.asks("ok\\npoi le prove");
    sent_look(&sent, t.s);
    CHECK(sent.count == 0);
}

TEST(sent_with_a_picture_comes_with_another_name) {
    Told t;
    Sent sent;
    sent_add(&sent, "C:/immagini/uno.png guarda", false, 1);
    sent_add(&sent, "e poi dimmi", true, 2);
    t.asks("[Image #1] guarda");
    sent_look(&sent, t.s);
    CHECK(sent.count == 1 && str_eq(sent.items[0].words, "e poi dimmi"));
}

TEST(sent_and_nothing_comes_says_so) {
    Sent sent;
    sent_add(&sent, "/model", false, 10);
    CHECK(sent_wait(&sent, false, 10) > 0);
    CHECK(sent_wait(&sent, false, 12) == 0 && sent.items[0].state == SentState::Quiet);
    sent_add(&sent, "Vai avanti", true, 20); // one has gone on: that of before is over
    CHECK(sent.count == 1 && str_eq(sent.items[0].words, "Vai avanti"));
    CHECK(sent_wait(&sent, true, 100) == 0 && sent.items[0].state == SentState::Queue); // as long as it works
    CHECK(sent_wait(&sent, false, 200) > 0 && sent.items[0].state == SentState::Queue); // it has just stopped
    CHECK(sent_wait(&sent, false, 207) == 0 && sent.items[0].state == SentState::Quiet);
}

TEST(sent_is_cut_at_a_letter_and_known_all_the_same) {
    Told t;
    Sent sent;
    Arena arena = arena_create(CELERE_MB(1));
    char* long_one = push_array<char>(&arena, 4001);
    long_one[0] = 'a';
    for (u32 i = 1; i + 1 < 4001; i += 2) long_one[i] = '\xC3', long_one[i + 1] = '\xA8'; // of two bytes each
    long_one[3999] = 0;
    sent_add(&sent, Str(long_one), false, 1);
    CHECK(std::strlen(sent.items[0].words) == 1599);
    t.asks(long_one);
    sent_look(&sent, t.s);
    CHECK(sent.count == 0);
    for (u32 i = 0; i < 9; ++i) sent_add(&sent, "ancora", true, 1);
    CHECK(sent.count == k_most_sent);
    sent_forget(&sent, 99);
    CHECK(sent.count == k_most_sent);
    arena_destroy(&arena);
}
