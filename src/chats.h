#pragma once
// The repositories that are open and the chats in each: programs in terminals of their own, and what Claude Code
// says of them. No interface here; everything is for the interface thread.

#include "celere/celere.h"
#include "celere/ui/terminal.h"
#include "claude_files.h"
#include "session.h"

namespace orbit {

constexpr u32 k_most_chats = 48; // in all: each has a file watched, and the system has room for 64

struct Chat {
    bool used = false;
    bool claude = true; // false: a shell
    char session[40] = "";
    char name[128] = "";
    term::Terminal* terminal = nullptr; // null: asleep, as it was left the last time
    ui::TerminalState view;
    const char* problem = nullptr; // why it did not start
    bool ended = false;
    i32 exit_code = 0;

    Doing doing = Doing::Unknown;
    bool unseen = false; // its turn ended, and nobody has looked at it since

    // The file Claude Code keeps about it, read by a job each time it changes.
    char file[800] = "";
    u32 watch = 0;
    JobHandle reading;
    bool read_asked = false, read_going = false;
    bool read_ok = false;
    ClaudeNote read;
};

struct Repo {
    char folder[600] = "";
    char name[96] = "";
    u32 chats[k_most_in_repo] = {}; // places in Model::chats
    u32 count = 0;
    u32 current = 0;     // the one the keyboard was in last
    bool one = false;    // only the current one is shown, as large as the window
};

struct Model {
    Chat chats[k_most_chats];
    Repo repos[k_most_repos];
    u32 count = 0;   // repositories
    u32 current = 0;
    char claude[600] = "claude"; // the program a chat is, with the arguments it always has
    char config[600] = "";       // the folder of Claude Code: its own variable, or .claude in that of the user
    char saved_in[700] = "";     // the file the session is kept in; empty: nowhere
    bool starts_programs = true; // false: nobody is at the window, and no program is started for nobody
    bool changed = false;        // the session is not as it was written last
};

void model_init(Model* m, const char* saved_in);  // and what was open the last time, asleep
void model_update(Model* m);                      // at the start of every frame
void model_save_now(Model* m);                    // before the program ends: it waits for the file
void model_close(Model* m);                       // every program ends

i32 repo_open(Model* m, Str folder);              // its place, also if it was open already; -1: no room, or no such folder
void repo_close(Model* m, u32 repo);
bool chat_open(Model* m, u32 repo, bool claude);  // false: there is no room for another
void chat_wake(Model* m, u32 repo, u32 place);    // starts one that is asleep or has ended, where it had come to
void chat_close(Model* m, u32 repo, u32 place);

inline Chat& chat_at(Model* m, u32 repo, u32 place) { return m->chats[m->repos[repo].chats[place]]; }
inline bool chat_works(const Chat& c) { return c.terminal && !c.ended && c.doing == Doing::Working; }
inline bool chat_waits(const Chat& c) { return c.terminal && !c.ended && (c.doing == Doing::Asking || c.unseen); } // for the user

} // namespace orbit
