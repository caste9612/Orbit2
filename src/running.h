#pragma once
// The play button of a repository, without its drawing: what it can start, what it has started, how each one went. One that is
// started again goes on in the place of its last time. Everything here is for the interface thread.

#include "celere/celere.h"
#include "celere/ui/terminal.h"
#include "files.h"
#include "runs.h"

namespace orbit {

constexpr u32 k_most_live = 4;
struct Run {
    RunEntry entry;
    term::Terminal* terminal = nullptr;
    ui::TerminalState view;
    i64 started = 0, lasted = 0; // seconds: since 1970, and how long it took
    bool ended = false;
    bool stopped = false; // by the user: it did not go badly
    i32 code = 0;
    const char* problem = nullptr; // why it did not start
    f64 end_at = 0;                // it was asked to stop, and if it has not by then it is ended
    f64 looked_at = 0;
    f64 interrupted_at = -100; // Ctrl+C was typed in it: if it ends now, that is why
    bool told = false;             // that it went badly, to who was elsewhere (notifying.h)
};
inline bool run_goes(const Run& r) { return r.terminal && !r.ended; }
inline bool run_failed(const Run& r) { return r.problem || (r.ended && !r.stopped && r.code != 0); }

struct RunWork; // what goes on in jobs
struct Runs {   // of one repository
    Arena arena;
    char folder[600] = "";
    RunList list, found;
    bool found_ready = false;
    RunEntry chosen; // the last one that was started; without a command: none was
    Run live[k_most_live];
    u32 count = 0, current = 0;
    bool shown = false;   // what they write, under the chats...
    f32 share = 0.4f;     // ...with this much of the height
    bool changed = false; // what is kept with the session
    RunWork* work = nullptr;
};
Runs* runs_open(const char* repository);
void runs_close(Runs* r); // every program ends
// Every frame. `told`: what has changed on the disk, for the repository in view; null for the others.
void runs_update(Runs* r, const FilesTold* told);
void runs_look(Runs* r); // what can be found in the repository: it is there a moment after
// The file, as the user has made it here. `runs_saved` says how it went, once: null, nothing to say; empty, well.
void runs_save(Runs* r, const RunList& list);
const char* runs_saved(Runs* r);

const RunEntry* run_first(const Runs& r); // what the button starts; null: there is nothing yet
i32 run_place(const Runs& r, const RunEntry& e); // among those that were started; -1
bool run_start(Runs* r, const RunEntry& e);      // or again. False: there are too many that go already
void run_stop(Runs* r, u32 which);
void run_leave(Runs* r, u32 which);
void runs_tidy(Runs* r); // those that have ended go: nobody looks at them any more
u32 runs_going(const Runs& r);
Str run_last_lines(const Run& run, u32 most, usize bytes, Arena* arena); // of what it has written
void runs_invent(Runs* r, const RunList& list, const RunList& found);
Run* run_invent(Runs* r, const RunEntry& e, Str screen, i64 since, i32 code); // `code` less than zero: it goes

} // namespace orbit
