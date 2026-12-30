#pragma once
// What the programs in a terminal say of themselves (celere/term/status.h), brought down to the one thing Orbit shows of a chat: that
// somebody wants the user comes first, then that something has failed, that it works, that it is done. Plain computations.

#include "talk.h"

#include "celere/term/status.h"

namespace orbit {

enum class Tells : u8 { Nothing, Resting, Done, Failed, Works, Waits };

struct Telling {
    Tells is = Tells::Nothing;
    bool news = false;   // it is done, or has failed, and nobody has looked since
    char words[400] = ""; // what it wants, or what it has come to
    Running at;          // what it is at, for who works; empty: it says nothing of it...
    i32 progress = -1;   // ...and how far it is, out of 100; -1: it does not say
    u32 others = 0;      // more that work
    i64 when = 0;        // it is so since then
    u64 number = 0;      // of who is told here
    u64 ended = 0, looked = 0; // the last that is done or has failed: of all there were, and of those that were there when the user looked
    u64 last = 0, gone = 0;    // the last of all; and when a program ended: who worked or waited until then does no longer
};
// `seen`: the user has looked since the last time.
void telling_read(Telling* t, term::ProgramStatuses now, bool seen, i64 time);
// The program has ended. Not every shell says it at its prompt, and one that has fallen would work for ever. (Then it is read again.)
inline void telling_program_ended(Telling* t) { t->gone = t->last; }

} // namespace orbit