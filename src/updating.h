#pragma once
// A new version of Orbit, as it is seen: the button in the title bar when there is one, what it brings, and when it is to be put in
// place. It never stops who works: it can wait for the chats to have finished. It is the framework that finds it, downloads it and makes
// sure of who made it (celere/app/updates.h).

#include "celere/app/updates.h"
#include "celere/celere.h"

namespace orbit {
using namespace celere;

enum class UpdateWhen : u8 { Unsaid, Resting, Closing }; // when the chats have finished; when Orbit is closed

// What would be stopped: chats at work, programs that run.
struct AtWork {
    u32 chats = 0, programs = 0;
    const char* program = ""; // the name of the last
};
void updating_start(bool by_itself);     // in init. Otherwise it looks only when it is told to
void updating_frame(const AtWork& now);  // every frame, after the rest: it is here that Orbit closes to come back new
bool updating_known(); // this copy is an installed one: there can be news of it
bool updating_ready(); // there is one to install: only then it matters who is at work
f32 updating_button_width();  // 0: there is nothing to say
void updating_button(const AtWork& now);
bool updating_page(const AtWork& now, bool* by_itself); // in the settings. True: another choice
void updating_invent(const app::Updates& now, const char* mine, UpdateWhen when = UpdateWhen::Unsaid); // for the pictures; the texts are not copied

} // namespace orbit
