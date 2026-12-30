#include "signs.h"

#include "clock.h"

#include <cmath>

namespace orbit {
namespace {

constexpr u32 k_on_dark[] = {0x6FA8E0, 0x58B3AB, 0x7DBB6E, 0xA98BD9, 0xD2776A, 0xD58BB4, 0x8FA9B8, 0xB5B36A};
constexpr u32 k_on_light[] = {0x1F5FA8, 0x0B7670, 0x2B7A30, 0x6A45A8, 0xA8382B, 0xA0407A, 0x44606F, 0x6B6A14};

bool light_ground() {
    const ui::Color c = ui::theme().bg;
    return c.r + c.g + c.b > 384;
}

constexpr u32 k_places = 8; // of the piece around the ring: the corners, and half way between them

struct Working {
    u32 step;
    ui::Color lit;
};

// The sign of the program (paint_sign), small: the ring is faint, in the same colour, and open where the piece is; the piece goes around. In whole pixels.
void paint_working(void* user, gfx::DrawList* list, ui::Rect r) {
    const Working w = *static_cast<const Working*>(user);
    const f32 left = std::round(r.x0), top = std::round(r.y0), tall = std::round(gfx::rect_h(r)), bar = max_of(1.0f, std::floor(tall / 6.0f)), gap = max_of(1.0f, std::floor(tall / 12.0f)), piece = bar + 2 * std::floor(tall / 12.0f);
    const f32 wide = std::round(tall * (160.0f / 156.0f));
    // Where the piece is, before the slant. It stands on the ring, and out of it by as much as it is thicker.
    constexpr u8 k_across[k_places] = {2, 2, 2, 1, 0, 0, 0, 1}, k_down[k_places] = {0, 1, 2, 2, 2, 1, 0, 0}; // from the corner where the sign has it
    const f32 x = std::round((wide - piece) * 0.5f * k_across[w.step]), y = std::round((tall - piece) * 0.5f * k_down[w.step]);
    const auto put = [&](f32 x0, f32 y0, f32 x1, f32 y1, ui::Color color) {
        if (x1 <= x0 || y1 <= y0) return;
        const f32 lean = (tall - y1) * ui::k_slant;
        gfx::draw_skew(list, ui::Rect{left + x0 + lean, top + y0, left + x1 + lean, top + y1}, (y1 - y0) * ui::k_slant, color);
    };
    const ui::Rect hole{x - gap, y - gap, x + piece + gap, y + piece + gap};
    const ui::Color faint = gfx::fade(w.lit, 0.42f);
    const ui::Rect sides[4] = {{0, 0, wide, bar}, {0, tall - bar, wide, tall}, {0, bar, bar, tall - bar}, {wide - bar, bar, wide, tall - bar}};
    for (const ui::Rect& s : sides) { // of each, what is not in the hole: before it, and after
        const bool lies = gfx::rect_w(s) > gfx::rect_h(s), met = s.x0 < hole.x1 && s.x1 > hole.x0 && s.y0 < hole.y1 && s.y1 > hole.y0;
        if (!met) put(s.x0, s.y0, s.x1, s.y1, faint);
        else if (lies) put(s.x0, s.y0, hole.x0, s.y1, faint), put(hole.x1, s.y0, s.x1, s.y1, faint);
        else put(s.x0, s.y0, s.x1, hole.y0, faint), put(s.x0, hole.y1, s.x1, s.y1, faint);
    }
    put(x, y, x + piece, y + piece, w.lit);
}

struct Kind {
    const char* end;  // of the name, in lower case
    const char* sign; // null: an icon
    ui::Icon icon;
    u32 color;
};
constexpr Kind k_kinds[] = {
    {".cpp", "C+", {}, 0x5B9BD5}, {".cc", "C+", {}, 0x5B9BD5},   {".cxx", "C+", {}, 0x5B9BD5},  {".c", "C", {}, 0x5B9BD5},    {".h", "H", {}, 0xA98BD9},
    {".hpp", "H", {}, 0xA98BD9},  {".cs", "C#", {}, 0x7DBB6E},   {".ino", "C+", {}, 0x58B3AB},  {".js", "JS", {}, 0xD8B45A},  {".mjs", "JS", {}, 0xD8B45A},
    {".jsx", "JS", {}, 0xD8B45A}, {".ts", "TS", {}, 0x5B9BD5},   {".tsx", "TS", {}, 0x5B9BD5},  {".svelte", "S", {}, 0xE0714F}, {".vue", "V", {}, 0x7DBB6E},
    {".py", "PY", {}, 0x6FA8DC},  {".rs", "RS", {}, 0xD9805C},   {".go", "GO", {}, 0x58B3AB},   {".java", "J", {}, 0xD2776A},  {".html", "<>", {}, 0xD9805C},
    {".xml", "<>", {}, 0x9A9AA2}, {".xaml", "<>", {}, 0xA98BD9}, {".css", "#", {}, 0x7FB4F5},   {".scss", "#", {}, 0xD58BB4},  {".json", "{}", {}, 0xD8B45A},
    {".jsonl", "{}", {}, 0xD8B45A}, {".yml", "{}", {}, 0xD2776A}, {".yaml", "{}", {}, 0xD2776A}, {".toml", "{}", {}, 0x9A9AA2}, {".sql", "DB", {}, 0xD58BB4},
    {".md", "M", {}, 0x7FA6B8},   {".txt", "T", {}, 0x94949C},   {".ps1", ">_", {}, 0x6FA8DC},  {".psd1", ">_", {}, 0x6FA8DC}, {".psm1", ">_", {}, 0x6FA8DC},
    {".sh", ">_", {}, 0x7DBB6E},  {".bat", ">_", {}, 0x94949C},  {".cmd", ">_", {}, 0x94949C},  {".sln", "VS", {}, 0xA98BD9},  {".slnx", "VS", {}, 0xA98BD9},
    {".csproj", "VS", {}, 0xA98BD9}, {".cmake", "CM", {}, 0x7DBB6E}, {"cmakelists.txt", "CM", {}, 0x7DBB6E},
    {".razor", "@", {}, 0xA98BD9}, {".cshtml", "@", {}, 0xA98BD9}, {".astro", "A", {}, 0xE0714F}, {".lua", "LU", {}, 0x6FA8DC},
    {".ini", "{}", {}, 0x9A9AA2}, {".conf", "{}", {}, 0x9A9AA2}, {".editorconfig", "{}", {}, 0x9A9AA2}, {"dockerfile", ">_", {}, 0x6FA8DC},
    {".hlsl", "FX", {}, 0xD58BB4}, {".metal", "FX", {}, 0xD58BB4}, {".cu", "CU", {}, 0x7DBB6E}, {".cuh", "CU", {}, 0x7DBB6E},
    {".png", nullptr, ui::Icon::Image, 0x6BC4B4}, {".jpg", nullptr, ui::Icon::Image, 0x6BC4B4}, {".jpeg", nullptr, ui::Icon::Image, 0x6BC4B4},
    {".gif", nullptr, ui::Icon::Image, 0x6BC4B4}, {".webp", nullptr, ui::Icon::Image, 0x6BC4B4}, {".svg", nullptr, ui::Icon::Image, 0x6BC4B4},
    {".ico", nullptr, ui::Icon::Image, 0x6BC4B4}, {".bmp", nullptr, ui::Icon::Image, 0x6BC4B4}, {".tif", nullptr, ui::Icon::Image, 0x6BC4B4},
    {".gitignore", nullptr, ui::Icon::Branch, 0xD9805C}, {".gitmodules", nullptr, ui::Icon::Branch, 0xD9805C}, {".gitattributes", nullptr, ui::Icon::Branch, 0xD9805C},
};

const Kind* kind_of(Str name) {
    const Kind* best = nullptr;
    usize longest = 0;
    for (const Kind& k : k_kinds) {
        const Str end = k.end;
        if (end.len > name.len || end.len <= longest) continue;
        if (end.ptr[0] != '.' && end.len != name.len) continue; // a whole name
        bool same = true;
        for (usize i = 0; i < end.len && same; ++i) {
            const char c = name.ptr[name.len - end.len + i];
            same = (c >= 'A' && c <= 'Z' ? c + 32 : c) == end.ptr[i];
        }
        if (same) {
            best = &k;
            longest = end.len;
        }
    }
    return best;
}

void paint_sign(void* user, gfx::DrawList* list, ui::Rect r) { // on whole pixels: the measures are those of the icon, whose sign is 156 tall; small, it is thinner rather than thicker
    const ui::Color color = *static_cast<const ui::Color*>(user);
    const auto whole = [](f32 v) { return static_cast<f32>(static_cast<i32>(v + 0.5f)); };
    const f32 x = whole(r.x0), y = whole(r.y0), tall = whole(gfx::rect_h(r)), k = tall / 156.0f;
    const f32 wide = whole(160 * k), bar = max_of(2.0f, static_cast<f32>(static_cast<i32>(42 * k))), gap = max_of(1.0f, whole(13 * k)), moon = bar + whole(6 * k);
    const auto piece = [&](f32 x0, f32 y0, f32 w, f32 h) {
        const f32 left = x + x0 + (tall - y0 - h) * ui::k_slant;
        gfx::draw_skew(list, ui::Rect{left, y + y0, left + w, y + y0 + h}, h * ui::k_slant, color);
    };
    piece(0, 0, wide - moon - gap, bar);
    piece(0, bar, bar, tall - 2 * bar);
    piece(0, tall - bar, wide, bar);
    piece(wide - bar, moon + gap, bar, tall - bar - moon - gap);
    piece(wide - moon, 0, moon, moon);
}

} // namespace

// The colors of data stay as they are in a contrast theme: on a light ground they are made darker, to be read.
ui::Color added_color() { return light_ground() ? gfx::hex(0x1B6B22) : ui::theme().data_green; }
ui::Color removed_color() { return light_ground() ? gfx::hex(0xA3241B) : ui::theme().data_red; }

void orbit_sign(f32 height, ui::Color color) {
    ui::Color* kept = static_cast<ui::Color*>(ui::frame_alloc(sizeof(ui::Color), alignof(ui::Color)));
    *kept = color;
    ui::Style place;
    place.w = ui::px(height * (160.0f / 156.0f + ui::k_slant));
    place.h = ui::px(height);
    ui::canvas(place, paint_sign, kept, 0, "orbit_sign");
}

// Those of Visual Studio 2026, dark and light, as its own themes have them.
ui::CodeColors code_colors() {
    const auto c = [](u32 rgb) { return gfx::hex(rgb); };
    ui::CodeColors code;
    if (ui::theme().contrast) return code; // the few colours the user has chosen in Windows: by tone and weight
    const bool light = light_ground();
    code.keyword = c(light ? 0x0000FF : 0x569CD6);
    code.comment = c(light ? 0x008000 : 0x57A64A);
    code.string = c(light ? 0xA31515 : 0xD69D85);
    code.number = c(light ? 0x000000 : 0xB5CEA8);
    code.type = c(light ? 0x2B91AF : 0x4EC9B0);
    code.name = c(light ? 0x74531F : 0xDCDCAA);
    code.attribute = c(light ? 0xE50000 : 0x9CDCFE);
    code.flow = c(light ? 0x8F08C4 : 0xD8A0DF);
    code.directive = c(light ? 0x808080 : 0x9B9B9B);
    code.local = c(light ? 0x1F377F : 0x9CDCFE);
    return code;
}

ui::Color repo_color(u32 which) { return gfx::hex(light_ground() ? k_on_light[which % CELERE_ARRAY_COUNT(k_on_light)] : k_on_dark[which % CELERE_ARRAY_COUNT(k_on_dark)]); }

Str works_words(const Trials& trials) {
    const Trial* last;
    const Works w = trials_say(trials, &last);
    const bool test = last == &trials.test;
    switch (w) {
    case Works::Unsaid: return {};
    case Works::Yes: return test ? "Tests passed" : "Build OK"; // to be built is not yet to be tried
    case Works::Again: return "Da riprovare";
    case Works::No: return test ? "Tests failed" : "Build failed";
    }
    return {};
}

void works_sign(const Trials& trials, bool in_words, bool tells) {
    const Trial* last;
    const Works w = trials_say(trials, &last);
    if (w == Works::Unsaid) return;
    const ui::Theme& t = ui::theme();
    const ui::Color color = w == Works::Yes ? added_color() : w == Works::No ? removed_color() : t.text_muted;
    ui::Style pair;
    pair.dir = ui::Dir::Row;
    pair.gap = 6;
    pair.cross = ui::Align::Center;
    const u64 id = ui::make_id("works_sign");
    if (tells) {
        char time[40], tip[200];
        time_ago(last->ended, time);
        format(tip, sizeof(tip), "%s%s%s%s", last->name, time[0] ? " \xC2\xB7 " : "", time, w == Works::Again ? ", poi ha scritto altro" : "");
        ui::interact(id);
        ui::tooltip(ui::frame_str(tip));
    }
    ui::begin(pair, id, "works_sign");
    if (w == Works::Again) { // a ring that is open all around: it has to be filled again
        ui::Color* kept = static_cast<ui::Color*>(ui::frame_alloc(sizeof(ui::Color), alignof(ui::Color)));
        *kept = color;
        ui::Style place;
        place.w = place.h = ui::px(14);
        ui::canvas(place, [](void* user, gfx::DrawList* list, ui::Rect r) {
            constexpr u32 k_pieces = 7, k_steps = 4;
            const f32 k = gfx::rect_h(r) / 16.0f, x = (r.x0 + r.x1) * 0.5f, y = (r.y0 + r.y1) * 0.5f, round = 5.4f * k;
            for (u32 i = 0; i < k_pieces * k_steps; ++i) {
                if (i % k_steps >= k_steps / 2) continue;
                const f32 step = 6.283185f / (k_pieces * k_steps), a = static_cast<f32>(i) * step - 1.570796f, b = a + step;
                gfx::draw_line(list, x + std::cos(a) * round, y + std::sin(a) * round, x + std::cos(b) * round, y + std::sin(b) * round, 1.5f * k, *static_cast<const ui::Color*>(user));
            }
        }, kept, 0, "again");
    } else {
        ui::icon(w == Works::Yes ? ui::Icon::Check : ui::Icon::Close, color, 14);
    }
    const Str words = works_words(trials);
    if (in_words) {
        ui::TextStyle said = ui::status_style();
        said.color = color;
        if (w == Works::No) said.font = t.font_medium;
        ui::text(words, said);
    } else {
        ui::access_describe(AccessRole::Text, words);
    }
    ui::end();
}

void takes_veil(ui::Color color) {
    ui::Style veil;
    veil.floating = true;
    veil.w = veil.h = ui::pct(100);
    veil.bg = gfx::fade(color, 0.22f);
    veil.border = 1.5f;
    veil.border_color = color;
    ui::box(veil, 0, "veil");
}

bool clicked_twice(u64 id) {
    static u64 before = 0;
    static f64 when = -1;
    const bool twice = before == id && ui::now() - when < 0.5;
    before = twice ? 0 : id; // a third one begins again
    when = ui::now();
    return twice;
}

void waiting_plate(u32 how_many, bool in_words) {
    const ui::Theme& t = ui::theme();
    ui::Style plate;
    plate.h = ui::px(17);
    plate.pad = ui::pad(7, 0);
    plate.cross = plate.main = ui::Align::Center;
    plate.bg = t.accent;
    plate.radius = t.radius;
    ui::begin(plate, 0, "waiting");
    ui::TextStyle words;
    words.size = 11;
    words.font = t.font_medium;
    words.color = t.accent_text;
    if (!in_words) ui::textf(words, "%u", how_many);
    else if (how_many > 1) ui::textf(words, "%u ti aspettano", how_many);
    else ui::text("ti aspetta", words);
    ui::end();
}

void shell_sign() { ui::icon(ui::Icon::Terminal, ui::theme().text_muted, 14); }

void opens_sign(ui::Color color) {
    ui::Color* kept = static_cast<ui::Color*>(ui::frame_alloc(sizeof(ui::Color), alignof(ui::Color)));
    *kept = color;
    ui::Style place;
    place.w = place.h = ui::px(8);
    ui::canvas(place, [](void* user, gfx::DrawList* list, ui::Rect r) {
        const f32 k = gfx::rect_w(r) / 8.0f, middle = (r.x0 + r.x1) * 0.5f, low = r.y0 + 5.5f * k;
        gfx::draw_line(list, middle - 3 * k, low - 3 * k, middle, low, 1.3f * k, *static_cast<const ui::Color*>(user));
        gfx::draw_line(list, middle, low, middle + 3 * k, low - 3 * k, 1.3f * k, *static_cast<const ui::Color*>(user));
    }, kept, 0, "opens");
}

void working_sign(ui::Color lit) { // eight times a second, and not at every frame of the screen
    Working* w = static_cast<Working*>(ui::frame_alloc(sizeof(Working), alignof(Working)));
    *w = {app::capturing() ? 0 : static_cast<u32>(static_cast<u64>(ui::now() * k_places) % k_places), lit};
    ui::Style place;
    place.w = ui::px(16);
    place.h = ui::px(12);
    ui::canvas(place, paint_working, w, 0, "working");
    ui::request_frame_in(1.0f / k_places);
}

void live_sign(ui::Color lit) { // as often as the one above
    constexpr f32 k_strength[4] = {1.0f, 0.75f, 0.45f, 0.75f};
    ui::Style dot;
    dot.w = dot.h = ui::px(8);
    dot.radius = 4;
    dot.bg = gfx::fade(lit, k_strength[app::capturing() ? 0 : static_cast<u32>(static_cast<u64>(ui::now() * 4.0) % 4)]);
    ui::box(dot, 0, "live");
    ui::request_frame_in(0.25f);
}

bool tick(Str label, bool* value, bool words) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id(label);
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.h = ui::px(24);
    row.gap = 9;
    row.cross = ui::Align::Center;
    ui::begin(row, id, "tick");
    ui::access_describe(AccessRole::CheckBox, label, {}, static_cast<u16>(*value ? Access_Checked : 0));
    ui::Style square;
    square.w = square.h = ui::px(16);
    square.main = square.cross = ui::Align::Center;
    square.radius = t.radius;
    square.bg = s.hovered ? t.control_hover : t.control;
    square.border = 1;
    square.border_color = gfx::mix(t.border, t.text_muted, s.hovered || *value ? 1.0f : 0.4f);
    square.ring = f.visible ? ui::Ring::Outside : ui::Ring::None;
    ui::begin(square, 0, "square");
    if (*value) ui::icon(ui::Icon::Check, t.text, 12);
    ui::end();
    if (words) ui::text(label);
    ui::end();
    const bool turned = s.clicked || (f.keys && (ui::key_struck(Key::Space) || ui::key_struck(Key::Enter)));
    if (turned) *value = !*value;
    return turned;
}

