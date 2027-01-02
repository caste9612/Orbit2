#pragma once
// What is there and cannot be seen for a moment (an antivirus looks at it, somebody copies it, another program is writing it) is not missing:
// of a file it is os::file_read_patiently that says so, and here is what goes with it.
#include "celere/core/arena.h"
#include "celere/platform/os.h"

namespace orbit {
using namespace celere;

// What is in a folder. Held: some of it may be missing from the list.
inline os::FileRead list_patiently(const char* path, Arena* arena, os::DirList* list) {
    for (u32 i = 0;; ++i) {
        *list = os::dir_list(path, arena);
        if (list->ok) return os::FileRead::Whole;
        if (os::path_missing(path)) return os::FileRead::None;
        if (i == 5) return os::FileRead::Held;
        os::sleep_ms(40);
    }
}

// It takes another name, next to where it was, for who can read what is in it: "session-unread.txt", or "session-unread-2.txt". True: nothing is
// there any more, and another can be written. False: somebody holds it.
inline bool put_aside(const char* path) {
    const Str whole = path;
    usize dot = whole.len;
    while (dot && whole.ptr[dot - 1] != '.' && whole.ptr[dot - 1] != '/' && whole.ptr[dot - 1] != '\\') --dot;
    const usize stem = dot && whole.ptr[dot - 1] == '.' ? dot - 1 : whole.len;
    for (u32 i = 1; i < 20; ++i) {
        char to[1200];
        usize n = 0;
        format_append(to, &n, "%s-unread", Str(whole.ptr, stem));
        if (i > 1) format_append(to, &n, "-%u", i);
        format_append(to, &n, "%s", Str(whole.ptr + stem, whole.len - stem));
        if (os::path_kind(to) != os::PathKind::None) continue;
        return os::file_rename(path, to, false) || os::path_kind(path) == os::PathKind::None;
    }
    return false;
}

} // namespace orbit
