#pragma once
// A file that is there and cannot be read for a moment: an antivirus looks at it, somebody copies it, another program is writing it. Taken for
// one that is not there, what one begins with would be written over what the user had in it.
#include "celere/core/arena.h"
#include "celere/platform/os.h"

namespace orbit {
using namespace celere;

enum class Read : u8 { Done, None, Held }; // None: there is no such file

// It waits a fifth of a second at most: of the thread of the interface only where there is nothing to be shown without it.
inline Read read_patiently(const char* path, Arena* arena, Str* text) {
    for (u32 i = 0;; ++i) {
        if (os::file_read(path, arena, text)) return Read::Done;
        *text = {};
        if (os::path_kind(path) != os::PathKind::File) return Read::None;
        if (i == 5) return Read::Held;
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
