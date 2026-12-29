#include "notices.h"

#include "celere/core/parse.h"
#include "celere/core/text.h"
#include "test.h"

using namespace celere;
using namespace orbit;

TEST(notices_go_where_the_user_is) {
    NoticeChoices c;
    NoticeWays w = notice_ways(c, Notice::Waits, true, 1000);
    CHECK(w.here && !w.windows && w.sound);
    w = notice_ways(c, Notice::Waits, false, 1000);
    CHECK(!w.here && w.windows && w.sound);
    w = notice_ways(c, Notice::GitFailed, false, 1000); // of this one Windows says nothing
    CHECK(!w.here && !w.windows && !w.sound);
    w = notice_ways(c, Notice::None, true, 1000);
    CHECK(!w.here && !w.windows && !w.sound);
}

TEST(notices_are_quiet_for_as_long_as_asked) {
    NoticeChoices c;
    CHECK(!notices_quiet(c, 1000));
    c.quiet_until = 2000;
    CHECK(notices_quiet(c, 1999) && !notices_quiet(c, 2000));
    const NoticeWays w = notice_ways(c, Notice::Waits, false, 1500);
    CHECK(!w.here && !w.windows && !w.sound);
    CHECK(notice_ways(c, Notice::Waits, false, 2000).windows);
    c.quiet_until = k_quiet_always;
    CHECK(notices_quiet(c, 1ll << 40));
}

TEST(notices_tell_of_a_chat_once) {
    NoticeOfChat n;
    f64 again = 0;
    CHECK(notice_of_chat(&n, Notice::None, false, 10, &again) == Notice::None && again == 0);
    CHECK(notice_of_chat(&n, Notice::Done, false, 11, &again) == Notice::None && again > 1.4 && again <= k_notice_settles);
    CHECK(notice_of_chat(&n, Notice::None, false, 12, &again) == Notice::None && again == 0); // it went on by itself: it had not finished
    CHECK(notice_of_chat(&n, Notice::Done, false, 20, &again) == Notice::None);
    CHECK(notice_of_chat(&n, Notice::Done, false, 21.6, &again) == Notice::Done);
    CHECK(notice_of_chat(&n, Notice::Done, false, 60, &again) == Notice::None && again == 0); // once
    CHECK(notice_of_chat(&n, Notice::Waits, false, 61, &again) == Notice::None && again > 0); // it asks, now: that is another thing
    CHECK(notice_of_chat(&n, Notice::Waits, false, 63, &again) == Notice::Waits);
    CHECK(notice_of_chat(&n, Notice::None, false, 70, &again) == Notice::None);
    CHECK(notice_of_chat(&n, Notice::Waits, false, 80, &again) == Notice::None);
    CHECK(notice_of_chat(&n, Notice::Waits, false, 82, &again) == Notice::Waits); // the next question
}

TEST(notices_do_not_tell_what_is_seen) {
    NoticeOfChat n;
    f64 again = 0;
    CHECK(notice_of_chat(&n, Notice::Waits, true, 5, &again) == Notice::None && again == 0);
    CHECK(notice_of_chat(&n, Notice::Waits, false, 9, &again) == Notice::None && again == 0); // they saw it, and went elsewhere
    NoticeOfChat before;
    notice_begins(&before, Notice::Waits); // it waited already when Orbit was opened
    CHECK(notice_of_chat(&before, Notice::Waits, false, 9, &again) == Notice::None && again == 0);
}

TEST(notices_come_back_as_they_were_chosen) {
    char text[400];
    NoticeChoices c;
    CHECK(notices_write(c, text, sizeof(text)) == 0 && !text[0]); // as it comes, nothing is written
    c.of[static_cast<u32>(Notice::Waits)] = {true, false, false};
    c.of[static_cast<u32>(Notice::NewVersion)] = {};
    c.quiet_until = k_quiet_always;
    CHECK(notices_write(c, text, sizeof(text)) == Str(text).len);
    NoticeChoices back;
    Str rest = text;
    for (Str line; next_line(&rest, &line);) CHECK(notices_read(line, &back));
    CHECK(back.of[0].here && !back.of[0].windows && !back.of[0].sound);
    CHECK(back.of[1].here && back.of[1].windows && !back.of[1].sound); // untouched
    CHECK(!back.of[4].here && back.quiet_until == k_quiet_always);
    CHECK(!notices_read("lines wrapped", &back));
    CHECK(notices_read("notice nothing hws", &back) && notices_read("notice waits", &back) && notices_read("quiet soon", &back)); // of another version, or broken
    CHECK(back.of[0].here && back.quiet_until == k_quiet_always);
}
