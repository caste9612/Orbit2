#pragma once
// Looking for a text in a terminal: a strip over its corner, and the places it is in lit in the text. In one terminal at a
// time. One begins from the last ones, which are what has just happened, and goes up.

#include "celere/celere.h"
#include "celere/ui/terminal.h"

namespace orbit {
using namespace celere;

constexpr ui::Keys k_find_next = {Key::F3, 0}, k_find_before = {Key::F3, Mod_Shift}; // of whoever looks, while the strip is there

void find_ask(u32 slot, Str words); // opens it there; what to begin with, if something is selected
void find_close();
bool find_in(u32 slot);
// Before the terminal is declared: where the text is. After it, in the same box: the strip. True when it has just been closed.
void find_look(u32 slot, term::Terminal* t, ui::TerminalState* view, ui::TerminalDesc* look, ui::Color color);
bool find_strip(u32 slot, f32 width);
void find_step(i32 by); // -1: up, to what was written before

} // namespace orbit
