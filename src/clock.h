#pragma once
// What time it is: that of the machine, or one that stands still, for a picture.

#include "celere/platform/os.h"

#include <ctime>

namespace orbit {
using namespace celere;

inline i64 g_still_time = 0;
inline i64 time_now() { return g_still_time ? g_still_time : static_cast<i64>(std::time(nullptr)); } // seconds since 1970
inline i32 today() { // 20261227
    const os::DateTime d = os::local_time(time_now());
    return d.year * 10000 + d.month * 100 + d.day;
}

} // namespace orbit
