#pragma once
// What time it is: that of the machine, or one that stands still, for a picture. And how it is said.

#include "celere/platform/os.h"

#include <ctime>

namespace orbit {
using namespace celere;

inline i64 g_still_time = 0;
inline i64 time_now() { return g_still_time ? g_still_time : static_cast<i64>(std::time(nullptr)); } // seconds since 1970

i32 date_of(i64 when); // 20261227, in the time zone of the machine
inline i32 today() { return date_of(time_now()); }

void day_name(i32 date, char (&out)[40]);  // "Oggi", "Ieri", "Giovedì", "18 dicembre"
void time_ago(i64 when, char (&out)[40]);  // "12 min", "3 h", then the day. Nothing for 0
void time_at(i64 when, char (&out)[40]);  // "10:12" of today, and then the day. Nothing for 0
void time_for(i64 since, char (&out)[40]); // how long it has been: "24 s", "12 min", "1 h 05"

} // namespace orbit
