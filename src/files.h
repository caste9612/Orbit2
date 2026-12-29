#pragma once
// The files of a repository as the explorer shows them: the folders that are open, what git says of each file, what has
// been written a moment ago. Folders are read by jobs, git runs by itself, and nothing is asked at intervals: Windows says
// when something under the folder changes. Everything here is for the interface thread.

#include "celere/celere.h"
#include "days.h"
#include "git_start.h"
#include "shelf.h"

namespace orbit {

constexpr u32 k_most_folders = 256; // open at the same time
constexpr f64 k_lit = 2.5;          // seconds a file that has just been written stays lit

enum class OnShelf : u8 { No, Group, Many, One }; // the title of a group; those that are alike, under one row; what was put there
struct FileRow {
    Str name;
    Str path; // from the repository, with '/'
    u32 depth = 0;
    bool folder = false, open = false;
    bool title = false; // of the files of a day: where those under it are
    bool fresh = false; // there is nothing yet: its name is being written
    bool ignored = false;
    bool changed_below = false; // of a folder: something in it is not as in the last commit
    Change change = Change::None;
    u32 added = 0, removed = 0;
    // of the shelf
    OnShelf shelf = OnShelf::No;
    Str group; // the one it is in
    Str in;    // where it is, beside its name
    u32 many = 0;
};

struct Files; // of one repository

Files* files_open(const char* repository, const char* kept_in = ""); // `kept_in`: the folder of the program (shelving.h)
void files_close(Files* f);
void files_update(Files* f); // every frame, for the repository in view
void files_leave(Files* f);  // no longer in view: nothing is watched, and all is looked at again when it is back

u32 files_rows(const Files* f, const FileRow** rows); // the tree, or with a search what it has found

// The shelf: what is not in the tree of all the files, but at its foot.
struct ShelfSays {
    u32 count = 0; // how many there are to be seen in it, one for all those that are alike
    u32 changed = 0, added = 0, removed = 0; // of the files in it
    bool open = false;
};
ShelfSays files_shelf(const Files* f);
u32 files_shelf_rows(const Files* f, const FileRow** rows); // when it is open
void files_shelf_opens(Files* f, bool open);
void files_shelf_change(Files* f, const ShelfChange& change);
const ShelfRules& files_shelf_rules(const Files* f);
const ShelfEntry* files_shelved(const Files* f, Str path); // the one it is, or is in; null: it is in the tree
const GitNews& files_news(const Files* f);
bool files_in_git(const Files* f);
u32 files_answered(const Files* f); // how many times git has: another number, and the news may be others
void files_ask_again(Files* f);     // something has been done to the repository from here: what git was saying is of before
bool files_reading(const Files* f); // nothing to show yet
bool files_gone(const Files* f);    // the folder of the repository is not there any more
bool file_lit(const Files* f, Str path);
u32 files_written(const Files* f); // another number when a file of the repository has changed
// What has changed on the disk since the frame before: paths from the repository, also of what git ignores.
struct FilesTold {
    const Str* paths = nullptr;
    u32 count = 0;
    bool lost = false; // any of them may have
};
FilesTold files_told(const Files* f);

// A day at a time. The commits are asked to git while somebody wants them: at every frame, that is.
const Day* files_days(Files* f, u32* count); // the last one first; the first is today, with what is not committed yet. Null: not read yet
void files_show_day(Files* f, i32 date);     // the tree is of what that day has touched; 0: of all there is
void files_show_commit(Files* f, Str hash);  // the same, of what one commit has touched; empty: of all there is
Str files_commit(const Files* f);            // the one it shows, also while git is asked what it has touched; or empty
bool files_commit_waits(const Files* f);     // git has not answered of it yet
const Day* files_day(const Files* f);        // the one it shows, or null. Of a commit: that one, as if it were a day
// How a file is different: from the last commit, or from when the day that is shown began. Null: it is not.
const FileChange* files_change(const Files* f, Str path);
Str files_since(const Files* f); // the commit that this is from
// How it is different from that moment, whatever was committed since: a time, in seconds since 1970. False: it is not.
bool files_change_since(Files* f, i64 began, Str path, FileChange* out);

void folder_toggle(Files* f, Str path);
void folders_close(Files* f); // all of them
// Those that are open, one on each line, for the next time; and as they were. files_turned: another number when they are others.
Str files_folders(const Files* f, Arena* arena);
void files_folders_again(Files* f, Str folders);
u32 files_turned(const Files* f);
Str files_chosen(const Files* f);
void files_choose(Files* f, Str path);
void files_reveal(Files* f, Str path);  // opens the folders it is in, and chooses it
void files_moved(Files* f, Str from, Str to); // that file or folder has another name: what was open in it stays open
// A row for what is about to be made in that folder, which opens. `none`: it is taken away.
void files_ask_name(Files* f, Str folder, bool is_folder);
void files_ask_none(Files* f);
bool files_has(const Files* f, Str folder, Str name); // among what is known of a folder that is open
Str files_after(const Files* f, Str path); // the row one is on when that one goes: the next, or the one before
bool files_take_reveal(Files* f, u32* row, bool* on_shelf); // it is among the rows now: bring that one into view. Once
void files_find(Files* f, Str words); // empty: the tree again
bool files_has_twin(Files* f, Str name); // more than one file of the repository has that name: it does not say which. Known a moment after it is asked first

// Where a path that a program has written is in the repository. False: outside of it.
bool path_inside(Str repository, Str path, char* out, usize capacity);

// An invented state, for a picture and for the tests: folders are "name/", one line for each path; the texts of git.
void files_invent(Files* f, Str paths, Str open_folders, Str status, Str numstat, Str lit, Str shelf = "");
void files_invent_days(Files* f, Str log); // as k_history makes it
void files_invent_commit(Files* f, Str hash, Str log); // and it is the one that is shown

} // namespace orbit
