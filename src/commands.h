#pragma once
// Everything Orbit can be asked for, with its name and its keys. Those are the user's to choose: what shows them reads them from here.

#include "key_choices.h"

namespace orbit {

extern ui::Command k_new_chat, k_new_shell, k_one, k_arrange, k_resume, k_rename, k_waiting, k_to_left, k_to_right, k_to_above, k_to_below, k_all, k_reading, k_away;
extern ui::Command k_first, k_open, k_next, k_previous, k_git, k_commit, k_run, k_search, k_search_name;
extern ui::Command k_beside, k_find, k_replace, k_line, k_read, k_again, k_wrap, k_change_next, k_change_before, k_close, k_send, k_save;
extern ui::Command k_settings, k_quiet;

enum class CommandGroup : u8 { Chats, Repository, Files, Window, Count };
struct CommandEntry {
    ui::Command* command;
    CommandGroup group;
    enum class Terminal : u8 { Has, Leaves, LeavesIfAsked } terminal; // Has: in a terminal those keys are of its program
};
constexpr u32 k_commands = 36;
extern const CommandEntry k_entries[k_commands]; // in the order they are listed, group after group
const KeyOwner* command_owners();                // the same, in the same order
void commands_name(const ui::Command& c, char (&out)[64]); // without the sign of its access letter

void commands_choose(const KeyChoices& c); // the keys are these, from here on
// What the terminals leave to Orbit. `renames`: also that of the name, for which a shell has its own use.
const ui::Keys* commands_kept(bool renames, u32* count);
Str with_keys(Str words, const ui::Command& c); // "Words (Ctrl Maiusc L)", for a tooltip; until the end of the frame

} // namespace orbit
