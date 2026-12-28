#include "celere/core/arena.h"
#include "lines_in.h"
#include "test.h"

using namespace celere;
using namespace orbit;

TEST(lines_in_goes_on_from_where_it_was_and_knows_another_file) {
    Scratch scratch;
    char path[900];
    format(path, sizeof(path), "%s/tests_lines_in.txt", os::exe_dir(scratch.arena)); // of this build: the others run at the same time
    u64 at = 0;
    u32 count = 0;
    const auto take = [&](Str) { ++count; };
    CHECK(os::file_write(path, "uno\ndue\ntr", 10));
    lines_in(path, &at, 0, take);
    CHECK(count == 2 && at == 8 && !file_is_another(path, at)); // half a line waits for its end
    CHECK(os::file_write(path, "uno\ndue\ntre\n", 12));
    lines_in(path, &at, 0, take);
    CHECK(count == 3 && at == 12 && !file_is_another(path, at));
    CHECK(os::file_write(path, "altro\n", 6));
    CHECK(file_is_another(path, at));

    std::atomic<bool> stop = true; // nobody waits for it: nothing is read
    at = count = 0;
    lines_in(path, &at, 0, take, &stop);
    CHECK(!count && !at);
    os::file_delete(path);
}
