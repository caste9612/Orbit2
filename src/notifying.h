#pragma once
// What goes on, told to who is looking elsewhere: in Orbit, with a notice of Windows, with a sound. The rules are in notices.h, and what is
// told where is chosen in notices_page.h.

#include "chats.h"

namespace orbit {

struct NoticeTo { // one was pressed: what is to be shown
    enum What : u8 { Nothing, Chat, Run, Git, Version };
    What what = Nothing;
    u32 chat = 0;             // its place in Model::chats
    const char* folder = "";  // of the repository, for the other two
};
NoticeTo notifying_update(Model* m); // every frame, also of a window that is minimised
void notifying_git(const char* repository, Str why); // git has not succeeded. (In Orbit it is said there and then: it is the answer to who asked)

void notifying_invent(u32 chat); // for the pictures: what it is at now is news

} // namespace orbit
