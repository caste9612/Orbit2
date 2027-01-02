#pragma once
// What Claude Code writes on disk about its chats, as far as Orbit reads it. Plain computations on texts and
// names: nothing here opens a file.
//
// For every chat that is running there is <config>/sessions/<process id>.json, kept up to date by Claude Code: which
// conversation it holds and what it is doing. (Next to it there may be a .key file: it is not ours to read.)
// The conversation itself is <config>/projects/<folder>/<conversation>.jsonl.

#include "celere/core/base.h"

namespace orbit {
using namespace celere;

// What a chat of Claude Code leaves in the environment of the programs it starts. If Orbit was started by one, its own
// chats must not take themselves for a part of that one.
constexpr const char* k_not_of_a_chat = "CLAUDECODE=\nCLAUDE_CODE_CHILD_SESSION=\nCLAUDE_CODE_SESSION_ID=\nCLAUDE_PID=\nCLAUDE_EFFORT=\n"
                                         "CLAUDE_CODE_MESSAGING_SOCKET=\nCLAUDE_CODE_MESSAGING_TOKEN=\nCLAUDE_CODE_CHILD_NOTES_DIR=\n"
                                         "CLAUDE_CODE_SESSION_ATTENDED=\nCLAUDE_CODE_STARTER_READS_FOLDER_SETTINGS=\nCLAUDE_CODE_ENTRYPOINT=\n"
                                         "CLAUDE_CODE_EXECPATH=\nAI_AGENT=";

enum class Doing : u8 {
    Unknown, // nothing has been said yet
    Resting, // its turn is over
    Working,
    Asking,  // it is in the middle of a turn, and waits for an answer
};

struct ClaudeNote {
    char session[40] = ""; // the conversation: it changes when the user clears it or goes to another
    Doing doing = Doing::Unknown;
    char folder[600] = ""; // where it was started; empty: not known
    i64 started = 0;       // seconds since 1970; 0: not known
};
bool claude_note_read(Str json, ClaudeNote* out); // false: not such a file, or one half written
// Whether that note was written by the process that has its number now, and that began then (seconds since 1970; 0: not known). One
// that ends badly leaves its note, and the system gives the number to another: also to one that never ends.
bool note_is_of(const ClaudeNote& note, i64 began);

// The text of a name of the outermost object of a JSON text, as it is written there: without its quotes, its
// escapes left as they are. False: it is not there, or is not a text.
bool json_text(Str json, Str name, Str* value);

// The folder that the conversations of a repository are in: its path, with a dash for all that is not a letter of English or a
// digit. False: too long, and then Claude Code gives it a name of another kind.
bool claude_folder_name(Str repository, char* out, usize capacity);

// What a chat calls itself in the title of its terminal, without the sign that turns in front of it. Empty when it
// says only what program it is.
Str title_name(Str title);

bool is_session_id(Str text); // 8-4-4-4-12 hexadecimal digits: what may go in a command line

} // namespace orbit
