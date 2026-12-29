#include "palettes.h"

#include "celere/core/parse.h"
#include "celere/core/text.h"
#include "test.h"

#include <cstdlib>

using namespace celere;
using namespace orbit;

namespace {
int away(ui::Color a, ui::Color b) { return max_of(std::abs(a.r - b.r), max_of(std::abs(a.g - b.g), std::abs(a.b - b.b))); }
} // namespace

TEST(palettes_that_are_ready_can_be_read) {
    for (const ReadyPalette& r : k_ready) {
        LookPart worst;
        CHECK(palette_reads(r.colors, &worst) == Reads::Well);
        ui::Theme t = ui::theme_default();
        palette_apply(r.colors, &t);
        const auto rgb = [](ui::Color c) { return static_cast<u32>(c.r) << 16 | static_cast<u32>(c.g) << 8 | c.b; };
        CHECK(colors_apart(rgb(t.accent_text), rgb(t.accent)) >= 4.5f); // "ti aspetta" is read too
        CHECK(colors_apart(rgb(t.text), rgb(t.popup)) >= 7 && colors_apart(rgb(t.text), rgb(t.selection)) >= 4.5f);
    }
    CHECK(palette_light(k_ready[4].colors) && !palette_light(k_ready[2].colors));
}

TEST(palettes_as_it_comes_nothing_changes) {
    ui::Theme t = ui::theme_default();
    const ui::Theme before = t;
    palette_apply(k_ready[2].colors, &t);
    CHECK(away(t.bg, before.bg) > 0);
    palette_apply(k_ready[0].colors, &t);
    CHECK(!away(t.bg, before.bg) && !away(t.control, before.control) && !away(t.border, before.border) && !away(t.popup, before.popup) && !away(t.logo, before.logo));
    // A small change of one colour leaves the others where they were, to the eye.
    Palette nearly = k_ready[0].colors;
    nearly.of[0] ^= 1;
    palette_apply(nearly, &t);
    const ui::Color pairs[][2] = {{t.control, before.control}, {t.control_hover, before.control_hover}, {t.control_active, before.control_active}, {t.border, before.border},
                                  {t.border_hot, before.border_hot}, {t.text_disabled, before.text_disabled}, {t.popup, before.popup}, {t.popup_border, before.popup_border},
                                  {t.scroll_thumb_hot, before.scroll_thumb_hot}, {t.hatch, before.hatch}, {t.logo, before.logo}, {t.accent_active, before.accent_active}};
    for (const auto& p : pairs) CHECK(away(p[0], p[1]) <= 10);
}

TEST(palettes_say_what_cannot_be_read) {
    CHECK(colors_apart(0, 0xFFFFFF) > 20.9f && colors_apart(0x777777, 0x777777) == 1);
    Palette p = k_ready[0].colors;
    LookPart worst;
    p.of[static_cast<u32>(LookPart::Text)] = 0x303034;
    CHECK(palette_reads(p, &worst) == Reads::Not && worst == LookPart::Text);
    p = k_ready[0].colors;
    p.of[static_cast<u32>(LookPart::Muted)] = 0x6E6E78;
    CHECK(palette_reads(p, &worst) == Reads::Hardly && worst == LookPart::Muted);
}

TEST(palettes_suggest_colours_that_suit) {
    for (u32 part = 0; part < k_parts; ++part)
        for (u32 light = 0; light < 2; ++light)
            for (u32 column = 0; column < k_hues; ++column)
                for (u32 row = 0; row < k_tones; ++row) {
                    const LookPart p = static_cast<LookPart>(part);
                    const f32 apart = colors_apart(suggested(p, light != 0, column, row), light ? 0xFFFFFFu : 0x000000u);
                    if (p <= LookPart::Bar) CHECK(apart < 1.9f); // a ground stays a ground
                    if (p == LookPart::Text) CHECK(apart > 9);
                }
    const u32 grey = suggested(LookPart::Ground, false, 0, 2), red = suggested(LookPart::Waits, false, 1, 2), green = suggested(LookPart::Waits, false, 5, 2), blue = suggested(LookPart::Waits, false, 9, 2);
    CHECK((grey >> 16) == (grey & 255));
    const auto most = [](u32 c, u32 shift) { // that part is the strongest
        const u32 it = (c >> shift) & 255;
        return it > ((c >> ((shift + 8) % 24)) & 255) && it > ((c >> ((shift + 16) % 24)) & 255);
    };
    CHECK(most(red, 16) && most(green, 8) && most(blue, 0));
}

TEST(palettes_come_back_as_they_were_written) {
    char text[200];
    LookChoice l;
    CHECK(!look_write(l, text, sizeof(text)));
    l.ready = 2;
    CHECK(str_eq(Str(text, look_write(l, text, sizeof(text))), "theme night\n"));
    look_change(&l, LookPart::Waits, 0xFF0080);
    CHECK(l.mine && l.own.of[0] == k_ready[2].colors.of[0]); // from the one it was
    look_write(l, text, sizeof(text));
    LookChoice back;
    Str rest = text;
    for (Str line; next_line(&rest, &line);) CHECK(look_read(line, &back));
    CHECK(back.mine && back.has_mine && back.own == l.own && look_colors(back) == l.own);
    back.mine = false;
    CHECK(look_colors(back) == k_ready[0].colors);
    CHECK(look_read("theme of tomorrow", &back) && !back.mine && look_read("colors 1 2 3", &back) && back.own == l.own);
    CHECK(!look_read("lines wrapped", &back));
    u32 c = 0;
    CHECK(color_read(" #1a2B3c", &c) && c == 0x1A2B3C && color_read("abc", &c) && c == 0xAABBCC);
    CHECK(!color_read("#12345", &c) && !color_read("gggggg", &c) && !color_read("", &c) && c == 0xAABBCC);
}
