#pragma once
// The repositories that are open and the chats in each: programs in terminals of their own, and what Claude Code
// says of them. No interface here; everything is for the interface thread.

#include "celere/celere.h"
#include "celere/ui/terminal.h"
#include "claude_files.h"
#include "files.h"
#include "past.h"
#include "running.h"
#include "session.h"
#include "sheets.h"
#include "talk.h"
#include "telling.h"

namespace orbit {

constexpr u32 k_most_chats = 48; // in all: each has a file watched, and there is room for 64; what is left is for the conversations
constexpr u32 k_colors = ui::k_group_colors; // that a repository may be known by

struct Conversation; // the file of a chat, read as it grows
struct Reading;      // the chat as it is read, instead of its terminal: reading.h

struct Chat {
    bool used = false;
    bool claude = true; // false: a shell
    bool by_hand = false; // the user has started it in a shell: that is there again when it ends
    u32 process = 0;      // what a shell runs
    bool talked = false; // something was said in it: there is a conversation to go back to...
    bool lost = false;   // ...and it is not there any more: `problem` says so, and the user chooses
    u32 elsewhere = 0;   // the process of another Claude Code that is in it (`problem`): here it does not start until that has ended
    u32 also = 0;        // it runs here, and since then another is in it too: what one writes the other does not know
    f64 looked_for = 0;  // since when it is being looked whether there is one: then it starts; 0: it is not
    char folder[600] = ""; // it is of this one, and not of the repository; empty: of that
    char session[40] = "";
    char name[128] = ""; // what it calls itself
    char own[128] = "";  // what the user calls it: this one, if there is
    term::Terminal* terminal = nullptr; // null: asleep, as it was left the last time
    ui::TerminalState view;
    i64 started = 0;               // its program, in seconds since 1970
    const char* problem = nullptr; // why it did not start
    bool ended = false;
    i32 exit_code = 0;

    Doing doing = Doing::Unknown;
    bool unseen = false; // its turn ended, and nobody has looked at it since
    u32 heard = 0;       // the question that needs no answer, as the user has said: question_key
    char asks[400] = ""; // what chat_question last answered: kept, for when it is asleep
    bool going = false;  // it is in the middle of a turn, as its conversation says
    bool cut = false;    // it was when its program ended: kept, until it goes on or the user says that it need not
    bool go_on = false;  // the user wants it to, and it is told as soon as it listens...
    f64 rests_since = 0; // ...and has been at rest for a moment
    Telling tells;       // what the programs in its terminal say of themselves...
    bool noted = false;  // ...that counts for nothing once Claude Code has said in its own file what it is doing

    // A shell: the program it is running. One that only passes by, as those that make the prompt, is not told.
    char running[64] = "", passing[64] = ""; // the one that is told, and the one there is
    f64 passing_since = 0, looked_at = 0;

