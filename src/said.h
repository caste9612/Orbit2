#pragma once
// What a program says while it works, of which only the end is kept: how it has gone is said there, however much came before.
#include "celere/core/base.h"

#include <cstring>

namespace orbit {
using namespace celere;

struct Said {
    char text[8192] = "";
    usize length = 0;

    void clear() { text[length = 0] = 0; }
    void add(Str line) {
        constexpr usize k_half = sizeof(text) / 2;
        if (line.len >= k_half) line.len = k_half - 1;
        if (length + line.len + 2 > sizeof(text)) { // the half of before goes
            std::memmove(text, text + k_half, length - k_half);
            length -= k_half;
        }
        std::memcpy(text + length, line.ptr, line.len);
        length += line.len;
        text[length++] = '\n';
        text[length] = 0;
    }
    Str all() const { return Str(text, length); }
    Str last() const { return Str(text, length ? length - 1 : 0); } // without its last end of line
};

} // namespace orbit
