#pragma once
// What is open in the first Orbit, to be taken here: its repositories, their chats and what is in its scratchpad. There nothing changes, and a
// chat that is still open there waits for that one to be closed (Chat::elsewhere).

#include "chats.h"
#include "first_orbit.h"

namespace orbit {

void from_orbit_init(const char* folder); // where it keeps its things; null: nowhere, as in a test that does not say it
bool from_orbit_there();                  // it was on this PC
void from_orbit_ask(const Model& m);      // the dialog opens; what there is, a job reads
i32 from_orbit_dialog(Model* m, f32 height); // every frame; `height` is that of the window. The first repository that was taken, or -1
void from_orbit_close();                  // before the program ends
void from_orbit_invent(const FirstOrbit& all, u32 open_there); // for a picture: so many of its chats are open there

} // namespace orbit
