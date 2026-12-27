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

Arrangement arrange(u32 count, f32 width, f32 height, u32 columns_wanted) {
    constexpr f32 k_wide = 460, k_tall = 240; // below these a chat is hard to read
    constexpr f32 k_shape = 1.3f;             // the width for a height that reads best
    constexpr f32 k_uneven = 0.2f;            // columns with as many each are easier to take in
    count = clamp(count, 1u, k_most_columns);
    if (columns_wanted) return in_columns(count, min_of(columns_wanted, count));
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

i32 beside_in(const Arrangement& a, const f32* tall, u32 place, i32 across, i32 down) {
    const auto share = [tall](u32 i) { return tall && tall[i] > 0 ? tall[i] : 1.0f; };
    u32 column = 0, first = 0; // of its column
    while (column < a.columns && place >= first + a.in_column[column]) first += a.in_column[column++];
    if (column == a.columns) return -1;
    if (!across) {
        const i32 to = static_cast<i32>(place) + down;
        return to >= static_cast<i32>(first) && to < static_cast<i32>(first + a.in_column[column]) ? to : -1;
    }
    const i32 other = static_cast<i32>(column) + across;
    if (other < 0 || other >= static_cast<i32>(a.columns)) return -1;
    f32 all = 0, middle = 0;
    for (u32 i = first; i < first + a.in_column[column]; ++i) {
        if (i == place) middle = all + share(i) * 0.5f;
        all += share(i);
    }
    middle /= all;
    u32 to = 0;
    for (i32 c = 0; c < other; ++c) to += a.in_column[c];
    const u32 end = to + a.in_column[other];
    f32 sum = 0, reached = 0;
    for (u32 i = to; i < end; ++i) sum += share(i);
    for (; to + 1 < end; ++to) {
        reached += share(to) / sum;
        if (middle <= reached + 0.001f) break;
    }
    return static_cast<i32>(to);
}

} // namespace orbit