bool icon_tick(ui::Icon icon, Str name, bool on) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id(name);
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    const f32 hot = ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f);
    ui::Style place;
    place.w = ui::px(t.control_height + 2);
    place.h = ui::px(t.control_height);
    place.main = place.cross = ui::Align::Center;
    place.radius = t.radius;
    place.bg = gfx::fade(on && !s.hovered ? t.control : t.control_hover, on ? 1.0f : hot);
    place.ring = f.visible ? ui::Ring::Outside : ui::Ring::None;
    ui::begin(place, id, "icon_tick");
    ui::access_describe(AccessRole::Button, name, {}, on ? Access_Checked : 0);
    ui::icon(icon, on ? t.text : gfx::mix(t.text_muted, t.text, hot));
    ui::end();
    if (s.hovered) ui::set_cursor(Cursor::Hand);
    return s.clicked || (f.keys && (ui::key_struck(Key::Enter) || ui::key_struck(Key::Space)));
}
bool page_tab(Str label, bool chosen, ui::Color color) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id(label);
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::Style tab;
    tab.h = ui::grow();
    tab.main = ui::Align::Center;
    tab.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(tab, id, "page_tab");
    ui::access_describe(AccessRole::TabItem, label, {}, static_cast<u16>(chosen ? Access_Selected : 0));
    ui::TextStyle words;
    if (chosen) words.font = t.font_medium;
    words.color = chosen ? t.text : gfx::mix(t.text_muted, t.text, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    ui::text(label, words);
    if (chosen) {
        ui::Style line;
        line.floating = true;
        line.anchor_y = line.pivot_y = 1;
        line.w = ui::pct(100);
        line.h = ui::px(2);
        line.bg = color;
        ui::box(line, 0, "chosen");
    }
    ui::end();
    return s.clicked || (f.keys && ui::key_struck(Key::Enter));
}

