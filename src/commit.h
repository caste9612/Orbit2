#pragma once
// What there is to commit of a repository, chat by chat, and which of it is to be: the user ticks files, says in a line what
// they do, and git is run. Nothing else is written in the repository, and never without that press: what git had been told
// before (its index) stays as it was for the files that are not ticked.

#include "chats.h"

namespace orbit {

struct CommitFile {
    Str path; // from the repository, with '/'
    Change change = Change::None;
    u32 added = 0, removed = 0;
    i32 chat = -1; // the place in Model::chats of the one that wrote it last; -1: none of those that are there
    bool on = false;
};

struct CommitRow { // a file, or the name of the chat over its files
    i32 file = -1;
    i32 chat = -1;
};

enum class CommitWork : u8 { None, Saving, Listing, Adding, Committing, Looking }; // Looking: at how the repository is now

struct Commit {
    bool on = false;
    char repository[600] = "";
    char message[400] = "";
    char problem[400] = ""; // why the last one was not made: in the words of git
    CommitFile* files = nullptr;
    u32 count = 0, ticked = 0;
    CommitRow* rows = nullptr;
    u32 row_count = 0;
    bool known = false; // there is an answer to show
    CommitWork work = CommitWork::None;
};

const Commit& commit_now();
bool commit_on(const Repo& r); // its explorer shows it, in place of the tree
constexpr i32 k_chat_here = -3; // the one the user is in
void commit_begin(const Repo& r, i32 chat = k_chat_here); // the files of that one are ticked; -1: those of none
void commit_end();
void commit_update(Model* m); // at the start of every frame
void commit_tick(Str path, bool on);
void commit_tick_chat(i32 chat, bool on); // all of its files
char* commit_message(usize* capacity);    // to be written in: a line
bool commit_can();
void commit_go(const Model& m, const Repo& r);
void commit_close(); // before the program ends: git is not stopped half way

// Whose the files that are not committed are. At every frame that somebody asks: 0 until it is known, and then another number
// whenever it may have changed.
u32 whose_update(const Model& m, const Repo& r);
i32 whose_file(const Model& m, const Repo& r, Str path); // the place in Model::chats, or -1

// The parts of it, for the tests.
// The files of each chat under its name, in the order of `chats`, and at the end those of none; names only where there is
// something to tell apart. `rows` has room for the files and for a name each. How many.
u32 commit_rows(const CommitFile* files, u32 count, const i32* chats, u32 chat_count, CommitRow* rows);
Str commit_problem(Str said); // of all that git has written, the line that says why

} // namespace orbit
