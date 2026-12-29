#include "notices_page.h"

#include "clock.h"
#include "signs.h"

#include "celere/app/notices.h"
#include "celere/celere.h"
#include "celere/core/text.h"

namespace orbit {
namespace {

constexpr f32 k_column = 86;
constexpr const char* k_rows[] = {"Una chat ti aspetta", "Una chat ha finito", "Il play non \xC3\xA8 riuscito", "Push o Pull non riuscito", "C'\xC3\xA8 una versione nuova"};
static_assert(CELERE_ARRAY_COUNT(k_rows) == k_notices);
constexpr const char* k_columns[] = {"In Orbit", "Windows", "Suono"};

ui::Style row_style(f32 height) {
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(height);
    row.cross = ui::Align::Center;
    return row;
}

void begin_cell(u64 name) {
    ui::Style cell;
    cell.w = ui::px(k_column);
    cell.h = ui::grow();
    cell.main = cell.cross = ui::Align::Center;
    ui::begin(cell, name, "cell");
}

void small(Str words) { ui::text(words, ui::status_style()); }

// "fino alle 15:20", "finché non lo togli".
Str quiet_until_words(const NoticeChoices& c) {
    if (c.quiet_until == k_quiet_always) return "Finch\xC3\xA9 non lo togli";
    const os::DateTime at = os::local_time(c.quiet_until);
    Scratch scratch;
    return ui::frame_str(push_strf(scratch.arena, "Fino alle %02d:%02d", at.hour, at.minute));
}

} // namespace

bool notices_page(NoticeChoices* c) {
    const ui::Theme& t = ui::theme();
    bool changed = false;
    ui::Style page;
    page.w = page.h = ui::grow();
    ui::begin(page, 0, "notices");

    ui::Style table;
    table.w = table.h = ui::grow();
    ui::begin_scroll("##table", table);
    ui::begin(row_style(26), 0, "columns");
    ui::spacer();
    for (const char* const name : k_columns) {
        begin_cell(0);
        small(name);
        ui::end();
    }
    ui::end();
    for (u32 i = 0; i < k_notices; ++i) {
        const Notice what = static_cast<Notice>(i);
        ui::push_id(i + 1);
        ui::separator();
        ui::begin(row_style(36), 0, "row");
        ui::text(k_rows[i]);
        ui::spacer();
        bool* const ways[] = {&c->of[i].here, &c->of[i].windows, &c->of[i].sound};
        for (u32 w = 0; w < 3; ++w) {
            begin_cell(0);
            if (w == 0 && (what == Notice::GitFailed || what == Notice::NewVersion)) { // the one is the answer to who asked, the other a button in the bar: always
                ui::icon(ui::Icon::Check, t.text_disabled, 12);
            } else {
                Scratch scratch;
                changed |= tick(push_strf(scratch.arena, "%s: %s", k_rows[i], k_columns[w]), ways[w], false);
            }
            ui::end();
        }
        ui::end();
        ui::pop_id();
    }
    ui::separator();
    if (const app::NoticesState windows = app::notices_state(); windows != app::NoticesState::On && windows != app::NoticesState::Asking) {
        const bool missing = windows == app::NoticesState::Missing;
        ui::Style line = row_style(32);
        line.gap = 10;
        ui::begin(line, 0, "windows");
        small(missing ? "Quelli di Windows ci sono quando Orbit \xC3\xA8 installato"
              : windows == app::NoticesState::Off ? "In Windows gli avvisi di Orbit sono spenti"
                                                  : "Windows \xC3\xA8 in \xC2\xABNon disturbare\xC2\xBB: li trovi nel centro notifiche");
        if (!missing && ui::button("Impostazioni di Windows", ui::ButtonKind::Ghost)) app::open_outside("ms-settings:notifications");
        ui::end();
    }
    ui::end_scroll();

    ui::Style foot = row_style(52);
    foot.gap = 8;
    ui::begin(foot, 0, "quiet");
    const bool quiet = notices_quiet(*c, time_now());
    ui::icon(ui::Icon::VolumeOff, quiet ? t.text : t.text_muted, 16);
    ui::Style words;
    words.pad = ui::Edges{4, 0, 0, 0};
    words.gap = 2;
    ui::begin(words, 0, "words");
    ui::text("Non disturbare");
    small(quiet ? quiet_until_words(*c) : Str("Restano i segni sulle chat, nient'altro"));
    ui::end();
    ui::spacer();
    if (quiet) {
        if (ui::button("Togli")) c->quiet_until = 0, changed = true;
    } else {
        if (ui::button("Per un'ora")) c->quiet_until = time_now() + 3600, changed = true;
        if (ui::button("Finch\xC3\xA9 non lo tolgo", ui::ButtonKind::Ghost)) c->quiet_until = k_quiet_always, changed = true;
    }
    ui::end();
    ui::end();
    return changed;
}

f32 quiet_sign_width(const NoticeChoices& c) { return notices_quiet(c, time_now()) ? 28.0f : 0.0f; }

bool quiet_sign(NoticeChoices* c) {
    if (!notices_quiet(*c, time_now())) return false;
    if (c->quiet_until > 0) ui::request_frame_in(static_cast<f32>(c->quiet_until - time_now()) + 0.5f);
    const bool taken = ui::icon_button(ui::Icon::VolumeOff, "quiet");
    Scratch scratch;
    ui::tooltip(push_strf(scratch.arena, "Non disturbare. %s: un clic lo toglie", quiet_until_words(*c)));
    if (taken) c->quiet_until = 0;
    return taken;
}

} // namespace orbit
