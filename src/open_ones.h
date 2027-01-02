#pragma once
// Which conversations a Claude Code is in at this moment, wherever it runs: in a terminal, in another Orbit, in this one. Two in
// the same conversation would write over each other, and neither would know.

#include "celere/core/base.h"

namespace orbit {
using namespace celere;

struct OpenOne {
    char session[40] = "";
    u32 process = 0;
};
constexpr u32 k_most_open = 64;
// Each says it in a file of `folder` (<config>/sessions), which stays there when its process ends badly. It reads them all: from a job.
u32 open_ones(const char* folder, OpenOne (&out)[k_most_open]);
inline const OpenOne* open_one(const OpenOne* ones, u32 count, Str session, u32 but_for = 0) { // (that process does not count)
    for (u32 i = 0; i < count; ++i)
        if (ones[i].process != but_for && str_eq(ones[i].session, session)) return ones + i;
    return nullptr;
}

} // namespace orbit
