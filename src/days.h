#pragma once
// How a repository has changed, a day at a time: which files each day has made, changed and taken away, and what its
// commits were called. Read from the lines git writes; plain computations on texts, nothing here runs git.

#include "git_news.h"

namespace orbit {

struct Day {
    i32 date = 0; // 20261227, in the time zone of the machine
    FileChange* files = nullptr; // in the order of their paths: what the day has come to, however many times it changed them
    u32 count = 0;
    Str* commits = nullptr; // what they were called, the last one first
    u32 commit_count = 0;
    u32 made = 0, changed = 0, gone = 0; // files
    u32 added = 0, removed = 0;          // lines
    char before[44] = "";                // the commit the day began from: what is different since then is of that day, and of those after it
};

struct DayFile { // what one commit did to a file, or how many lines of it
    Str path;
    char kind = 0; // 'A', 'D', 'M'...; 0: only the lines
    u32 added = 0, removed = 0;
};

struct History {
    Day* days = nullptr; // the last one first
    u32 count = 0, room = 0;
    DayFile* touched = nullptr; // of the day that is being read
    u32 touched_count = 0, touched_room = 0;
    u32 commit_room = 0;
};

// The arguments that make git write what is read here. From the folder that was opened: what is outside of it is left out.
constexpr const char* k_history = "log --since=90.days --max-count=2000 --relative --no-renames --ignore-cr-at-eol --raw --numstat --date=format-local:%Y%m%d --pretty=tformat:%x01%cd%x09%P%x09%s";

// The same from a moment on, as one day: %d is its time, in seconds since 1970.
constexpr const char* k_history_since = "log --since=%d --max-count=2000 --relative --no-renames --ignore-cr-at-eol --raw --numstat --pretty=tformat:%%x0110000101%%x09%%P%%x09%%s";

// And one commit by itself, as one day: %s is its name. Of a merge, what it has brought.
constexpr const char* k_history_one = "log -1 -m --first-parent --relative --no-renames --ignore-cr-at-eol --raw --numstat --date=format-local:%%Y%%m%%d --pretty=tformat:%%x01%%cd%%x09%%P%%x09%%s %s --";

void history_line(History* h, Arena* arena, Str line); // one of its lines, in their order
void history_end(History* h, Arena* arena);            // there are no others

const Day* history_day(const History& h, i32 date); // null: nothing was committed on that day
// That day and what is not committed yet, together. `day` may be null: nothing was committed.
Day day_with_news(const Day* day, const GitNews& news, i32 date, Arena* arena);

// What a file has come to, from what was committed and what was not yet. Either may be null. False: it is as it was.
bool changes_together(const FileChange* committed, const FileChange* open, FileChange* out);

const FileChange* day_find(const Day& day, Str path); // null: not touched
i32 days_between(i32 before, i32 after);              // of two dates
i32 day_before(i32 date); // 20260301 -> 20260228

} // namespace orbit
