#pragma once
// A chat to be read instead of its terminal: its conversation from the beginning, one question after the other, each on a row; and
// of the one that is open the stages and the answer (stages.h). It is read by a job, and again as it grows. Interface thread.

#include "celere/celere.h"
#include "celere/ui/reader.h"
#include "sent.h"
#include "stages.h"

#include <atomic>

namespace orbit {

struct TurnRow { // a question
    char asked[240] = ""; // on one line; empty: the conversation goes back further than what is known of it
    i64 began = 0;
    u32 files = 0, added = 0, removed = 0;
    bool stopped = false, failed = false;
};

struct Reading {
    Arena own;           // this
    char path[1200] = "";
    u32 grown = 0;       // what reading_update was told last
    JobHandle job;
    bool going = false, known = false, wanted = false;
    bool more = false;   // the job has got something
    bool another = false; // the job has found another conversation by the same name: from the beginning
    std::atomic<bool> stop = false; // the job ends as soon as it can: this goes
    u64 at = 0;          // the job's while it goes, with `story`
    Story story;
    Arena row_memory, open_memory;
    TurnRow* rows = nullptr;
    u32 row_count = 0;

    i32 open = -1;       // the question that is open; -1: none
    i32 made = -1;       // the one that what follows is of
    bool last = true;    // it is the last one, whichever that is
    bool turned = false; // another was opened, and is not read yet
    Str asked;           // whole
    i64 began = 0;
    bool stopped = false;
    Stages stages;
    u32 from = 0;        // of the stages, the first that is shown: of a long work the last ones
    i32 whole = -1;      // a stage whose words are all shown
    ui::Reader answer;
    u64 answer_is = 0;   // of which text

    Sent sent;           // what was sent from here, and is not in there yet

    char draft[16384] = ""; // what the user is writing
    f64 draft_kept_at = 0; // it has changed, and is kept for the next start at that time; 0: it is
    bool draft_grown = false; // something was put at its end: one goes on from there
    bool at_end = true;    // it follows what comes
    i32 bring = -1;        // the question that was opened stays where it was, once it is laid out...
    f32 bring_at = 0;      // ...this far from the top: logical pixels
    u32 bring_for = 0;     // frames
    f32 top = 0, height = 0; // of what scrolls, in the last frame: physical pixels
};

constexpr u32 k_stages_shown = 40; // at first

Reading* reading_make();
void reading_free(Reading* r);
// Every frame it is on the screen. `path`: none, it is as it is. `grown`: another number whenever the conversation has got something.
void reading_update(Reading* r, const char* path, u32 grown);
void reading_open(Reading* r, i32 which);      // that question; the one that is open: it closes
void reading_sends(Reading* r, Str words, bool at_work); // these have: shown so, at the end of the last question
void reading_said(Reading* r, bool at_work);   // the draft has gone: it is shown as sent, at the end of the last question
void reading_invent(Reading* r, Str lines);    // for a photograph

} // namespace orbit
