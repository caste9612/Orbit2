#include "git_start.h"

namespace orbit {

os::Command* git_start(const char* folder, const char* arguments) {
    char line[1000];
    format(line, sizeof(line), "git.exe --no-optional-locks -c core.quotePath=false %s", arguments);
    os::CommandStart start;
    start.folder = folder;
    start.wake = [](void*) { app::request_frame(); };
    return os::command_start(line, start);
}

} // namespace orbit
