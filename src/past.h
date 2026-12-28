#pragma once
// The history of a repository: its commits and its branches, asked to git in the background when somebody is looking, and
// asked again when a branch is somewhere else. First the commits, which git has at once; how much each has changed comes
// after, and may take it a while.

#include "files.h"
#include "graph.h"

namespace orbit {

struct Branch {
    Str name;           // of one on the server without the name of the server
    char tip[44] = "";
    i64 when = 0;       // its last commit
    bool here = false;  // the one that is being worked on
    bool local = false, server = false; // where it is
    bool quiet = false; // nobody has touched it for long: its commits are not asked for
};

struct Past; // of one repository

Past* past_open(const char* repository);
void past_close(Past* p);
// At every frame somebody is looking. `last`: the commit one is at; `answered`: another number when git may say something else.
void past_update(Past* p, Str last, u32 answered);

const Graph* past_graph(const Past* p); // null: not read yet
u32 past_made(const Past* p);           // another number when the graph is another
u32 past_counted(const Past* p);        // another number when more is known of how much was changed
bool past_reading(const Past* p);
const Branch* past_branches(const Past* p, u32* count); // the one that was worked on last first
Str past_server(const Past* p);         // "GitHub", "GitLab"; else what it is called here. Empty: there is none
Str past_remote(const Past* p);         // how git calls that server here: "origin"
Str past_me(const Past* p);             // the address of who works here

// Which merges are open, by their name: they stay so when the history grows.
bool past_is_open(const Past* p, Str hash);
void past_open_merge(Past* p, Str hash, bool open);
u32 past_opened(const Past* p); // another number when one is opened, or closed

// What a commit says after its first line. Null: it is being read.
const char* past_words(Past* p, Str hash); // without who signed it: that is said with a sign
bool past_message_rest(Past* p, Str hash, Str* rest); // all of it, as it is written. False: not here yet, or too long to be all here

void past_invent(Past* p, Str log, Str sizes, Str branches, Str server, Str words); // for a picture

} // namespace orbit
