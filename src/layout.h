#pragma once
// How many rows a number of chats is shown on: side by side for as long as each is wide enough to be read.

#include "celere/core/base.h"

namespace orbit {
using namespace celere;

struct Arrangement {
    u32 rows = 1;
    u32 in_row = 1; // the last row may have fewer, and wider
};
Arrangement arrange(u32 count, f32 width, f32 height); // logical pixels

} // namespace orbit
