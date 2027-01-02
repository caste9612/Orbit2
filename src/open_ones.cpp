#include "open_ones.h"

#include "celere/core/arena.h"
#include "celere/core/parse.h"
#include "celere/platform/os.h"
#include "claude_files.h"

namespace orbit {

u32 open_ones(const char* folder, OpenOne (&out)[k_most_open]) {
    Scratch scratch;
    u32 count = 0;
    const os::DirList list = os::dir_list(folder, scratch.arena);
    for (u32 i = 0; i < list.count && count < k_most_open; ++i) {
        const Str name = list.entries[i].name;
        i64 process = 0;
        if (name.len < 6 || !str_eq(Str(name.ptr + name.len - 5, 5), ".json") || parse_i64(Str(name.ptr, name.len - 5), &process) != name.len - 5) continue;
        char path[1000];
        format(path, sizeof(path), "%s/%s", folder, name);
        Str text;
        ClaudeNote note;
        if (!os::file_read(path, scratch.arena, &text) || !claude_note_read(text, &note)) continue;
        os::ProcessWatch watch = os::process_watch(static_cast<u32>(process));
        os::ProcessUse use;
        if (os::process_use(watch, &use) && use.running && note_is_of(note, use.started)) {
            format(out[count].session, sizeof(out[count].session), "%s", note.session);
            out[count++].process = static_cast<u32>(process);
        }
        os::process_unwatch(&watch);
    }
    return count;
}

} // namespace orbit
