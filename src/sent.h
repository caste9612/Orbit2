#pragma once
// What the user has sent from the page of a chat, until the conversation has it: Claude Code writes it in its file a little later,
// or only when it gets to it, if it was at work. Until then it is shown from here: sent, and not lost. No interface, no files.

#include "story.h"

namespace orbit {

enum class SentState : u8 {
    Going, // it is on its way
    Queue, // Claude was at work: it hears it as soon as it can
    Quiet, // nothing has come of it: a command that answers in the terminal, or something there that waits
};

struct SentItem {
    char words[1600] = ""; // the beginning of them, if they are many
    f64 at = 0;            // when, or since when Claude is at rest
    SentState state = SentState::Going;
};

constexpr u32 k_most_sent = 6;

struct Sent {
    SentItem items[k_most_sent]; // the first one was sent first
    u32 count = 0;
    u32 turns = 0, steps = 0;    // of the story: what comes after these has not been looked at
};

void sent_add(Sent* s, Str words, bool at_work, f64 now); // those that are Quiet go: one has gone on
void sent_look(Sent* s, const Story& story);              // what has come since the last time takes its own away from here
// Every frame. The seconds after which it is to be called again; 0: when something happens.
f64 sent_wait(Sent* s, bool at_work, f64 now);
void sent_forget(Sent* s, u32 which);
void sent_over(Sent* s); // all of them: another conversation begins

} // namespace orbit
