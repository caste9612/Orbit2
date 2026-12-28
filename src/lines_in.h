#pragma once
// The lines that a file which only grows has got since it was read last. For jobs: it reads.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

// Those that are whole, from `*at` on, which goes to where the reading has come to. `most_first`: of a longer file the first
// time only the last part is read, this much of it; 0: all of it.
template <typename Take> void lines_in(const char* path, u64* at, u64 most_first, Take take) {
    constexpr u64 k_piece = CELERE_MB(32);
    os::FileIn file = os::file_in_open(path);
    if (!file.handle) return;
    if (file.size < *at) *at = 0; // another file by the same name
    bool whole_line = true;
    if (!*at && most_first && file.size > most_first) {
        *at = file.size - most_first;
        whole_line = false;
    }
    while (*at < file.size) {
        Scratch scratch;
        const usize size = static_cast<usize>(min_of(file.size - *at, k_piece));
        char* text = static_cast<char*>(arena_push(scratch.arena, size, 1));
        if (!os::file_in_read(&file, *at, text, size)) break;
        usize end = size;
        while (end && text[end - 1] != '\n') --end;
        if (!end) { // half a line: the rest will come. One that is longer than a piece is left out
            if (size == k_piece) *at += size;
            break;
        }
        Str rest(text, end);
        for (Str line; next_line(&rest, &line);) {
            if (whole_line) take(line);
            whole_line = true;
        }
        *at += end;
    }
    os::file_in_close(&file);
}

} // namespace orbit
