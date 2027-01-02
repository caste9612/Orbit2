#pragma once
// What is worth telling to who is looking elsewhere, and how: in Orbit, with a notice of Windows, with a sound. Only what to say and
// when: no window here.

#include "celere/core/base.h"

namespace orbit {
using namespace celere;

enum class Notice : u8 { Waits, Done, RunFailed, GitFailed, NewVersion, Count, None = Count };
constexpr u32 k_notices = static_cast<u32>(Notice::Count);

struct NoticeWays {
    bool here = false, windows = false, sound = false;
};
struct NoticeChoices {
    NoticeWays of[k_notices] = {{true, true, true}, {true, true, false}, {true, true, false}, {true, false, false}, {true, false, false}};
    i64 quiet_until = 0; // seconds since 1970: nothing is told before. k_quiet_always: until it is taken away
};
constexpr i64 k_quiet_always = -1;

bool notices_quiet(const NoticeChoices& c, i64 now);
// `in_front`: Orbit has the keyboard. A notice of Windows is for who is elsewhere, one in Orbit for who is there.
NoticeWays notice_ways(const NoticeChoices& c, Notice what, bool in_front, i64 now);

// In the file of the session, one line each, and only those that are not as they come.
usize notices_write(const NoticeChoices& c, char* out, usize room);
bool notices_read(Str line, NoticeChoices* c); // false: the line is not one of these

} // namespace orbit
