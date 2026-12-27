#include "days_page.h"

#include "clock.h"
#include "signs.h"

namespace orbit {
namespace {

constexpr u32 k_most_named = 5; // commits of a day that are named

void small(Str words, ui::Color color = {}) {
    ui::TextStyle s = ui::status_style();
    if (color.a > 0) s.color = color;
    s.ellipsis = true;
    ui::text(words, s);
}

void files_of(u32 count, const char* one, const char* many, ui::Color color) {
    if (!count) return;
    char text[40];
    format(text, sizeof(text), "%u %s", count, count == 1 ? one : many);
    small(ui::frame_str(text), color);
}

void one_day(Repo* r, const Day& day, bool chosen) {
    const ui::Theme& t = ui::theme();
    ui::push_id(static_cast<u64>(day.date));
    const u64 id = ui::make_id("day");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    const ui::Color color = repo_color(r->color);
    ui::Style row;
    row.w = ui::grow();
    row.pad = ui::Edges{18, 11, 16, 12};
    row.gap = 4;
    row.bg = chosen ? gfx::mix(t.well, color, 0.12f) : gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 0.6f : 0.0f, 30.0f));
    row.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(row, id, "day");
    char name[40];
    day_name(day.date, name);
    const u32 open = day.date == today() ? files_news(r->files).count : 0; // not committed yet
    char spoken[700]; // the row is one thing: who reads the screen hears all of it
    usize said = format(spoken, sizeof(spoken), "%s: %u file", name, day.count);
    if (open) said += format(spoken + said, sizeof(spoken) - said, ", %u non ancora in un commit", open);
    for (u32 i = 0; i < min_of(day.commit_count, k_most_named); ++i) said += format(spoken + said, sizeof(spoken) - said, ". %s", day.commits[i]);
    ui::access_describe(AccessRole::ListItem, ui::frame_str(spoken), {}, chosen ? Access_Selected : 0);
    if (chosen) {
        ui::Style mark;
        mark.floating = true;
        mark.w = ui::px(3);
        mark.h = ui::pct(100);
        mark.bg = color;
        ui::box(mark, 0, "chosen");
    }
    ui::Style line;
    line.dir = ui::Dir::Row;
    line.w = ui::grow();
    line.gap = 10;
    line.cross = ui::Align::Center;
    ui::begin(line, 0, "line");
    ui::TextStyle title;
    title.font = t.font_medium;
    title.size = 14;
    ui::text(ui::frame_str(name), title);
    files_of(day.made, "nuovo", "nuovi", added_color());
    files_of(day.changed, "modificato", "modificati", t.text);
    files_of(day.gone, "eliminato", "eliminati", removed_color());
    ui::spacer();
    line_counts(day.added, day.removed);
    ui::end();
    if (open) {
        ui::begin(line, 0, "open");
        ui::icon(ui::Icon::Edit, t.text_muted, 13);
        if (open == 1) small("Un file non ancora in un commit", t.text_muted);
        else {
            char text[60];
            format(text, sizeof(text), "%u file non ancora in un commit", open);
            small(ui::frame_str(text), t.text_muted);
        }
        ui::end();
    }
    for (u32 i = 0; i < min_of(day.commit_count, k_most_named); ++i) {
        ui::TextStyle words;
        words.ellipsis = true;
        words.size = 13;
        words.color = gfx::mix(t.text, t.text_muted, 0.45f);
        ui::text(day.commits[i], words);
    }
    if (day.commit_count > k_most_named) {
        const u32 more = day.commit_count - k_most_named;
        if (more == 1) small("e un altro");
        else {
            char text[40];
            format(text, sizeof(text), "e altri %u", more);
            small(ui::frame_str(text));
        }
    }
    ui::end();
    ui::separator();
    ui::pop_id();
    if (s.clicked || (f.focused && ui::key_struck(Key::Enter))) files_show_day(r->files, chosen ? 0 : day.date);
}

} // namespace

void day_name(i32 date, char (&out)[40]) {
    constexpr const char* k_days[] = {"Marted\xC3\xAC", "Mercoled\xC3\xAC", "Gioved\xC3\xAC", "Venerd\xC3\xAC", "Sabato", "Domenica", "Luned\xC3\xAC"}; // the 1st of January 2030 is a Tuesday
    constexpr const char* k_months[] = {"gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno", "luglio", "agosto", "settembre", "ottobre", "novembre", "dicembre"};
    const i32 ago = days_between(date, today());
    if (ago == 0) format(out, sizeof(out), "Oggi");
    else if (ago == 1) format(out, sizeof(out), "Ieri");
    else if (ago > 1 && ago < 7) format(out, sizeof(out), "%s", k_days[((days_between(20300101, date) % 7) + 7) % 7]);
    else format(out, sizeof(out), "%d %s", date % 100, k_months[clamp(date / 100 % 100, 1, 12) - 1]);
}

void days_page(Repo* r, f32) {
    u32 count = 0;
    const Day* days = files_days(r->files, &count);
    ui::begin_scroll("days", {.w = ui::grow(), .h = ui::grow()});
    const Day* const shown = files_day(r->files);
    for (u32 i = 0; days && i < count; ++i) one_day(r, days[i], shown && shown->date == days[i].date);
    if (days && !count) {
        ui::Style none;
        none.pad = ui::Edges{18, 14, 16, 0};
        ui::begin(none, 0, "none");
        small("Nessun commit negli ultimi tre mesi");
        ui::end();
    }
    ui::end_scroll();
}

} // namespace orbit
