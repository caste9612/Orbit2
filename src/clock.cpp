#include "clock.h"

#include "days.h"

namespace orbit {

i32 date_of(i64 when) {
    const os::DateTime d = os::local_time(when);
    return d.year * 10000 + d.month * 100 + d.day;
}

void day_name(i32 date, char (&out)[40]) {
    constexpr const char* k_days[] = {"Marted\xC3\xAC", "Mercoled\xC3\xAC", "Gioved\xC3\xAC", "Venerd\xC3\xAC", "Sabato", "Domenica", "Luned\xC3\xAC"}; // the 1st of January 2030 is a Tuesday
    constexpr const char* k_months[] = {"gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno", "luglio", "agosto", "settembre", "ottobre", "novembre", "dicembre"};
    const i32 ago = days_between(date, today());
    if (ago == 0) format(out, sizeof(out), "Oggi");
    else if (ago == 1) format(out, sizeof(out), "Ieri");
    else if (ago > 1 && ago < 7) format(out, sizeof(out), "%s", k_days[((days_between(20300101, date) % 7) + 7) % 7]);
    else format(out, sizeof(out), "%d %s", date % 100, k_months[clamp(date / 100 % 100, 1, 12) - 1]);
}

void time_ago(i64 when, char (&out)[40]) {
    out[0] = 0;
    if (!when) return;
    const i64 minutes = max_of<i64>(time_now() - when, 0) / 60;
    if (!minutes) format(out, sizeof(out), "adesso");
    else if (minutes < 60) format(out, sizeof(out), "%d min", static_cast<i32>(minutes));
    else if (minutes < 60 * 12 || date_of(when) == today()) format(out, sizeof(out), "%d h", static_cast<i32>(minutes / 60));
    else day_name(date_of(when), out);
}

} // namespace orbit
