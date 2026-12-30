#include "cursor_page.h"

#include "signs.h"

#include <cstring>

namespace orbit {
namespace {

constexpr f32 k_names_wide = 112;
constexpr Str k_try = "Prova il cursore##try";
char g_try[600] = "Prova qui: scrivi qualcosa,\npoi salta con le frecce, Inizio e Fine.\n"; // it is not kept

// One thing, and what it can be.
template<class T, usize N> bool choice(Str name, T* value, const char* const (&items)[N], bool enabled = true) {
    static_assert(N == static_cast<usize>(T::Count));
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.cross = ui::Align::Center;
    ui::begin(row, 0, "choice");
    ui::Style left;
    left.w = ui::px(k_names_wide - 24);
    ui::begin(left, 0, "name");
    ui::text(name, ui::status_style());
    ui::end();
    int index = static_cast<int>(*value);
    ui::begin_disabled(!enabled);
    const bool changed = ui::segmented(name, &index, items, static_cast<int>(N));
    ui::end_disabled();
    ui::end();
    if (changed) *value = static_cast<T>(index);
    return changed;
}

} // namespace

ui::CaretLook caret_of(const CursorChoice& cursor, ui::Color repo) {
    const CursorMoves& m = cursor.moves;
    constexpr ui::CaretShape k_shapes[] = {ui::CaretShape::Bar, ui::CaretShape::Bar, ui::CaretShape::Bar, ui::CaretShape::Block, ui::CaretShape::Outline, ui::CaretShape::Underline};
    constexpr f32 k_widths[] = {1, 2, 3.5f, 0, 0, 0}, k_lengths[] = {0.4f, 0.8f, 1.3f};
    constexpr ui::CaretBlink k_blinks[] = {ui::CaretBlink::None, ui::CaretBlink::Hard, ui::CaretBlink::Smooth, ui::CaretBlink::Stretch};
    constexpr ui::CaretTrail k_trails[] = {ui::CaretTrail::None, ui::CaretTrail::Arc, ui::CaretTrail::Comet, ui::CaretTrail::Elastic, ui::CaretTrail::Blaze};
    ui::CaretLook look;
    look.shape = k_shapes[static_cast<u32>(cursor.shape)];
    look.width = k_widths[static_cast<u32>(cursor.shape)];
    if (cursor.color == CursorColor::Repo) look.color = repo;
    if (cursor.color == CursorColor::Text) look.color = ui::theme().text;
    if (cursor.color == CursorColor::Mix) {
        look.color = ui::theme().accent;
        look.middle = gfx::hex(0xE070AA);
        look.low = gfx::hex(0x6FA8E0);
    }
    look.blink = k_blinks[static_cast<u32>(m.blink)];
    look.trail = k_trails[static_cast<u32>(m.trail)];
    look.trail_length = k_lengths[static_cast<u32>(m.length)];
    look.glides = m.glides;
    look.glow = m.glows;
    look.warm_letters = m.warm;
    look.satellite = m.satellite;
    look.pulse = m.swells;
    return look;
}

bool cursor_page(CursorChoice* cursor, bool turned) {
    const CursorChoice was = *cursor;
    const ui::Theme& t = ui::theme();
    ui::Style page;
    page.dir = ui::Dir::Row;
    page.w = page.h = ui::grow();
    page.gap = 20;
    ui::begin(page, 0, "cursor");

    ui::Style list;
    list.w = ui::px(k_names_wide);
    list.h = ui::grow();
    list.bg = t.well;
    ui::begin_scroll("##cursors", list);
    const i32 ready = cursor_ready(cursor->moves);
    bool tries = turned; // the keyboard goes where one sees what has been chosen
    for (u32 i = 0; i < k_ready_cursors; ++i) {
        if (ui::list_item(k_cursors[i].name, ready == static_cast<i32>(i))) {
            cursor->moves = k_cursors[i].moves;
            tries = true;
        }
        ui::tooltip(k_cursors[i].does);
    }
    if (cursor->has_own && ui::list_item("Il mio", ready < 0)) {
        cursor->moves = cursor->own;
        tries = true;
    }
    ui::end_scroll();

    ui::Style right;
    right.w = right.h = ui::grow();
    right.gap = 9;
    ui::begin_scroll("##cursor_parts", right);
    if (tries) ui::set_focus(ui::make_id(k_try));
    ui::text_area(k_try, g_try, sizeof(g_try), {.rows = 3});
    CursorMoves& m = cursor->moves;
    constexpr const char* k_shapes[] = {"Sottile", "Linea", "Spessa", "Blocco", "Vuoto", "Sotto"};
    constexpr const char* k_colors[] = {"Del repository", "Ambra", "Del testo", "Sfumato"};
    constexpr const char* k_blinks[] = {"No", "Secco", "Sfumato", "Si allunga"};
    constexpr const char* k_trails[] = {"No", "Arco", "Cometa", "Elastica", "Fiammata"};
    constexpr const char* k_lengths[] = {"Corta", "Media", "Lunga"};
    choice("Forma", &cursor->shape, k_shapes);
    choice("Colore", &cursor->color, k_colors);
    bool changed = choice("Lampeggio", &m.blink, k_blinks);
    changed = choice("Scia", &m.trail, k_trails) || changed;
    changed = choice("Lunghezza", &m.length, k_lengths, m.trail != CursorTrail::None) || changed;
    struct {
        Str name;
        bool* value;
        Str does;
    } also[] = {
        {"Scivola", &m.glides, "Va da una lettera all'altra, invece di saltare"},
        {"Alone", &m.glows, "Una luce intorno"},
        {"Lettere calde", &m.warm, "Quelle appena scritte, per un secondo"},
        {"Satellite", &m.satellite, "Gli gira intorno quando ti fermi"},
        {"Veloce, pi\xC3\xB9 grande", &m.swells, "Si allarga mentre scrivi in fretta"},
    };
    for (u32 i = 0; i < CELERE_ARRAY_COUNT(also);) {
        ui::Style row;
        row.dir = ui::Dir::Row;
        row.gap = 18;
        ui::begin(row, 0, "also");
        for (const u32 end = i + 3; i < min_of(end, static_cast<u32>(CELERE_ARRAY_COUNT(also))); ++i) {
            changed = tick(also[i].name, also[i].value) || changed;
            ui::tooltip(also[i].does);
        }
        ui::end();
    }
    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    ui::begin(foot, 0, "foot");
    ui::text("Nei terminal ha lo stesso aspetto, senza effetti", ui::status_style());
    ui::end();
    ui::end_scroll();
    ui::end();
    if (changed) cursor_changed(cursor);
    return !(*cursor == was);
}

} // namespace orbit
