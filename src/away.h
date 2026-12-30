#pragma once
// The chats that are in a window of their own: whole, or reduced to one row that says what the chat is doing. To close one puts the chat back in
// its place, and never stops it. Which ones they are is in the model (Away); here are their windows, that follow it.

#include "chats.h"

namespace orbit {

// Every frame of the first window. `page` declares a whole one, in the frame of its window: `width` and `height` in logical pixels.
void away_update(Model* m, void (*page)(u32 repo, u32 place, f32 width, f32 height));
void away_front(u32 chat);     // its window, whole, in front and with the keyboard
bool away_has_keyboard();      // the user is in one of them
app::WindowId away_window(u32 chat); // where it is, whole; the first one otherwise
struct Over {
    i32 chat = -1; // -1: none
    f32 x = 0, y = 0; // where, as ui::Input has the mouse
    bool dropped = false; // it has just been let go there
};
Over away_over(); // the window of a chat that is held over the first one. To be asked in the frame of that
bool away_opens_at_pointer(Model* m, u32 repo, u32 place); // it was dragged out of the window. False: there are too many already

constexpr f32 k_away_row_width = 330, k_away_row_height = 58;

} // namespace orbit
