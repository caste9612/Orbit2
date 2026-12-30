#pragma once
// The settings: a dialog with its pages. What is chosen is there at once, behind the dialog too.

#include "chats.h"
#include "updating.h"

namespace orbit {

enum class SettingsPage : u8 { Text, Look, Cursor, Keys, Notices, Updates, Count };
void settings_ask(SettingsPage page, bool of_files = false); // of the text, that of files and notes: where one is
bool settings_dialog(Model* m, const AtWork& at_work, f32 height); // true: another choice

} // namespace orbit
