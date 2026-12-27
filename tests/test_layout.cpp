#include "layout.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {
bool is(const Arrangement& a, u32 first, u32 second = 0, u32 third = 0) {
    const u32 wanted[3] = {first, second, third};
    for (u32 i = 0; i < 3; ++i)
        if ((i < a.columns ? a.in_column[i] : 0) != wanted[i]) return false;
    return a.columns <= 3;
}
} // namespace

TEST(chats_go_where_they_can_be_read) {
    CHECK(is(arrange(1, 1640, 800), 1));
    CHECK(is(arrange(2, 1640, 800), 1, 1) && is(arrange(2, 980, 640), 1, 1));
    CHECK(is(arrange(3, 1640, 800), 1, 2) && is(arrange(3, 980, 640), 1, 2)); // the large one, and two beside it
    CHECK(is(arrange(4, 1640, 800), 2, 2));
    CHECK(is(arrange(5, 1640, 800), 1, 2, 2) && is(arrange(6, 1640, 800), 2, 2, 2));
    CHECK(is(arrange(2, 480, 860), 2));
    CHECK(is(arrange(3, 3800, 1400), 1, 1, 1));
}

TEST(every_chat_has_a_place_and_no_column_is_empty) {
    for (u32 count = 1; count <= 6; ++count)
        for (f32 width = 0; width < 4000; width += 90)
            for (f32 height = 0; height < 2200; height += 130) {
                const Arrangement a = arrange(count, width, height);
                u32 places = 0;
                for (u32 c = 0; c < a.columns; ++c) {
                    CHECK(a.in_column[c] > 0);
                    places += a.in_column[c];
                }
                CHECK(places == count);
            }
    CHECK(arrange(0, 1000, 800).columns == 1);
    // As the user wants them, however little room there is.
    CHECK(is(arrange(2, 480, 860, k_beside_all), 1, 1) && is(arrange(3, 480, 860, k_beside_all), 1, 1, 1));
    CHECK(is(arrange(2, 1640, 800, 1), 2) && is(arrange(4, 3800, 400, 2), 2, 2) && is(arrange(1, 1640, 800, 2), 1));
}

TEST(one_goes_from_a_chat_to_the_one_beside_it) {
    const Arrangement a = arrange(5, 1640, 800); // 0 | 1 2 | 3 4
    CHECK(beside_in(a, nullptr, 0, 1, 0) == 1 && beside_in(a, nullptr, 0, -1, 0) == -1 && beside_in(a, nullptr, 0, 0, 1) == -1);
    CHECK(beside_in(a, nullptr, 2, 1, 0) == 4 && beside_in(a, nullptr, 1, 1, 0) == 3 && beside_in(a, nullptr, 2, -1, 0) == 0);
    CHECK(beside_in(a, nullptr, 1, 0, 1) == 2 && beside_in(a, nullptr, 2, 0, 1) == -1 && beside_in(a, nullptr, 4, 1, 0) == -1);
    const f32 tall[6] = {1, 0.4f, 1.6f, 1.5f, 0.5f, 1}; // the second column has a small one above, the third a large one
    CHECK(beside_in(a, tall, 1, 1, 0) == 3 && beside_in(a, tall, 2, 1, 0) == 3 && beside_in(a, tall, 4, -1, 0) == 2);
    CHECK(beside_in(a, nullptr, 9, 1, 0) == -1);
}
