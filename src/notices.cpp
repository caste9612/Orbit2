#include "notices.h"

#include "celere/core/text.h"

namespace orbit {
namespace {

constexpr const char* k_words[k_notices] = {"waits", "done", "run-failed", "git-failed", "new-version"};

bool same(const NoticeWays& a, const NoticeWays& b) { return a.here == b.here && a.windows == b.windows && a.sound == b.sound; }

} // namespace

bool notices_quiet(const NoticeChoices& c, i64 now) { return c.quiet_until == k_quiet_always || now < c.quiet_until; }

NoticeWays notice_ways(const NoticeChoices& c, Notice what, bool in_front, i64 now) {
    if (what >= Notice::Count || notices_quiet(c, now)) return {};
    NoticeWays ways = c.of[static_cast<u32>(what)];
    ways.here = ways.here && in_front;
    ways.windows = ways.windows && !in_front;
    return ways;
}

Notice notice_of_chat(NoticeOfChat* n, Notice is, bool seen, f64 now, f64* again_in) {
    *again_in = 0;
    if (is != n->is) {
        n->is = is;
        n->since = now;
        if (is == Notice::None) n->told = Notice::None; // from here it is news again
    }
    if (is == Notice::None || n->told == is) return Notice::None;
    if (seen) { // it needs no telling, nor later when they look away
        n->told = is;
        return Notice::None;
    }
    if (const f64 left = n->since + k_notice_settles - now; left > 0) {
        *again_in = left;
        return Notice::None;
    }
    n->told = is;
    return is;
}

void notice_begins(NoticeOfChat* n, Notice is) {
    n->is = n->told = is;
    n->since = 0;
}

usize notices_write(const NoticeChoices& c, char* out, usize room) {
    const NoticeChoices as_it_comes;
    usize at = 0;
    if (room) out[0] = 0;
    for (u32 i = 0; i < k_notices; ++i) {
        const NoticeWays& w = c.of[i];
        if (same(w, as_it_comes.of[i])) continue;
        at += format(out + at, room - at, "notice %s %s%s%s\n", k_words[i], w.here ? "h" : "-", w.windows ? "w" : "-", w.sound ? "s" : "-");
    }
    if (c.quiet_until) at += format(out + at, room - at, "quiet %lld\n", static_cast<long long>(c.quiet_until));
    return at;
}

bool notices_read(Str line, NoticeChoices* c) {
    if (str_begins(line, "quiet ")) {
        const Str until = str_trim(str_part(line, 6));
        if (str_eq(until, "-1")) {
            c->quiet_until = k_quiet_always;
            return true;
        }
        i64 value = 0;
        for (usize i = 0; i < until.len; ++i) {
            if (until.ptr[i] < '0' || until.ptr[i] > '9' || i > 15) return true; // not a time: as if it were not there
            value = value * 10 + (until.ptr[i] - '0');
        }
        c->quiet_until = value;
        return true;
    }
    if (!str_begins(line, "notice ")) return false;
    line = str_part(line, 7);
    for (u32 i = 0; i < k_notices; ++i) {
        const Str word = k_words[i];
        if (!str_begins(line, word) || line.len != word.len + 4 || line.ptr[word.len] != ' ') continue;
        const char* const w = line.ptr + word.len + 1;
        c->of[i] = {w[0] == 'h', w[1] == 'w', w[2] == 's'};
        break;
    }
    return true;
}

} // namespace orbit
