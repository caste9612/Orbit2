#pragma once
// The lines that a file which only grows has got since it was read last. For jobs: it reads.

#include "celere/celere.h"

#include <atomic>

namespace orbit {
using namespace celere;

// Those that are whole, from `*at` on, which goes to where the reading has come to. `most_first`: of a longer file the first
// time only the last part is read, this much of it; 0: all of it. `stop`: nobody waits for it any more, and it ends early.
template <typename Take> void lines_in(const char* path, u64* at, u64 most_first, Take take, const std::atomic<bool>* stop = nullptr) {
    constexpr u64 k_piece = CELERE_MB(32);
    os::FileIn file = os::file_in_open(path);
    for (u32 i = 0; i < 5 && !file.handle && os::path_kind(path) == os::PathKind::File; ++i) { // somebody holds it for a moment
        os::sleep_ms(40);
        file = os::file_in_open(path);
    }
    if (!file.handle) return;
    if (file.size < *at) *at = 0; // another file by the same name
    bool whole_line = true;
    if (!*at && most_first && file.size > most_first) {
        *at = file.size - most_first;
        whole_line = false;
    }
    while (*at < file.size && !(stop && *stop)) {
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

// It is shorter than what was read of it: it is another one, by the same name.
inline bool file_is_another(const char* path, u64 at) {
    os::FileIn file = os::file_in_open(path);
    if (!file.handle) return false;
    const bool shorter = file.size < at;
    os::file_in_close(&file);
    return shorter;
}

} // namespace orbit
