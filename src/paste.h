#pragma once
// What is given to a chat and is not a text: files copied in the Explorer of Windows or dropped on it, a picture in the clipboard. A
// program in a terminal reads only text: it is given where they are, and a picture is first put in a file.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

// As they are written on a command line: apart from each other, in quotes where a space or a sign would mean something else.
usize paths_as_text(const Str* paths, u32 count, bool powershell, char* out, usize capacity);

// A file of the repository, or a folder, named as Claude Code wants it to be: @src/tema.cpp, @"con uno spazio.txt".
usize path_as_mention(Str path, char* out, usize capacity);

void paste_init(const char* folder);        // where the pictures go
bool paste_picture(u32 slot);               // the one in the clipboard, for that chat, by a job. False: there is none
bool paste_ready(u32* slot, Str* path);     // it is in its file. Once
void paste_close();                         // before the program ends
// The file of a picture, made in that folder with the time in its name; those of more than a month ago are deleted.
bool picture_keep(const char* folder, const os::ClipboardImage& picture, i64 now, char* path, usize capacity);

} // namespace orbit
