#pragma once
// Whether what a chat has done works, as far as it has tried: which of its commands try something, and how each one ended.
// Only text. When it cannot be told it says so: a sign that says "passed" for what did not is worse than none.

#include "celere/core/base.h"

namespace orbit {
using namespace celere;

enum class Tries : u8 { Nothing, Build, Test };
struct TrialCommand {
    Tries what = Tries::Nothing;
    char name[64] = ""; // "celere check", "dotnet test"
    // What the exit code is worth. Most of these commands go through a pipe, "check | tail", and then it is that of tail.
    bool good_tells = false, bad_tells = false;
};
// Of a line that tries more than one thing, the last test; if there is none, the last build.
TrialCommand trial_command(Str command);

enum class Outcome : u8 { Unknown, Passed, Failed };
// By what it wrote, that ends with how it went; else by its exit code, less than zero if it says nothing.
Outcome trial_outcome(Str written, i32 code);

} // namespace orbit
