#pragma once
// A new version of Orbit, as it is seen: the button in the title bar when there is one, what it brings, and when it is to be put in
// place. It never stops who works: it can wait for the chats to have finished.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

enum class UpdateState : u8 {
    Off,         // this copy is not an installed one
    Looking,
    Nothing,     // it is the last one
    Downloading,
    Ready,       // it is here, and looked at: it can be installed
    Failed,
};
struct UpdateNow {
    UpdateState state = UpdateState::Off;
    char version[24] = "", mine[24] = "";
    char notes[4000] = "";    // Markdown: a line of its list for each thing
    char why[200] = "";       // it has not succeeded
    u64 got = 0, all = 0;     // bytes
    i64 looked = 0;           // seconds since 1970: when it was last asked
};

enum class UpdateWhen : u8 { Unsaid, Resting, Closing }; // when the chats have finished; when Orbit is closed

// What would be stopped: chats at work, programs that run.
struct AtWork {
    u32 chats = 0, programs = 0;
    const char* program = ""; // the name of the last
};
void updating_frame(const AtWork& now); // every frame, after the rest: it is here that Orbit closes to come back new
bool updating_known(); // this copy is an installed one: there can be news of it
bool updating_ready(); // there is one to install: only then it matters who is at work
f32 updating_button_width();  // 0: there is nothing to say
void updating_button(const AtWork& now);
bool updating_page(const AtWork& now, bool* by_itself); // in the settings; true: `by_itself` is another
void updating_invent(const UpdateNow& now, UpdateWhen when = UpdateWhen::Unsaid);

} // namespace orbit
