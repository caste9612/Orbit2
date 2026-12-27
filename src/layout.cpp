#include "layout.h"

#include <cmath>

namespace orbit {

namespace {

Arrangement in_columns(u32 count, u32 columns) {
    Arrangement a;
    a.columns = columns;
    for (u32 c = 0; c < columns; ++c) {
        const u32 last = columns - count % columns; // from here on they have one more
        a.in_column[c] = count / columns + (c >= last ? 1u : 0u);
    }
    return a;
}

} // namespace

Arrangement arrange(u32 count, f32 width, f32 height) {
    constexpr f32 k_wide = 460, k_tall = 240; // below these a chat is hard to read
    constexpr f32 k_shape = 1.3f;             // the width for a height that reads best
    constexpr f32 k_uneven = 0.2f;            // columns with as many each are easier to take in
    count = clamp(count, 1u, k_most_columns);
    Arrangement best;
    f32 best_worth = -1, best_away = 0;
    for (u32 columns = 1; columns <= count; ++columns) {
        const Arrangement a = in_columns(count, columns);
        const f32 w = max_of(width, 1.0f) / static_cast<f32>(columns), least = max_of(height, 1.0f) / static_cast<f32>(a.in_column[columns - 1]);
        const f32 worth = min_of(w / k_wide, 1.0f) * min_of(least / k_tall, 1.0f);
        f32 away = 0; // from that shape, one chat with another
        for (u32 c = 0; c < columns; ++c) {
            const f32 each = static_cast<f32>(a.in_column[c]);
            away += each * std::abs(std::log(w / (max_of(height, 1.0f) / each) / k_shape));
        }
        away = away / static_cast<f32>(count) + (count % columns != 0 ? k_uneven : 0.0f);
        if (worth > best_worth + 0.001f || (worth > best_worth - 0.001f && away < best_away)) {
            best = a;
            best_worth = worth;
            best_away = away;
        }
    }
    return best;
}

} // namespace orbit
