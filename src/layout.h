#pragma once
// Where a number of chats go: in columns, one above the other in each, so that every one is wide and tall enough to be
// read and none is a strip.

#include "celere/core/base.h"

namespace orbit {
using namespace celere;

constexpr u32 k_most_columns = 6;

struct Arrangement {
    u32 columns = 1;
    u32 in_column[k_most_columns] = {1}; // the first ones have fewer: a chat alone is the large one, on the left
};
Arrangement arrange(u32 count, f32 width, f32 height); // logical pixels

} // namespace orbit
