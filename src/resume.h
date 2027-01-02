#pragma once
// The conversations of the past of a repository, to go on with one of them: a list with a search, over the window.

#include "chats.h"

namespace orbit {

void resume_ask(const Model& m, u32 repo);  // it opens; the list is read by a job
// Every frame; `height` is that of the window, in logical pixels. True: that one was chosen.
Str resume_of(); // the folder of the repository it was asked in
bool resume_dialog(const Model& m, f32 height, PastChat* out);
void resume_close();                        // before the program ends
void resume_invent(const PastChat* chats, u32 count); // for a picture

} // namespace orbit
