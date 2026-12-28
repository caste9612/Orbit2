#include "link_path.h"

#include "celere/core/parse.h"

namespace orbit {

bool link_path(Str of, Str link, LinkPath* out) {
    *out = {};
    for (usize i = 0; i < link.len && link.ptr[i] != '/' && link.ptr[i] != '#'; ++i)
        if (link.ptr[i] == ':') return false; // "ftp:", "C:"
    // In the folder of the file, or from the repository down.
    char all[1200];
    usize n = 0, end = 0;
    while (end < link.len && link.ptr[end] != '#' && link.ptr[end] != '?') ++end;
    const Str file(link.ptr, end);
    if (!file.len) {
        n = format(all, sizeof(all), "%s", of);
    } else if (file.ptr[0] != '/') {
        usize folder = of.len;
        while (folder && of.ptr[folder - 1] != '/') --folder;
        n = format(all, sizeof(all), "%s", Str(of.ptr, folder));
    }
    const auto value = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    for (usize i = 0; i < file.len; ++i) {
        if (n + 1 >= sizeof(all)) return false;
        char c = file.ptr[i] == '\\' ? '/' : file.ptr[i];
        if (c == '%' && i + 2 < file.len && value(file.ptr[i + 1]) >= 0 && value(file.ptr[i + 2]) >= 0) { // "due%20parole.md"
            c = static_cast<char>(value(file.ptr[i + 1]) * 16 + value(file.ptr[i + 2]));
            i += 2;
            if (!c) return false;
        }
        all[n++] = c;
    }
    usize len = 0;
    for (usize i = 0; i < n;) { // a folder at a time: "." is the same, ".." is the one it is in
        usize to = i;
        while (to < n && all[to] != '/') ++to;
        const Str step(all + i, to - i);
        i = to + 1;
        if (!step.len || str_eq(step, ".")) continue;
        if (str_eq(step, "..")) {
            if (!len) return false;
            while (len && out->path[len - 1] != '/') --len;
            if (len) --len;
            continue;
        }
        if (len + step.len + 2 > sizeof(out->path)) return false;
        if (len) out->path[len++] = '/';
        for (usize k = 0; k < step.len; ++k) out->path[len++] = step.ptr[k];
    }
    out->path[len] = 0;
    usize mark = end;
    while (mark < link.len && link.ptr[mark] != '#') ++mark;
    if (mark >= link.len) return true;
    const Str heading(link.ptr + mark + 1, link.len - mark - 1);
    i64 line = 0;
    if (heading.len > 1 && heading.ptr[0] == 'L' && parse_i64(Str(heading.ptr + 1, heading.len - 1), &line) && line > 0 && line < 0x7FFFFFFF) out->line = static_cast<i32>(line - 1);
    else format(out->heading, sizeof(out->heading), "%s", heading);
    return true;
}

} // namespace orbit
