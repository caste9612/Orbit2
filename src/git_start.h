#pragma once
#include "celere/celere.h"

namespace orbit {
using namespace celere;

// git in a folder, without a window; what it writes wakes the application (os::command_lines). Null: it did not start.
os::Command* git_start(const char* folder, const char* arguments);

} // namespace orbit