    // The file Claude Code keeps about it, read by a job each time it changes.
    char file[800] = "";
    u32 watch = 0;
    JobHandle reading;
    bool read_asked = false, read_going = false;
    bool read_ok = false;
    ClaudeNote read;
    Conversation* conversation = nullptr;
    bool reads = false; // it is shown as it is read
    Away away;
    Reading* page = nullptr; // from the first time it is
    f64 enter_at = 0;   // what chat_say has written needs an Enter, from then on; 0: nothing does...
    u64 enter_over = 0; // ...and not while the screen is still as it was before: a program that is late would take the two together
};

struct Repo {
    char folder[600] = "";
    char name[96] = "";
    u32 chats[k_most_in_repo] = {}; // places in Model::chats
    u32 count = 0;
    u32 current = 0;     // the one the keyboard was in last
    bool one = false;    // only the current one is shown, as large as the window
    u32 columns = 0;     // the chats go in, as the user wants: layout.h; 0: as it comes
    bool arranged = false; // just now: what is beside the chats gives them the room they need
    u32 color = 0;       // which of k_colors
    f32 wide[k_most_in_repo] = {}; // how the window is shared among the columns, and a column among its chats; 0: as it comes
    f32 tall[k_most_in_repo] = {};
    Files* files = nullptr; // from the first time it is looked at
    Sheets* sheets = nullptr; // the notes and the files that are open, from the first time they are asked for
    bool beside = false;      // they are shown, beside the chats...
    bool will_be_beside = false; // they were, and wait for the user (Model::held)
    f32 share = 0.5f;         // ...with this much of the room
    Str folders;              // open in the tree the last time: for when it is looked at, in the arena of what was kept
    u32 turned = 0;           // files_turned, as it was kept
    bool git = false;         // the panel on the left is of git and not of the files, and in the middle there is the history...
    bool git_file = false;    // ...or, over it, a file of those that have changed
    Past* past = nullptr;     // which is read from the first time it is looked at
    Runs* runs = nullptr;     // what it can start and has started, from the first time it is in view
    RunEntry run;             // what the play button was to start, the last time...
    u32 below = 0;            // ...and how much of the height what it writes had, in thousandths; 0: as it comes
};

struct Model {
    Chat chats[k_most_chats];
    Repo repos[k_most_repos];
    u32 count = 0;   // repositories
    u32 current = 0;
    bool all = false; // every chat in a list, in place of the repository
    char claude[600] = "claude"; // the program a chat is, with the arguments it always has
    char shell[200] = "";        // the one of a terminal, if it is not to be the best of this PC
    char config[600] = "";       // the folder of Claude Code: its own variable, or .claude in that of the user
    char saved_in[700] = "";     // the file the session is kept in; empty: nowhere
    char notes_in[700] = "";     // the folder of the notes; empty: nowhere
    char kept_in[700] = "";      // that of the session, with its slash: there are also closed/, the repositories that were taken away, and copies/
    bool held = false;           // it has fallen twice in a row: no chat starts, and no file opens, before the user says so
    bool unread_there = false;   // the session of the last time could not be read and is still at its place: before another is written it is put aside
    bool repo_held = false;      // repo_open has not opened one, since what was open in it cannot be read now
    f64 save_after = 0;          // the last time it was not written
    bool unread = false;         // the session of the last time could not be read, and what is here is of a copy...
    i32 copy_of = 0;             // ...of this day (20261227); 0: there was none
    f32 explorer = 258;          // logical pixels
    Lettering lettering;         // of all the terminals
    Lettering editor;            // of files and notes
    bool as_text = false;        // a Markdown is opened as it is written, and not as a page: the last way it was wanted
    bool wrap = false;           // the long lines of the files go on in the row below
    bool updates_itself = true;  // a new version is looked for, and taken
    NoticeChoices notices;
    KeyChoices keys; // of the commands: those that are not as they come
    LookChoice look;               // the colours...
    CursorChoice cursor;           // of what one writes
    bool look_is_new = false; // ...that are not in use yet: from the next frame
    bool starts_programs = true; // false: nobody is at the window, and no program is started for nobody
    bool changed = false;        // the session is not as it was written last
};

// Those of a repository that are in the window, in their order: not the ones that are in one of their own. `current`: which of these is in front.
struct InView {
    u32 place[k_most_in_repo] = {};
    u32 count = 0, current = 0;
};
InView chats_in_view(const Model& m, const Repo& r);
bool chat_go_away(Model* m, u32 repo, u32 place); // false: there are as many windows as there can be
void chat_come_back(Model* m, u32 repo, u32 place);
constexpr u32 k_most_away = 10;

// Between the panel on the left and the chats: the history, or notes and files, or nothing.
inline bool repo_history(const Repo& r) { return r.git && !r.git_file; }
inline bool repo_sheet(const Repo& r) { return r.sheets && (r.git ? r.git_file : r.beside); }
inline bool repo_middle(const Repo& r) { return r.git || (r.beside && r.sheets); }
void repo_git(Model* m, Repo* r, bool on); // the panel on the left
void repo_close_sheet(Repo* r, u32 which); // over the history: that comes back

void model_init(Model* m, const char* saved_in);  // and what was open the last time, asleep
void model_update(Model* m);                      // at the start of every frame
void model_save_now(Model* m);                    // before the program ends: it waits for the file
void model_close(Model* m);                       // every program ends

// Its place, also if it was open already; -1: no room, or no such folder. If it was open once, it is as it was when it was closed.
i32 repo_open(Model* m, Str folder);
void repo_close(Model* m, u32 repo);
bool chat_open(Model* m, u32 repo, bool claude);  // false: there is no room for another
bool chat_keep(Model* m, u32 repo, const SavedChat& kept); // as it was, asleep: it starts when it is looked at. False: no room
void model_go_on(Model* m);                       // what was held back comes as it was
void chat_wake(Model* m, u32 repo, u32 place);    // starts one that is asleep or has ended, where it had come to: in a moment, once it is known that nobody else is in it
inline const char* chat_folder(const Repo& repo, const Chat& chat) { return chat.folder[0] ? chat.folder : repo.folder; } // where its program is
void chats_look_around(); // whether another program has gone in one of those that run: for when one comes back to them
void chat_begin_again(Model* m, u32 repo, u32 place); // one that is lost: from nothing, in the same place and with the name it was given
void chat_close(Model* m, u32 repo, u32 place);
// A conversation of the past, in that repository. If it is open already, wherever it is, nothing is started. False: there is no room.
bool chat_resume(Model* m, u32 repo, Str session, Str name, u32* its_repo, u32* its_place);
void chat_rename(Model* m, Chat* chat, Str name); // empty: as it calls itself
void chats_swap(Model* m, Repo* r, u32 a, u32 b); // places
void repo_move(Model* m, u32 from, u32 to);
inline Str chat_name(const Chat& c) { return c.own[0] ? Str(c.own) : c.name[0] ? Str(c.name) : c.claude ? Str("Nuova chat") : c.running[0] ? Str(c.running) : Str("Terminal"); }
bool chat_runs(const Chat& chat, char* name, usize capacity); // a shell with a program in it, at this moment: closing it ends that
bool chat_listens(const Chat& chat);     // Claude has started, and what is pasted is one text for it: before, every line would be an Enter
bool chat_say(Chat* chat, Str words);   // written and sent, as the user would from its terminal. False: there is nobody to read it
bool chat_new(const Chat& chat);        // nothing has ever been asked of it
const Talk* chat_talk(const Chat& chat); // what it was asked last, and the files it has written since; null: not known
// Its file, and a number that is another whenever that has got something; false: nothing is known of it yet.
bool chat_conversation(const Chat& chat, const char** path, u32* grown);
void chat_talk_invent(Chat* chat, Str lines); // for a picture
// What the chat asks and nobody has answered: a question its last words end with, or a choice that is open. Empty: nothing.
Str chat_question(const Chat& chat);
// Stopped half way, when its program ended: with Orbit, or with the PC. It does nothing by itself, and waits for the user.
bool chat_cut(const Chat& chat);
constexpr const char* k_also = "Aperta anche altrove";
constexpr const char* k_elsewhere = "\xC3\x88 gi\xC3\xA0 aperta altrove";
constexpr const char* k_cut = "Fermata a met\xC3\xA0";
constexpr const char* k_why_cut = "Il suo programma si \xC3\xA8 chiuso mentre lavorava";
constexpr const char* k_go_on = "Continua da dove ti eri interrotto."; // what is written to it, then
constexpr const char* k_what_goes_on = "Le scrive \xC2\xAB" "Continua da dove ti eri interrotto\xC2\xBB";
void chat_go_on(Model* m, u32 repo, u32 place); // it takes that up again: started, if it is asleep
void chat_question_heard(Model* m, Chat* chat); // it needs no answer, or need not go on
bool chat_waits(const Chat& chat); // for the user
inline bool chat_tells(const Chat& c) { return !c.noted && c.tells.is != Tells::Nothing; } // it is known by Chat::tells
void chat_tells_invent(Chat* chat, Str sequences, i64 ago); // for a picture: it has been so for that many seconds
Sheets* repo_sheets(Model* m, Repo* r);  // made, if they were not there
void repo_show_file(Model* m, Repo* r, Str path, i32 line, bool stays, Stretch piece = {}); // beside the chats: sheet_open
void repo_show_site(Model* m, Repo* r, Str address);
void repo_show_change(Model* m, Repo* r, Str path); // the same, at the first line that has changed
void repo_sizes_forget(Repo* r);         // shared as they come

inline Chat& chat_at(Model* m, u32 repo, u32 place) { return m->chats[m->repos[repo].chats[place]]; }
// What a chat that works has been at for more than a moment, a command or an agent it has sent, and since when; null: nothing, or
// it goes from one thing to the next, and to tell them all would be a list that runs. A frame comes when that changes.
// `others`: more of them.
const Running* chat_busy(const Chat& c, u32* others = nullptr);
inline bool chat_works(const Chat& c) { return c.terminal && !c.ended && c.doing == Doing::Working; }

} // namespace orbit