void line_counts(u32 added, u32 removed) {
    if (!added && !removed) return;
    const ui::Theme& t = ui::theme();
    ui::Style pair;
    pair.dir = ui::Dir::Row;
    pair.gap = 7;
    ui::begin(pair, 0, "line_counts");
    ui::TextStyle number;
    number.font = t.font_mono;
    number.size = 11;
    number.color = added_color();
    if (added) ui::textf(number, "+%u", added);
    number.color = removed_color();
    if (removed) ui::textf(number, "\xE2\x88\x92%u", removed);
    ui::end();
}

void file_sign(Str name, bool faint) {
    const Kind* k = kind_of(name);
    const f32 strength = faint ? 0.5f : 1.0f;
    if (!k) {
        ui::icon(ui::Icon::File, gfx::fade(ui::theme().text_muted, strength));
        return;
    }
    const ui::Color color = gfx::fade(light_ground() ? gfx::mix(gfx::hex(k->color), gfx::hex(0), 0.45f) : gfx::hex(k->color), strength);
    if (!k->sign) {
        ui::icon(k->icon, color);
        return;
    }
    ui::Style place;
    place.w = place.h = ui::px(16);
    place.main = place.cross = ui::Align::Center;
    ui::begin(place, 0, "file_sign");
    ui::TextStyle letters;
    letters.font = ui::theme().font_mono;
    letters.size = 10;
    letters.color = color;
    ui::text(k->sign, letters);
    ui::end();
}

} // namespace orbit
