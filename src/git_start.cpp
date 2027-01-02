#include "git_start.h"

#include "celere/core/text.h"

namespace orbit {

os::Command* git_start(const char* folder, const char* arguments) {
    char line[2600];
    format(line, sizeof(line), "git.exe --no-optional-locks -c core.quotePath=false %s", arguments);
    os::CommandStart start;
    start.folder = folder;
    start.wake = [](void*) { app::request_frame(); };
    return os::command_start(line, start);
}

bool git_is_around(Str folder) {
    Scratch scratch;
    while (folder.len) {
        if (os::path_kind(push_strf(scratch.arena, "%s/.git", folder).ptr) != os::PathKind::None) return true;
        const Str above = path_folder(folder);
        if (above.len >= folder.len) return false; // the folder of a disk is itself
        folder = above;
    }
    return false;
}

} // namespace orbit
