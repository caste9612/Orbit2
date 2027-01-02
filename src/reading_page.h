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
    bool stop = false;     // Claude is to leave what it is doing, as with Esc in its terminal
    bool terminal = false; // what there is to answer is answered there
    bool heard = false;    // the question needs no answer; or, stopped half way, it need not go on
    bool go_on = false;    // it is to: chat_go_on
    bool wake = false;
    bool typing = false;   // the keyboard is in the field
    bool pastes = false;   // Ctrl+V in it: what is in the clipboard may not be a text
    bool written = false;  // what is in the field has changed
    bool full = false;     // there was no room for what was written or pasted there
};

// `width`, `height`: the room, in logical pixels. `take_focus`: the keyboard goes to the field.
ReadingSignal reading_page(Reading* r, const Chat& chat, const Repo& repo, const Lettering& text, f32 width, f32 height, bool take_focus);

} // namespace orbit
