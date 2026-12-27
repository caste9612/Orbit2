#include "layout.h"
#include "test.h"

using namespace celere;
using namespace orbit;

TEST(chats_side_by_side_while_they_are_wide_enough) {
    CHECK(arrange(1, 1500, 860).rows == 1);
    CHECK(arrange(2, 1500, 860).rows == 1 && arrange(2, 1500, 860).in_row == 2);
    CHECK(arrange(3, 1500, 860).rows == 1);
    CHECK(arrange(4, 1500, 860).rows == 2 && arrange(4, 1500, 860).in_row == 2);
    CHECK(arrange(6, 1500, 860).rows == 2 && arrange(6, 1500, 860).in_row == 3);
    CHECK(arrange(2, 640, 860).rows == 2);
    CHECK(arrange(4, 3800, 2000).rows == 1);
}

TEST(every_chat_has_a_place_and_no_row_is_empty) {
    for (u32 count = 1; count <= 6; ++count)
        for (f32 width = 100; width < 4000; width += 90)
            for (f32 height = 80; height < 2200; height += 130) {
                const Arrangement a = arrange(count, width, height);
                CHECK(a.rows * a.in_row >= count);
                CHECK((a.rows - 1) * a.in_row < count);
            }
    CHECK(arrange(0, 1000, 800).rows == 1);
}
