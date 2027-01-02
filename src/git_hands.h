#pragma once
// What the user does with git from here: one thing at a time, in the background, and each with its way back where there is one.
// Before it changes anything it looks whether the repository is still where it was when it was asked; what fails is put back
// as it was, and why is said in the words of git.

#include "chats.h"

namespace orbit {

enum class Hand : u8 { None, Fetch, Pull, Push, Commit, Undo, Revert, Reword, Switch, Merge, Branch, Delete, Back };

Hand hand_now(const Repo& r);   // what is being done in it
bool hands_free();              // nothing is being done, anywhere
bool hand_can_stop();           // it is waiting for the server, that may never answer: nothing is left half done
void hand_stop(Model* m);

void hand_fetch(const Repo& r);
void hand_pull(const Model& m, const Repo& r);
void hand_push(const Repo& r);
void hand_undo(const Repo& r, const GraphCommit& c);                  // the last one, that nobody has: what it had changed is there to be committed again
void hand_revert(const Model& m, const Repo& r, const GraphCommit& c); // another commit that does the opposite
void hand_reword(const Model& m, const Repo& r, const GraphCommit& c, Str message); // the last one, that nobody has
void hand_switch(const Model& m, const Repo& r, Str branch);
void hand_merge(const Model& m, const Repo& r, Str branch, bool server);
void hand_branch(const Repo& r, Str name, Str hash);
void hand_delete(const Repo& r, Str branch, Str tip);

bool hand_can_go_back(const Repo& r);
void hand_go_back(const Model& m);            // the last thing that was done here is undone, if nothing has happened since

// It was done elsewhere (commit.h): the notice, and how to go back. `before`: the commit one was at.
void hand_committed(const char* repository, Str before, u32 files);

void hands_update(Model* m); // at every frame
void hands_close();          // before the program ends: git is not stopped half way

} // namespace orbit
