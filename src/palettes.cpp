#include "palettes.h"

#include "celere/core/text.h"

#include <cmath>

namespace orbit {

const ReadyPalette k_ready[k_ready_palettes] = {
    {"celere", "Celere", {{0x141416, 0x18181A, 0x1F1F22, 0xDCDCE0, 0x94949C, 0xE5A13A}}},
    {"visual-studio", "Visual Studio", {{0x1E1E1E, 0x252526, 0x2D2D30, 0xDCDCDC, 0x9D9DA3, 0xE8A33D}}},
    {"night", "Notte", {{0x0E1320, 0x131929, 0x1A2135, 0xD5DCEB, 0x8A97B2, 0xF0B45A}}},
    {"wood", "Bosco", {{0x101612, 0x151C17, 0x1D261F, 0xD9E1D8, 0x8E9E91, 0xE3AC4C}}},
    {"light", "Chiaro", {{0xFFFFFF, 0xF5F5F7, 0xE9E9ED, 0x1E1E22, 0x5F5F69, 0xE59A1C}}},
};

namespace {

f32 light_of(u32 color) { // relative luminance, as WCAG has it
    const auto part = [](u32 v) {
        const f32 c = static_cast<f32>(v & 255) / 255.0f;
        return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * part(color >> 16) + 0.7152f * part(color >> 8) + 0.0722f * part(color);
}

// OKLCH: colours of the same `lightness` are as light as one another to the eye, whatever their hue. `hue` in degrees. A screen
// cannot show them all: such a one is made greyer until it can.
u32 from_oklch(f32 lightness, f32 chroma, f32 hue) {
    const f32 angle = hue * 0.01745329f;
    f32 rgb[3] = {};
    for (u32 tries = 0; tries < 40; ++tries, chroma *= 0.92f) {
        const f32 a = chroma * std::cos(angle), b = chroma * std::sin(angle);
        const f32 l = lightness + 0.3963377774f * a + 0.2158037573f * b, m = lightness - 0.1055613458f * a - 0.0638541728f * b, s = lightness - 0.0894841775f * a - 1.2914855480f * b;
        const f32 l3 = l * l * l, m3 = m * m * m, s3 = s * s * s;
        rgb[0] = 4.0767416621f * l3 - 3.3077115913f * m3 + 0.2309699292f * s3;
        rgb[1] = -1.2684380046f * l3 + 2.6097574011f * m3 - 0.3413193965f * s3;
        rgb[2] = -0.0041960863f * l3 - 0.7034186147f * m3 + 1.7076147010f * s3;
        constexpr f32 k_near = 0.0005f;
        if (min_of(rgb[0], min_of(rgb[1], rgb[2])) >= -k_near && max_of(rgb[0], max_of(rgb[1], rgb[2])) <= 1 + k_near) break;
    }
    u32 color = 0;
    for (const f32 linear : rgb) {
        const f32 v = clamp(linear, 0.0f, 1.0f);
        color = color << 8 | static_cast<u32>((v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1 / 2.4f) - 0.055f) * 255 + 0.5f);
    }
    return color;
}

i32 digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

} // namespace

bool operator==(const Palette& a, const Palette& b) {
    for (u32 i = 0; i < k_parts; ++i)
        if (a.of[i] != b.of[i]) return false;
    return true;
}

const Palette& look_colors(const LookChoice& l) { return l.mine ? l.own : k_ready[min_of(l.ready, k_ready_palettes - 1)].colors; }

void look_change(LookChoice* l, LookPart part, u32 color) {
    if (!l->mine) l->own = look_colors(*l);
    l->mine = l->has_mine = true;
    l->own.of[static_cast<u32>(part)] = color & 0xFFFFFFu;
}

bool palette_light(const Palette& p) { return light_of(p.of[static_cast<u32>(LookPart::Panel)]) > 0.2f; }

void palette_apply(const Palette& p, ui::Theme* t) {
    const ui::Theme as_it_comes = ui::theme_default();
    ui::Color* const colors[] = {&t->bg, &t->surface, &t->well, &t->control, &t->control_hover, &t->control_active, &t->border, &t->border_soft, &t->border_hot, &t->text, &t->text_muted,
                                 &t->text_disabled, &t->accent, &t->accent_hover, &t->accent_active, &t->accent_text, &t->selection, &t->popup, &t->popup_border, &t->scroll_thumb,
                                 &t->scroll_thumb_hot, &t->hatch, &t->ok, &t->error, &t->logo};
    const ui::Color* const from[] = {&as_it_comes.bg, &as_it_comes.surface, &as_it_comes.well, &as_it_comes.control, &as_it_comes.control_hover, &as_it_comes.control_active, &as_it_comes.border,
                                     &as_it_comes.border_soft, &as_it_comes.border_hot, &as_it_comes.text, &as_it_comes.text_muted, &as_it_comes.text_disabled, &as_it_comes.accent,
                                     &as_it_comes.accent_hover, &as_it_comes.accent_active, &as_it_comes.accent_text, &as_it_comes.selection, &as_it_comes.popup, &as_it_comes.popup_border,
                                     &as_it_comes.scroll_thumb, &as_it_comes.scroll_thumb_hot, &as_it_comes.hatch, &as_it_comes.ok, &as_it_comes.error, &as_it_comes.logo};
    static_assert(CELERE_ARRAY_COUNT(colors) == CELERE_ARRAY_COUNT(from));
    for (u32 i = 0; i < CELERE_ARRAY_COUNT(colors); ++i) *colors[i] = *from[i];
    if (p == k_ready[0].colors) return;

    const auto at = [&p](LookPart part) { return gfx::hex(p.of[static_cast<u32>(part)]); };
    const ui::Color panel = at(LookPart::Panel), text = at(LookPart::Text), white = gfx::hex(0xFFFFFF), black = gfx::hex(0);
    const auto towards_text = [&](f32 by) { return gfx::mix(panel, text, by); }; // as far as in the theme that comes
    const bool light = palette_light(p);
    t->bg = panel;
    t->surface = at(LookPart::Bar);
    t->well = at(LookPart::Ground);
    t->text = text;
    t->text_muted = at(LookPart::Muted);
    t->accent = at(LookPart::Waits);
    t->control = towards_text(0.09f);
    t->border_soft = towards_text(0.09f);
    t->control_hover = t->selection = towards_text(0.145f);
    t->control_active = towards_text(0.205f);
    t->border = towards_text(0.175f);
    t->border_hot = towards_text(0.31f);
    t->text_disabled = towards_text(0.44f);
    t->popup = light ? gfx::mix(panel, white, 0.6f) : towards_text(0.056f);
    t->popup_border = t->scroll_thumb = towards_text(0.255f);
    t->scroll_thumb_hot = towards_text(0.42f);
    t->hatch = towards_text(0.11f);
    t->logo = gfx::mix(text, light ? black : white, 0.35f);
    t->accent_hover = gfx::mix(t->accent, white, 0.17f);
    t->accent_active = gfx::mix(t->accent, black, 0.13f);
    const u32 waits = p.of[static_cast<u32>(LookPart::Waits)];
    t->accent_text = colors_apart(waits, 0x1A1204) >= colors_apart(waits, 0xFFFFFF) ? gfx::hex(0x1A1204) : white;
    if (light) {
        t->ok = gfx::hex(0x1B7A2A);
        t->error = gfx::hex(0xB3261E);
    }
}

f32 colors_apart(u32 a, u32 b) {
    const f32 x = light_of(a), y = light_of(b);
    return (max_of(x, y) + 0.05f) / (min_of(x, y) + 0.05f);
}

Reads palette_reads(const Palette& p, LookPart* worst) {
    Reads reads = Reads::Well;
    *worst = LookPart::Count;
    constexpr struct {
        LookPart words;
        f32 well, hardly;
    } k_words[] = {{LookPart::Text, 7.0f, 4.5f}, {LookPart::Muted, 4.3f, 3.0f}};
    for (const auto& w : k_words) {
        f32 least = 21;
        for (u32 ground = 0; ground <= static_cast<u32>(LookPart::Bar); ++ground) least = min_of(least, colors_apart(p.of[static_cast<u32>(w.words)], p.of[ground]));
        const Reads these = least >= w.well ? Reads::Well : least >= w.hardly ? Reads::Hardly : Reads::Not;
        if (these > reads) {
            reads = these;
            *worst = w.words;
        }
    }
    return reads;
}

u32 suggested(LookPart part, bool light, u32 column, u32 row) {
    const f32 down = static_cast<f32>(row) / static_cast<f32>(k_tones - 1); // the first row is the lightest
    struct Tones {
        f32 from, to, chroma;
    };
    constexpr Tones k_dark_ground = {0.31f, 0.14f, 0.028f}, k_light_ground = {0.99f, 0.89f, 0.018f}; // the grounds
    constexpr Tones k_on_dark = {0.97f, 0.85f, 0.035f}, k_on_light = {0.36f, 0.16f, 0.05f};
    constexpr Tones k_muted_on_dark = {0.8f, 0.64f, 0.035f}, k_muted_on_light = {0.55f, 0.4f, 0.04f};
    constexpr Tones k_waits = {0.86f, 0.58f, 0.15f};
    const Tones& t = part == LookPart::Text ? (light ? k_on_light : k_on_dark) : part == LookPart::Muted ? (light ? k_muted_on_light : k_muted_on_dark) : part == LookPart::Waits ? k_waits : light ? k_light_ground : k_dark_ground;
    constexpr f32 k_first = 20, k_step = 360.0f / static_cast<f32>(k_hues - 1); // a red
    if (light && !column && !row && part <= LookPart::Bar) return 0xFFFFFF; // paper
    return from_oklch(t.from + (t.to - t.from) * down, column ? t.chroma : 0, k_first + k_step * static_cast<f32>(column ? column - 1 : 0));
}

bool color_read(Str text, u32* color) {
    text = str_trim(text);
    if (text.len && text.ptr[0] == '#') text = str_part(text, 1);
    if (text.len != 6 && text.len != 3) return false;
    u32 value = 0;
    for (usize i = 0; i < text.len; ++i) {
        const i32 d = digit(text.ptr[i]);
        if (d < 0) return false;
        value = value << 4 | static_cast<u32>(d);
        if (text.len == 3) value = value << 4 | static_cast<u32>(d);
    }
    *color = value;
    return true;
}

usize look_write(const LookChoice& l, char* out, usize room) {
    usize at = 0;
    if (room) out[0] = 0;
    if (l.mine || l.ready) at += format(out + at, room - at, "theme %s\n", l.mine ? "mine" : k_ready[min_of(l.ready, k_ready_palettes - 1)].word);
    if (l.has_mine) {
        at += format(out + at, room - at, "colors");
        for (const u32 c : l.own.of) at += format(out + at, room - at, " %06x", c);
        at += format(out + at, room - at, "\n");
    }
    return at;
}

bool look_read(Str line, LookChoice* l) {
    if (str_begins(line, "colors ")) {
        Palette own;
        Str rest = str_part(line, 7);
        for (u32& c : own.of) {
            Str one;
            str_cut(rest, ' ', &one, &rest);
            if (!color_read(one, &c)) {
                l->mine = false; // it cannot be shown
                return true;
            }
        }
        l->own = own;
        l->has_mine = true;
        return true;
    }
    if (!str_begins(line, "theme ")) return false;
    const Str word = str_part(line, 6);
    l->mine = str_eq(word, "mine");
    for (u32 i = 0; i < k_ready_palettes; ++i)
        if (str_eq(word, k_ready[i].word)) l->ready = i;
    return true;
}

} // namespace orbit
