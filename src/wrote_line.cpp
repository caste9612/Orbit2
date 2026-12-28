#include "wrote.h"

#include "talk_line.h"

#include "celere/core/json.h"

namespace orbit {

void wrote_line(Str line, void* user, TakeFile take) {
    // Most lines say nothing of this, and some are of megabytes: a look at them before they are read.
    Str result;
    if (!str_has(line, "\"toolUseResult\"") || !json_member(line, "toolUseResult", &result) || !result.len || result.ptr[0] != '{') return;
    Scratch scratch;
    const i64 when = unix_time(json_string(line, "timestamp"));
    Str patch, diff, paths, path;
    if (json_member(result, "structuredPatch", &patch)) {
        path = json_string(result, "filePath", scratch.arena);
        if (path.len) take(user, path, when);
    }
    if (!json_member(result, "bashEditDiff", &diff) || !json_member(diff, "changedFiles", &paths)) return;
    while (json_next(&paths, &path)) { // by a command
        if (const Str whole = json_unescaped(path, scratch.arena); whole.len) take(user, whole, when);
    }
}

} // namespace orbit
