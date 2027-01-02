#pragma once
#include "celere/celere.h"

namespace orbit {
using namespace celere;

// git in a folder, without a window; what it writes wakes the application (os::command_lines). Null: it did not start.
// One that has not answered is asked again so many times, and each time it waits twice as long.
constexpr u32 k_git_tries = 4;
// How long it waits before the next, when it has failed so many times already; and it is one more.
inline f64 git_wait_after(u32* failed) {
    f64 wait = 0.3;
    for (u32 i = 0; i < *failed; ++i) wait *= 2;
    ++*failed;
    return wait;
}
bool git_is_around(Str folder); // it is in a repository, or is one, as far as the disk says: without asking git

os::Command* git_start(const char* folder, const char* arguments);

} // namespace orbit
