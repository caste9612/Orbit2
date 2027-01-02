#include "open_ones.h"

#include "celere/core/arena.h"
#include "celere/core/parse.h"
#include "celere/platform/os.h"
#include "claude_files.h"
#include "patient.h"

namespace orbit {

bool note_read(const char* file, ClaudeNote* out) {
    for (u32 i = 0; i < 5; ++i) { // half of it is there, while it is being written
        if (i) os::sleep_ms(40);
        Scratch scratch;
        Str text;
        const os::FileRead read = os::file_read_patiently(file, scratch.arena, &text);
        if (read != os::FileRead::Whole) return false;
        if (claude_note_read(text, out)) return true;
    }
    return false;
}

u32 open_ones(const char* folder, OpenOne (&out)[k_most_open], bool* unsure) {
    Scratch scratch;
    u32 count = 0;
    if (unsure) *unsure = false;
    os::DirList list;
    if (list_patiently(folder, scratch.arena, &list) == os::FileRead::Held && unsure) *unsure = true;
    for (u32 i = 0; i < list.count && count < k_most_open; ++i) {
        const Str name = list.entries[i].name;
        i64 process = 0;
        if (name.len < 6 || !str_eq(Str(name.ptr + name.len - 5, 5), ".json") || parse_i64(Str(name.ptr, name.len - 5), &process) != name.len - 5) continue;
        char path[1000];
        format(path, sizeof(path), "%s/%s", folder, name);
        os::ProcessWatch watch = os::process_watch(static_cast<u32>(process));
        os::ProcessUse use;
        ClaudeNote note;
        const bool runs = os::process_use(watch, &use) && use.running, read = runs && note_read(path, &note);
        if (runs && !read && unsure) *unsure = true;
        if (read && note_is_of(note, use.started)) {
            format(out[count].session, sizeof(out[count].session), "%s", note.session);
            out[count++].process = static_cast<u32>(process);
        }
        os::process_unwatch(&watch);
    }
    return count;
}

} // namespace orbit
