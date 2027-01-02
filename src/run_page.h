#pragma once
// The play button of a repository, as it is seen: the button in the title bar with what it can start, what the programs write
// under the chats, and the dialog in which the commands are written.

#include "chats.h"

namespace orbit {

f32 run_button_width(const Repo& r, bool named); // logical pixels, at its widest
void run_button(Model* m, Repo* r, bool named);
void run_go(Repo* r); // as a press on it: it starts, or it stops

struct RunPage {
    Str give; // what one that went badly has written, for the chat. To the end of the frame
    ui::TerminalSignal terminal;
};
// What they write, where one is in view: its place is made by the caller. `chat`: who can be told; empty: nobody.
RunPage run_page(Repo* r, const ui::TerminalDesc& look, Str chat);

void run_ask(); // opens the dialog
void run_dialog(Model* m, f32 height); // it stays of the repository it was opened in, also if one goes to another meanwhile

} // namespace orbit
