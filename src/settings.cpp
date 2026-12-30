#include "settings.h"

#include "cursor_page.h"
#include "keys_page.h"
#include "notices_page.h"
#include "signs.h"
#include "theme_page.h"

#include <cmath>

namespace orbit {
namespace {

constexpr const char* k_names[] = {"Font", "Theme", "Cursor", "Shortcuts", "Notifications", "Updates"};
static_assert(CELERE_ARRAY_COUNT(k_names) == static_cast<u32>(SettingsPage::Count));

struct Settings {
    u32 page = 0;
    bool of_files = false;
    bool opens = false;
};
Settings g;

} // namespace

void settings_ask(SettingsPage page, bool of_files) {
    g.page = static_cast<u32>(page);
    g.of_files = of_files;
    g.opens = true;
    app::request_frame();
}

bool settings_dialog(Model* m, const AtWork& at_work, f32 height) {
    if (g.opens) ui::open_dialog("settings");
    if (!ui::begin_dialog("settings", "Settings", {.width = 680, .can_leave = true})) {
        g.opens = false;
        return false;
    }
    bool turned = g.opens;
    g.opens = false;
    ui::Style pages;
    pages.dir = ui::Dir::Row;
    pages.w = ui::grow();
    pages.h = ui::px(28);
    pages.gap = 20;
    ui::begin(pages, 0, "pages");
    constexpr u32 k_count = static_cast<u32>(SettingsPage::Count);
    const u32 shown = updating_known() ? k_count : k_count - 1; // (a copy that was not installed says nothing of new versions)
    u32 to = min_of(g.page, shown - 1);
    for (u32 i = 0; i < shown; ++i)
        if (page_tab(k_names[i], g.page == i, ui::theme().text)) to = i;
    if (!keys_page_listens()) {
        if (ui::key_struck(Key::Tab, Mod_Ctrl)) to = (g.page + 1) % shown;
        if (ui::key_struck(Key::Tab, Mod_Ctrl | Mod_Shift)) to = (g.page + shown - 1) % shown;
    }
    ui::end();
    turned = turned || to != g.page;
    g.page = to;

    ui::Style page; // every page as tall as the others: they turn, and nothing moves
    page.w = ui::grow();
    page.h = ui::px(clamp(height - 170, 170.0f, 380.0f));
    ui::begin(page, 0, "page");
    bool changed = false;
    ui::push_id(g.page + 1);
    switch (static_cast<SettingsPage>(g.page)) {
    case SettingsPage::Text: changed = lettering_page(&m->lettering, &m->editor, &g.of_files, turned); break;
    case SettingsPage::Look:
        changed = theme_page(&m->look, turned);
        m->look_is_new = m->look_is_new || changed;
        break;
    case SettingsPage::Cursor: changed = cursor_page(&m->cursor, turned); break;
    case SettingsPage::Keys: changed = keys_page(&m->keys, turned); break;
    case SettingsPage::Notices: changed = notices_page(&m->notices); break;
    default: changed = updating_page(at_work, &m->updates_itself); break;
    }
    ui::pop_id();
    ui::end();
    if (ui::dialog_key(Key::Enter)) ui::close_dialog(); // as good a way as Esc: what has been chosen is already so
    ui::end_dialog();
    return changed;
}

} // namespace orbit
