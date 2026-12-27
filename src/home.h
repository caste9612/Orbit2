#pragma once
// Every chat of every repository in a list: first those that wait for the user, then those that work, then those that have finished.

#include "chats.h"

namespace orbit {

struct HomeSignal {
    i32 repo = -1, place = -1; // the chat to go to
};
HomeSignal home(Model* m, f32 width);

} // namespace orbit
