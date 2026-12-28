#pragma once
// The branches of a repository all together, from left to right in time: in the middle the one that is being worked on, the
// others above it and below. A click on one says what can be done with it.

#include "chats.h"

namespace orbit {

struct MapWork { // of a chat, at the end of the line in the middle: not committed yet
    Str name;
    bool works = false;
};

void map_page(Model* m, Repo* r, const Graph& graph, const MapWork* works, u32 work_count, f32 width);
void branch_menu(Model* m, Repo* r, const Branch& b); // the rows of the menu of a branch
void map_page_close();                                // before the program ends

} // namespace orbit
