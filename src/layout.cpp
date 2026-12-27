#include "layout.h"

namespace orbit {

Arrangement arrange(u32 count, f32 width, f32 height) {
    constexpr f32 k_wide = 440, k_tall = 240; // below these a chat is hard to read
    Arrangement best;
    f32 best_worth = -1;
    for (u32 rows = 1; rows <= max_of(count, 1u); ++rows) {
        const u32 in_row = max_of((count + rows - 1) / rows, 1u);
        if (rows > 1 && (rows - 1) * in_row >= count) continue; // a row would be empty
        const f32 worth = min_of(width / static_cast<f32>(in_row) / k_wide, 1.0f) * min_of(height / static_cast<f32>(rows) / k_tall, 1.0f);
        if (worth > best_worth + 0.001f) {
            best = {rows, in_row};
            best_worth = worth;
        }
    }
    return best;
}

} // namespace orbit
