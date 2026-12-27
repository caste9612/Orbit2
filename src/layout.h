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
constexpr u32 k_beside_all = k_most_columns; // a column for each, however many they come to be
// `columns`: as many as the user wants; 0: as many as read best in that room (logical pixels).
Arrangement arrange(u32 count, f32 width, f32 height, u32 columns = 0);

// The chat that is beside the one at `place`: `across` is -1 for the one on its left and 1 on its right, `down` -1 for above and
// 1 for below. Among those of another column, the one at the same height; `tall` is how each column is shared among its chats.
// -1: there is none.
i32 beside_in(const Arrangement& a, const f32* tall, u32 place, i32 across, i32 down);

} // namespace orbit
