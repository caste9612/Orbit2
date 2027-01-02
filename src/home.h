#pragma once
// Every chat of every repository in a list: first those that wait for the user, then those that work, then those that have finished.

#include "chats.h"

namespace orbit {

struct HomeSignal {
    i32 repo = -1, place = -1; // the chat to go to...
    bool go_on = false;        // ...or, from here, to take up again where it was cut: chat_go_on
};
HomeSignal home(Model* m, f32 width);
Str chat_line(const Repo& r, const Chat& chat); // what it asks, what it is at, or where it has come to

} // namespace orbit
