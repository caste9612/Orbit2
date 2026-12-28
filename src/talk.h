#pragma once
// What a conversation of Claude Code says of its last turn: what the user asked, the files it has written since, what it has
// come to and whether it ends with a question. The conversation is a file with an object of JSON on each line, and lines are
// added while it goes on. Nothing here opens it.

#include "trial.h"

#include "celere/core/base.h"

namespace orbit {
using namespace celere;

constexpr u32 k_most_touched = 24;
constexpr u32 k_most_options = 4;
constexpr u32 k_most_running = 8;

struct Touched {
    char path[520] = ""; // as Claude Code writes it: whole, with the separators of Windows
    char call[72] = "";  // the request to write it, for as long as it has no answer
    bool writing() const { return call[0] != 0; }
};

// Something it has set going and that has not ended: a command, an agent it has sent to work.
struct Running {
    char call[72] = "";  // the request
    char task[24] = "";  // the name it goes by, when it goes on by itself: while the chat does something else, and after its turn
    char what[160] = ""; // what for, as Claude says it itself where it does; else the command
    i64 since = 0;
};

// Whether what it has done works, as far as it has tried: how the last test ended, and the last build.
struct Trial {
    Outcome how = Outcome::Unknown;
    char name[64] = ""; // of the command
    i64 began = 0, ended = 0;
};
struct Trying { // one that has not ended yet
    char call[72] = "";
    char task[24] = ""; // as of what is running
    TrialCommand command;
    i64 since = 0;
};
constexpr u32 k_most_trying = 4;
struct Trials {
    Trial test, build;
    Trying trying[k_most_trying];
    u32 trying_count = 0;
    i64 wrote = 0; // when it last wrote a file that has something to do with it
};
enum class Works : u8 { Unsaid, Yes, Again, No }; // Again: it has written something since
Works trials_say(const Trials& trials, const Trial** last = nullptr); // `last`: the one that says so

struct Talk {
    char asked[600] = ""; // on one line; cut, if it is long
    Touched files[k_most_touched]; // the last one first
    u32 count = 0;
    u32 others = 0; // more, that there was no room for
    bool before = false; // they are of what it was asked before: it has touched nothing yet since
    i64 since = 0;  // when that was asked of which they came
    i64 began = 0;  // when it was asked, in seconds since 1970

    char said[400] = "";     // the first words of what it said last, without the signs of Markdown
    char question[400] = ""; // what its last words ask; or what it asks with a choice, and then `chooses`
    char options[k_most_options][80] = {};
    u32 option_count = 0;
    bool chooses = false;    // the choice is open in the terminal, and it is there that one answers
    char wants[200] = "";    // what it set out to do last, in its own words, for as long as it is not done
    char recap[600] = "";    // where it has come to: Claude Code writes it by itself when the user has been away for a while
    bool ended = false;      // it has said all it had to say
    bool stopped = false;    // by the user, half way
    bool failed = false;     // by an error: `said` is what it was
    i64 when = 0;            // of the last thing in here, in seconds since 1970
    char call[72] = "";      // of `wants`, or of the choice
    Running running[k_most_running]; // in the order they began
    u32 running_count = 0;
    Trials trials; // of the whole conversation, and not only of the last turn
};

void talk_line(Talk* talk, Str line); // one line of the conversation, in their order
// One line of the conversation of an agent that this one has sent to work: of that only the files count and what it has tried, and
// only since this one was asked.
void helper_line(Talk* talk, Str line);

// A conversation of the past, by what its last lines say: how it is called, and what it was asked last.
struct PastChat {
    char session[40] = "";
    char title[128] = "";
    char asked[240] = "";
    i64 when = 0;
    bool named = false; // the title is the user's own
    bool elsewhere = false; // a program that is running has it open
};
void past_line(PastChat* chat, Str line); // one of its lines, in their order

// The parts of it, for the tests. Both are pieces of the text; empty: there is none.
Str first_words(Str text);      // its first sentence, or two if the first is very short; no titles, no tables, no code
Str closing_question(Str text); // the question a text ends with, if what comes after it is not much

i64 unix_time(Str text); // "2026-12-27T10:08:25.033Z"; 0: it is not one

} // namespace orbit
