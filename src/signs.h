#pragma once
// The signs of Orbit, the same wherever they are. What needs the user is a full plate, in amber; what goes on by itself
// is three small bars; what belongs to a repository has the color of that repository.

#include "talk.h"

#include "celere/celere.h"
#include "celere/ui/editor.h"

namespace orbit {
using namespace celere;

void orbit_sign(f32 height, ui::Color color); // that of the icon (assets/make-icon.ps1): a ring open in a corner, and what goes around it
ui::Color repo_color(u32 which);
ui::CodeColors code_colors(); // of the text of a file
ui::Color added_color();   // of what is new, and of the lines that are
ui::Color removed_color();
void waiting_plate(u32 how_many, bool in_words = true); // else only the number
void shell_sign();                              // before the name of a terminal that is not a chat
void opens_sign(ui::Color color);              // there is a list under it
void working_sign(ui::Color lit);             // the three bars of Celere, one lit at a time
void live_sign(ui::Color lit);                // a light that breathes: where the three bars would be one thing too many
void line_counts(u32 added, u32 removed);     // "+12 -4", each in its color; nothing for none
Str works_words(const Trials& trials);        // "Prove passate"; empty: it has tried nothing
// The same, with its sign: how what it has done went, when it was tried last. `tells`: which command it was, to who stays on it.
void works_sign(const Trials& trials, bool in_words = true, bool tells = false);
constexpr ui::Icon k_shelf_icon = ui::Icon::Archive; // of the shelf, wherever it is
void takes_veil(ui::Color color);             // over all of its parent: what is being dragged would go there
bool clicked_twice(u64 id);                   // to be asked at each click on that widget: it is the second one in a moment
void file_sign(Str name, bool faint = false); // what kind of file it is: two letters, or a small drawing
bool tick(Str label, bool* value, bool words = true); // yes or no, with its words, or with those of its row and column; changed. (Not in amber: nobody waits)
bool icon_tick(ui::Icon icon, Str id, bool on); // as ui::icon_button, lit while it is on: in white, and not in the amber of who waits; pressed
bool page_tab(Str label, bool chosen, ui::Color color); // one of two or three pages of the same thing, as tall as its row; clicked

} // namespace orbit
