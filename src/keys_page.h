#pragma once
// The keys, in the settings: every command with its own, and a click to give it others.

#include "commands.h"

namespace orbit {

bool keys_page(KeyChoices* c, bool turned); // `turned`: it was not in view until now. True: another choice, and the commands have it already
bool keys_page_listens();                   // it waits for the new ones: whatever is pressed is of the page

} // namespace orbit
