#pragma once
// The repositories that are open and the chats in each: programs in terminals of their own, and what Claude Code
// says of them. No interface here; everything is for the interface thread.

#include "celere/celere.h"
#include "celere/ui/terminal.h"
#include "claude_files.h"
#include "files.h"
#include "session.h"
#include "sheets.h"
#include "talk.h"

namespace orbit {

constexpr u32 k_most_chats = 48; // in all: each has a file watched, those in view two, and there is room for 64
constexpr u32 k_colors = 8;      // that a repository may be known by: repo_color in signs.h

struct Conversation; // the file of a chat in view, read as it grows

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
    Conversation* conversation = nullptr;
};

struct Repo {
    char folder[600] = "";
    char name[96] = "";
    u32 chats[k_most_in_repo] = {}; // places in Model::chats
    u32 count = 0;
    u32 current = 0;     // the one the keyboard was in last
    bool one = false;    // only the current one is shown, as large as the window
    u32 color = 0;       // which of k_colors
    f32 wide[k_most_in_repo] = {}; // how the window is shared among the columns, and a column among its chats; 0: as it comes
    f32 tall[k_most_in_repo] = {};
    Files* files = nullptr; // from the first time it is looked at
    Sheets* sheets = nullptr; // the notes and the files that are open, from the first time they are asked for
    bool beside = false;      // they are shown, beside the chats...
    f32 share = 0.5f;         // ...with this much of the room
};

struct Model {
    Chat chats[k_most_chats];
    Repo repos[k_most_repos];
    u32 count = 0;   // repositories
    u32 current = 0;
    char claude[600] = "claude"; // the program a chat is, with the arguments it always has
    char config[600] = "";       // the folder of Claude Code: its own variable, or .claude in that of the user
    char saved_in[700] = "";     // the file the session is kept in; empty: nowhere
    char notes_in[700] = "";     // the folder of the notes; empty: nowhere
    f32 explorer = 258;          // logical pixels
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
const Talk* chat_talk(const Chat& chat); // what it was asked last, and the files it has written since; null: not known
void chat_talk_invent(Chat* chat, Str lines); // for a picture
Sheets* repo_sheets(Model* m, Repo* r);  // made, if they were not there
void repo_show_file(Model* m, Repo* r, Str path, i32 line, bool stays); // beside the chats: sheet_open
void repo_sizes_forget(Repo* r);         // shared as they come

inline Chat& chat_at(Model* m, u32 repo, u32 place) { return m->chats[m->repos[repo].chats[place]]; }
inline bool chat_works(const Chat& c) { return c.terminal && !c.ended && c.doing == Doing::Working; }
inline bool chat_waits(const Chat& c) { return c.terminal && !c.ended && (c.doing == Doing::Asking || c.unseen); } // for the user

} // namespace orbit
