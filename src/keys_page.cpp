#include "keys_page.h"

#include "celere/core/text.h"

namespace orbit {
namespace {

constexpr f32 k_row = 30;
constexpr const char* k_groups[] = {"CHAT", "REPOSITORY", "FILE E SCRATCHPAD", "ORBIT"};
static_assert(CELERE_ARRAY_COUNT(k_groups) == static_cast<u32>(CommandGroup::Count));
constexpr u32 k_most_rows = k_commands + CELERE_ARRAY_COUNT(k_groups);

struct Row {
    i16 entry = -1; // -1: the title of the group
    i16 group = 0;
};
struct State {
    char words[64] = "";
    ui::ListState rows;
    i32 asks = -1; // the command the new keys are for
    ui::Rect at{}; // where its keys are written
    const char* refused = nullptr;
    char said[200] = ""; // what has just happened
};
State g;

bool changed(u32 entry) { return !same_keys(*command_owners()[entry].now, command_owners()[entry].as_it_comes); }

bool found(u32 entry) {
    if (!g.words[0]) return true;
    char name[64];
    commands_name(*k_entries[entry].command, name);
    const Str words = str_trim(g.words);
    return str_has(name, words, Case::Any) || str_has(ui::keys_text(k_entries[entry].command->keys), words, Case::Any);
}

// In the field, the keys of a command look for it.
void look_by_keys(u64 field) {
    if (ui::focus() != field) return;
    const ui::Input& in = ui::input();
    for (u32 i = 0; i < in.key_count; ++i) {
        const ui::Keys keys = {in.keys[i].key, in.keys[i].mods};
        if (in.keys[i].repeat || keys_refused(keys) || keys.key == Key::Tab) continue; // (Ctrl Tab turns the page)
        format(g.words, sizeof(g.words), "%s", ui::keys_text(keys));
    }
}

void give(KeyChoices* c, u32 entry, ui::Keys keys) {
    const i32 other = keys_give(c, command_owners(), k_commands, entry, keys);
    g.said[0] = 0;
    if (other < 0) return;
    char name[64];
    const ui::Command& it = *k_entries[other].command;
    commands_name(it, name);
    if (it.keys.key == Key::Unknown) format(g.said, sizeof(g.said), "%s era di \xC2\xAB%s\xC2\xBB, che ora non ne ha", ui::keys_text(keys), name);
    else format(g.said, sizeof(g.said), "%s era di \xC2\xAB%s\xC2\xBB, che ora ha %s", ui::keys_text(keys), name, ui::keys_text(it.keys));
}

// Pressed while it waits: the first that can be is taken.
bool listen(KeyChoices* c, u32 entry) {
    const ui::Input& in = ui::input();
    for (u32 i = 0; i < in.key_count; ++i) {
        const ui::KeyPress& k = in.keys[i];
        if (k.repeat || k.key == Key::Alt || k.key == Key::Escape) continue; // Escape leaves them as they are
        if (!k.mods && (k.key == Key::Enter || k.key == Key::Space || k.key == Key::Tab)) continue; // of the buttons below
        if (k.mods == Mod_Shift && k.key == Key::Tab) continue;
        g.refused = keys_refused({k.key, k.mods});
        if (g.refused) continue;
        give(c, entry, {k.key, k.mods});
        return true;
    }
    return false;
}

bool ask(KeyChoices* c, u64 card) {
    if (g.asks < 0 || !ui::begin_popup(card, g.at, 340, ui::PopupAt::Below)) {
        g.asks = -1;
        return false;
    }
    const ui::Theme& t = ui::theme();
    const u32 entry = static_cast<u32>(g.asks);
    const ui::Keys comes = command_owners()[entry].as_it_comes;
    bool done = listen(c, entry);
    ui::Style inside;
    inside.w = ui::px(340);
    inside.pad = ui::pad(16, 14);
    inside.gap = 12;
    ui::begin(inside, 0, "new_keys");
    ui::Style words;
    words.gap = 4;
    ui::begin(words, 0, "words");
    char name[64];
    commands_name(*k_entries[entry].command, name);
    ui::text(ui::frame_str(name), ui::status_style());
    ui::TextStyle title;
    title.font = t.font_medium;
    title.size = 16;
    ui::text("Premi i tasti nuovi", title);
    ui::end();
    if (g.refused) {
        ui::Style row;
        row.dir = ui::Dir::Row;
        row.w = ui::grow();
        row.gap = 8;
        row.cross = ui::Align::Center;
        ui::begin(row, 0, "refused");
        ui::icon(ui::Icon::Info, t.text_muted, 14);
        ui::text(g.refused);
        ui::end();
    }
    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.gap = 8;
    ui::begin(foot, 0, "foot");
    if (ui::button("Nessuno", ui::ButtonKind::Ghost, k_entries[entry].command->keys.key != Key::Unknown)) {
        give(c, entry, {});
        done = true;
    }
    ui::spacer();
    if (changed(entry)) {
        Scratch scratch;
        if (ui::button(ui::frame_str(push_strf(scratch.arena, "Com'era: %s##before", ui::keys_text(comes))))) {
            give(c, entry, comes);
            done = true;
        }
    }
    ui::end();
    ui::end();
    ui::end_popup();
    if (done) {
        ui::close_popup();
        g.asks = -1;
    }
    return done;
}

} // namespace

bool keys_page_listens() { return g.asks >= 0; }

bool keys_page(KeyChoices* c, bool turned) {
    const ui::Theme& t = ui::theme();
    ui::Style page;
    page.w = page.h = ui::grow();
    page.gap = 10;
    ui::begin(page, 0, "keys");
    const u64 field = ui::make_id("##words"), card = ui::make_id("new_keys_card");
    if (turned) {
        g.words[0] = g.said[0] = 0;
        g.asks = -1;
        ui::set_focus(field);
    }
    if (g.asks < 0) look_by_keys(field);
    ui::text_field("##words", g.words, sizeof(g.words), "Cerca un comando, o premi i suoi tasti");

    Row rows[k_most_rows];
    u32 count = 0;
    i16 group = -1;
    for (u32 i = 0; i < k_commands; ++i) {
        if (!found(i)) continue;
        const i16 of = static_cast<i16>(k_entries[i].group);
        if (of != group) rows[count++] = {-1, of};
        group = of;
        rows[count++] = {static_cast<i16>(i), of};
    }
    ui::Style list;
    list.w = list.h = ui::grow();
    list.bg = t.well;
    ui::ListDesc desc;
    desc.field = field;
    desc.skips = [](const void* all, u32 at) { return static_cast<const Row*>(all)[at].entry < 0; };
    desc.rows = rows;
    desc.hover = t.control;
    ui::begin_list("Comandi##commands", count, k_row, &g.rows, list, desc);
    for (u32 i = g.rows.first; i < g.rows.last; ++i) {
        const Row& r = rows[i];
        ui::ListRowDesc look;
        look.id = r.entry < 0 ? 1000u + static_cast<u32>(r.group) : 1u + static_cast<u32>(r.entry);
        look.pad = ui::Edges{14, 0, 14, 0};
        look.cut = false;
        if (r.entry < 0) {
            ui::list_row(i, look);
            ui::TextStyle title;
            title.size = t.label_size;
            title.color = t.text_muted;
            ui::text(k_groups[r.group], title);
            continue;
        }
        const u32 entry = static_cast<u32>(r.entry);
        const ui::Command& it = *k_entries[entry].command;
        char name[64];
        commands_name(it, name);
        look.name = ui::frame_str(name);
        look.value = ui::keys_text(it.keys);
        ui::list_row(i, look);
        ui::text(look.name);
        ui::spacer();
        ui::push_id(look.id);
        const u64 place = ui::make_id("its_keys");
        ui::Style plate;
        plate.h = ui::px(22);
        plate.pad = ui::pad(8, 0);
        plate.main = plate.cross = ui::Align::Center;
        plate.radius = t.radius;
        plate.border = g.asks == r.entry ? 1.0f : 0.0f;
        plate.border_color = t.text_muted;
        if (changed(entry)) plate.bg = t.control_active;
        ui::begin(plate, place, "its_keys");
        ui::TextStyle keys;
        keys.color = it.keys.key == Key::Unknown ? t.text_disabled : changed(entry) ? t.text : t.text_muted;
        ui::text(it.keys.key == Key::Unknown ? Str("nessuno") : look.value, keys);
        ui::end();
        if (g.asks == r.entry) g.at = ui::last_rect(place);
        ui::pop_id();
    }
    if (!count) {
        ui::Style none;
        none.pad = ui::pad(14, 14);
        ui::begin(none, 0, "none");
        ui::TextStyle words;
        words.color = t.text_muted;
        ui::text("Nessun comando con queste parole, o con questi tasti", words);
        ui::end();
    }
    ui::end_list();
    const int chosen = g.rows.entered >= 0 ? g.rows.entered : g.rows.clicked;
    if (g.asks < 0 && chosen >= 0 && chosen < static_cast<int>(count) && rows[chosen].entry >= 0) {
        g.asks = rows[chosen].entry;
        g.refused = nullptr;
        ui::open_popup(card);
        app::request_frame();
    }

    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.h = ui::px(t.control_height);
    foot.gap = 8;
    foot.cross = ui::Align::Center;
    ui::begin(foot, 0, "foot");
    if (g.said[0]) {
        ui::icon(ui::Icon::Refresh, t.text_muted, 14);
        ui::text(ui::frame_str(g.said));
    }
    ui::spacer();
    bool other = false;
    if (ui::button("Come all'inizio", ui::ButtonKind::Ghost, c->count > 0)) {
        c->count = 0;
        commands_choose(*c);
        g.said[0] = 0;
        other = true;
    }
    ui::end();
    other = ask(c, card) || other;
    ui::end();
    return other;
}

} // namespace orbit
