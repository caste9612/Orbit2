#pragma once
// How the cursor of a text is drawn: some ways that are ready, and the user's own. No window here.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

enum class CursorShape : u8 { Thin, Line, Thick, Block, Hollow, Under, Count };
enum class CursorColor : u8 { Repo, Amber, Text, Mix, Count }; // `Repo`: that of the repository one is in
enum class CursorBlink : u8 { None, Hard, Smooth, Grow, Count };
enum class CursorTrail : u8 { None, Arc, Comet, Elastic, Blaze, Count }; // in the jumps
enum class CursorLength : u8 { Short, Medium, Long, Count };             // of the trail

struct CursorMoves { // what is ready is one of these: the shape and the colour stay as they are
    CursorBlink blink = CursorBlink::Smooth;
    CursorTrail trail = CursorTrail::Arc;
    CursorLength length = CursorLength::Short;
    bool glides = true;
    bool glows = true;
    bool warm = true; // the letters just written
    bool satellite = false;
    bool swells = false; // the faster one writes
};
bool operator==(const CursorMoves& a, const CursorMoves& b);

struct ReadyCursor {
    const char* name;
    const char* does;
    CursorMoves moves;
};
constexpr u32 k_ready_cursors = 9;
extern const ReadyCursor k_cursors[k_ready_cursors]; // the first is how it comes: chosen by the user on board 51

struct CursorChoice {
    CursorShape shape = CursorShape::Line;
    CursorColor color = CursorColor::Repo;
    CursorMoves moves;
    bool has_own = false; // something that is not ready was made once: it is kept, also while another is in use
    CursorMoves own;
};
bool operator==(const CursorChoice& a, const CursorChoice& b);
i32 cursor_ready(const CursorMoves& moves); // which of them it is; -1: the user's own
void cursor_changed(CursorChoice* c);       // after something of its moves was changed by hand: they are kept, if they are not ready

usize cursor_write(const CursorChoice& c, char* out, usize room); // nothing for one that is as it comes
bool cursor_read(Str line, CursorChoice* c);                      // false: the line is not one of these

} // namespace orbit
