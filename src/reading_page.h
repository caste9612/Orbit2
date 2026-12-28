#pragma once
// The chat as it is read (reading.h), in the place of its terminal.

#include "chats.h"
#include "reading.h"

namespace orbit {

struct ReadingSignal {
    Str link;              // clicked in the answer
    Str file;              // or one of those it has changed: its path, whole
    bool send = false;     // Reading::draft is to go to the chat
    bool terminal = false; // what there is to answer is answered there
    bool heard = false;    // the question needs no answer
    bool wake = false;
    bool typing = false;   // the keyboard is in the field
};

// `width`: the room, in logical pixels. `take_focus`: the keyboard goes to the field.
ReadingSignal reading_page(Reading* r, const Chat& chat, const Repo& repo, const Lettering& text, f32 width, bool take_focus);

} // namespace orbit
