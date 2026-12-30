#include "cursors.h"

#include "celere/core/text.h"

namespace orbit {
namespace {

constexpr const char* k_shapes[] = {"thin", "line", "thick", "block", "hollow", "under"}; // in the session: they never change
constexpr const char* k_colors[] = {"repo", "amber", "text", "mix"};
constexpr const char* k_blinks[] = {"still", "blink", "fade", "grow"};
constexpr const char* k_trails[] = {"no-trail", "arc", "comet", "elastic", "blaze"};
constexpr const char* k_lengths[] = {"short", "medium", "long"};
constexpr const char* k_also[] = {"glides", "glows", "warm", "satellite", "swells"};
static_assert(CELERE_ARRAY_COUNT(k_shapes) == static_cast<u32>(CursorShape::Count) && CELERE_ARRAY_COUNT(k_colors) == static_cast<u32>(CursorColor::Count));
static_assert(CELERE_ARRAY_COUNT(k_blinks) == static_cast<u32>(CursorBlink::Count) && CELERE_ARRAY_COUNT(k_trails) == static_cast<u32>(CursorTrail::Count));
static_assert(CELERE_ARRAY_COUNT(k_lengths) == static_cast<u32>(CursorLength::Count));

template<class T, usize N> bool one_of(Str word, const char* const (&words)[N], T* out) {
    for (usize i = 0; i < N; ++i)
        if (str_eq(word, words[i])) {
            *out = static_cast<T>(i);
            return true;
        }
    return false;
}

usize write_moves(const CursorMoves& m, char* out, usize room) {
    const bool also[] = {m.glides, m.glows, m.warm, m.satellite, m.swells};
    usize at = format(out, room, " %s %s %s", k_blinks[static_cast<u32>(m.blink)], k_trails[static_cast<u32>(m.trail)], k_lengths[static_cast<u32>(m.length)]);
    for (u32 i = 0; i < CELERE_ARRAY_COUNT(also); ++i)
        if (also[i]) at += format(out + at, room - at, " %s", k_also[i]);
    return at + format(out + at, room - at, "\n");
}

bool move_word(Str word, CursorMoves* m) {
    bool* const also[] = {&m->glides, &m->glows, &m->warm, &m->satellite, &m->swells};
    for (u32 i = 0; i < CELERE_ARRAY_COUNT(also); ++i)
        if (str_eq(word, k_also[i])) {
            *also[i] = true;
            return true;
        }
    return one_of(word, k_blinks, &m->blink) || one_of(word, k_trails, &m->trail) || one_of(word, k_lengths, &m->length);
}

using enum CursorBlink;
constexpr CursorTrail k_no_trail = CursorTrail::None;

} // namespace

const ReadyCursor k_cursors[k_ready_cursors] = {
    {"Orbit", "Un arco nei salti, le lettere appena scritte sono calde", {}},
    {"Smooth", "Scivola e sfuma", {Smooth, k_no_trail, CursorLength::Medium, true, false, false, false, false}},
    {"Classic", "Secco, come sempre", {Hard, k_no_trail, CursorLength::Medium, false, false, false, false, false}},
    {"Comet", "Lascia una scia nei salti", {Smooth, CursorTrail::Comet, CursorLength::Medium, true, false, false, false, false}},
    {"Elastic", "Si allunga e si riprende", {Smooth, CursorTrail::Elastic, CursorLength::Medium, false, false, false, false, false}},
    {"Blaze", "Una fiammata", {Smooth, CursorTrail::Blaze, CursorLength::Medium, true, true, false, false, false}},
    {"Ink", "Le lettere appena scritte sono calde, poi si raffreddano", {Smooth, k_no_trail, CursorLength::Medium, true, false, true, false, false}},
    {"Moon", "Quando ti fermi, un satellite gli gira intorno", {None, CursorTrail::Arc, CursorLength::Medium, true, false, false, true, false}},
    {"Pulse", "Pi\xC3\xB9 scrivi veloce, pi\xC3\xB9 si accende", {None, CursorTrail::Comet, CursorLength::Medium, true, false, false, false, true}},
};

bool operator==(const CursorMoves& a, const CursorMoves& b) {
    return a.blink == b.blink && a.trail == b.trail && a.length == b.length && a.glides == b.glides && a.glows == b.glows && a.warm == b.warm && a.satellite == b.satellite && a.swells == b.swells;
}
bool operator==(const CursorChoice& a, const CursorChoice& b) { return a.shape == b.shape && a.color == b.color && a.moves == b.moves && a.has_own == b.has_own && (!a.has_own || a.own == b.own); }

i32 cursor_ready(const CursorMoves& moves) {
    for (u32 i = 0; i < k_ready_cursors; ++i)
        if (k_cursors[i].moves == moves) return static_cast<i32>(i);
    return -1;
}

void cursor_changed(CursorChoice* c) {
    if (cursor_ready(c->moves) >= 0) return;
    c->own = c->moves;
    c->has_own = true;
}

usize cursor_write(const CursorChoice& c, char* out, usize room) {
    if (c == CursorChoice{}) return 0;
    usize at = format(out, room, "cursor %s %s", k_shapes[static_cast<u32>(c.shape)], k_colors[static_cast<u32>(c.color)]);
    at += write_moves(c.moves, out + at, room - at);
    if (c.has_own) {
        at += format(out + at, room - at, "own-cursor");
        at += write_moves(c.own, out + at, room - at);
    }
    return at;
}

bool cursor_read(Str line, CursorChoice* c) {
    const bool own = str_begins(line, "own-cursor ");
    if (!own && !str_begins(line, "cursor ")) return false;
    CursorMoves m;
    m.glides = m.glows = m.warm = false; // what is not said is not so
    while (line.len) { // (its own name is none of the words)
        usize end = 0;
        while (end < line.len && line.ptr[end] != ' ') ++end;
        const Str word(line.ptr, end);
        if (!move_word(word, &m) && !own && !one_of(word, k_shapes, &c->shape)) one_of(word, k_colors, &c->color);
        line = str_trim(str_part(line, end));
    }
    (own ? c->own : c->moves) = m;
    c->has_own = c->has_own || own;
    return true;
}

} // namespace orbit
