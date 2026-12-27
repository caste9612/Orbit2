#pragma once
// What is done to the files of a repository from the tree, on the disk: a new one, a new folder, another name, the bin.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

enum class DiskWork : u8 { None, NewFile, NewFolder, Rename, Trash };

inline char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

const char* name_problem(Str name); // why that cannot be the name of a file, in two words; null: it can
// Whole paths; `from` for another name and for the bin, `to` for what it is to be. Nothing is ever covered. Null when it is
// done, or why not. From a job.
const char* disk_do(DiskWork what, const char* from, const char* to);

} // namespace orbit
