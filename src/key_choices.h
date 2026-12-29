#pragma once
// The keys of the commands, as the user has chosen them: which can be, whose they are, and how they are written in the session. No
// window here.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

constexpr u32 k_most_key_choices = 64;
struct KeyChoice {
    char word[24] = ""; // which command: a word that does not change with its name
    ui::Keys keys;      // Key::Unknown: none
};
struct KeyChoices { // only those that are not as they come. Of a command that is not there (another version) it stays written
    KeyChoice of[k_most_key_choices];
    u32 count = 0;
};
struct KeyOwner {
    const char* word = "";
    ui::Keys* now = nullptr;
    ui::Keys as_it_comes;
};

inline bool same_keys(ui::Keys a, ui::Keys b) { return a.key == b.key && a.mods == b.mods; }
const char* keys_refused(ui::Keys keys); // why they cannot be of a command; nullptr: they can

// Every owner has its own keys; where a chosen one is that another comes with, it is of who chose it.
void keys_apply(const KeyChoices& c, const KeyOwner* owners, u32 count);
// If they were of another, that one takes the ones that are left free: which it was, or -1.
i32 keys_give(KeyChoices* c, const KeyOwner* owners, u32 count, u32 which, ui::Keys keys);

usize keys_write(const KeyChoices& c, char* out, usize room); // a line each
bool keys_read(Str line, KeyChoices* c);                      // false: it is not one of these lines

} // namespace orbit
