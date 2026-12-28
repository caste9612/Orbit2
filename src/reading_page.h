#pragma once
// The chat as it is read (reading.h), in the place of its terminal.

#include "chats.h"
#include "reading.h"

namespace orbit {

constexpr usize k_most_note = 32768; // letters that go in the notes at once

struct ReadingSignal {
    Str link;              // clicked in the answer
    Str file;              // or one of those it has changed: its path, whole
    Str note;              // words of it one wants in the notes, to say them again or to say something of them
    bool send = false;     // Reading::draft is to go to the chat
    bool terminal = false; // what there is to answer is answered there
    bool heard = false;    // the question needs no answer
    bool wake = false;
    bool typing = false;   // the keyboard is in the field
    bool pastes = false;   // Ctrl+V in it: what is in the clipboard may not be a text
    bool took_paste = false; // and the field had room for the text
};

// `width`, `height`: the room, in logical pixels. `take_focus`: the keyboard goes to the field.
ReadingSignal reading_page(Reading* r, const Chat& chat, const Repo& repo, const Lettering& text, f32 width, f32 height, bool take_focus);

} // namespace orbit
