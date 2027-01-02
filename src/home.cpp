#include "home.h"

#include "clock.h"
#include "signs.h"

namespace orbit {
namespace {

enum class Group : u8 { Waits, Works, Done, New, Asleep, Count };
constexpr const char* k_group_names[] = {"Ti aspettano", "Lavorano", "Hanno finito", "Da cominciare", "Riprendono quando le guardi"};

// The chats, and the terminals in which a program says how it is.
bool is_told(const Chat& chat) { return chat.claude || (chat_tells(chat) && !chat.ended); }

Group group_of(const Chat& chat) {
    if (chat_waits(chat)) return Group::Waits; // also one that is asleep, if it had asked something
    if (!chat.terminal || chat.ended) return Group::Asleep;
    return chat_works(chat) ? Group::Works : chat_new(chat) ? Group::New : Group::Done;
}

// What there is to know of it, in a line.
Str come_to(const Repo& r, const Chat& chat, const Talk& talk, Group group) {
    if (chat_cut(chat)) return k_cut;
    if (const Str question = chat_question(chat); question.len) return question;
    if (chat_tells(chat) && group != Group::Works) return chat.tells.words[0] ? Str(chat.tells.words) : chat.tells.is == Tells::Done ? Str("Ha finito") : Str("Non sta facendo niente");
    char inside[sizeof(talk.wants)];
    const Str wants = path_inside(r.folder, talk.wants, inside, sizeof(inside)) ? ui::frame_str(inside) : Str(talk.wants); // a file: the row says already of which repository
    if (group == Group::Waits && chat.doing == Doing::Asking) {
        char text[260];
        format(text, sizeof(text), wants.len ? "Chiede il permesso: %s" : "Chiede qualcosa%s", wants);
        return ui::frame_str(text);
    }
    if (const Running* busy = chat_busy(chat)) {
        char time[40];
        time_for(busy->since, time);
        char text[sizeof(busy->what) + 64], far[16] = "";
        if (chat_tells(chat) && chat.tells.progress >= 0) format(far, sizeof(far), " \xC2\xB7 %d%%", chat.tells.progress);
        format(text, sizeof(text), "%s%s \xC2\xB7 %s", busy->what, far, time);
        return ui::frame_str(text);
    }
    if (talk.stopped) return "Interrotta a met\xC3\xA0";
    if (group != Group::Works && talk.recap[0]) return talk.recap;
    return talk.said[0] ? Str(talk.said) : wants;
}

u64 g_rows[k_most_chats]; // of this frame, from the top: the arrows go from one to the next
u32 g_row_count = 0;

void one_chat(const Repo& r, const Chat& chat, Group group, f32 width, bool* go, bool* go_on) {
    const ui::Theme& t = ui::theme();
    static const Talk none;
    const Talk* const known = chat_talk(chat);
    const Talk& talk = known ? *known : none;
    const bool only_name = group == Group::Asleep || group == Group::New; // there is nothing else to say of it
    const u64 id = ui::make_id("chat_row");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    if (g_row_count < k_most_chats) g_rows[g_row_count++] = id;
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(only_name ? 34.0f : 58.0f);
    row.pad = ui::Edges{16, 0, 16, 0};
    row.gap = 18;
    row.cross = ui::Align::Center;
    row.bg = gfx::mix(t.surface, t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    row.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(row, id, "chat_row");
    const Str name = chat_name(chat), line = come_to(r, chat, talk, group);
    char spoken[740]; // the row is one thing: who reads the screen hears all of it
    const Str tried = only_name ? Str() : works_words(talk.trials);
    format(spoken, sizeof(spoken), "%s, %s%s%s%s%s", name, r.name, tried.len ? ", " : "", tried, line.len ? ": " : "", line);
    ui::access_describe(AccessRole::ListItem, ui::frame_str(spoken));
    if (group == Group::Waits) {
        ui::Style mark;
        mark.floating = true;
        mark.w = ui::px(3);
        mark.h = ui::pct(100);
        mark.bg = t.accent;
        ui::box(mark, 0, "waits");
    }

    const bool narrow = width < 760;
    ui::Style who;
    who.w = ui::px(narrow ? 150.0f : 210.0f);
    who.gap = 3;
    if (only_name) {
        who.dir = ui::Dir::Row;
        who.w = ui::grow();
        who.gap = 12;
        who.cross = ui::Align::Baseline;
    }
    ui::begin(who, 0, "who");
    ui::TextStyle words;
    words.ellipsis = true;
    words.font = t.font_medium;
    words.color = group == Group::Asleep ? t.text_muted : t.text;
    ui::text(name, words);
    ui::Style where;
    where.dir = ui::Dir::Row;
    where.gap = 6;
    where.cross = ui::Align::Baseline;
    ui::begin(where, 0, "where");
    ui::icon(ui::Icon::Folder, ui::group_color(r.color), 13);
    ui::TextStyle small = ui::status_style();
    small.ellipsis = true;
    ui::text(r.name, small);
    ui::end();
    ui::end();

    if (!only_name) {
        ui::Style what;
        what.w = ui::grow();
        what.gap = 3;
        what.clip = true;
        ui::begin(what, 0, "what");
        ui::Style top;
        top.dir = ui::Dir::Row;
        top.gap = 9;
        top.cross = ui::Align::Baseline;
        top.w = ui::grow();
        ui::begin(top, 0, "line");
        if (group == Group::Works) working_sign(ui::group_color(r.color));
        else if (group == Group::Done && (talk.ended || chat.tells.is == Tells::Done || chat.tells.is == Tells::Failed))
            ui::icon(talk.stopped || talk.failed || chat.tells.is == Tells::Failed ? ui::Icon::Close : ui::Icon::Check, t.text_muted, 14);
        ui::TextStyle said;
        said.ellipsis = true;
        said.size = 14;
        said.color_emoji = true;
        if (group == Group::Waits) said.font = t.font_medium;
        const bool only_asked = !line.len && group != Group::Works && talk.asked[0]; // of the last time: what it answered is not known
        ui::text(line.len ? line : group == Group::Works ? Str("Lavora") : only_asked ? Str(talk.asked) : Str("Non le hai ancora chiesto niente"), said);
        ui::end();
        if (const Str open = chat_question(chat); talk.chooses && open.len && talk.option_count) { // the choices, as they are in the terminal
            ui::Style choices;
            choices.dir = ui::Dir::Row;
            choices.gap = 5;
            ui::begin(choices, 0, "choices");
            for (u32 i = 0; i < talk.option_count; ++i) {
                ui::Style plate;
                plate.pad = ui::pad(7, 0);
                plate.h = ui::px(18);
                plate.main = ui::Align::Center;
                plate.bg = t.control_hover;
                plate.radius = t.radius;
                ui::begin(plate, 0, "choice");
                ui::TextStyle label = small;
                label.color = t.text;
                ui::text(talk.options[i], label);
                ui::end();
            }
            ui::end();
        } else if (talk.asked[0] && !only_asked) { // what it was for
            ui::textf(small, "> %s", talk.asked);
        }
        ui::end();

        const u32 files = talk.count + talk.others;
        if (files && !narrow) {
            if (files == 1) ui::text("un file", ui::status_style());
            else ui::textf(ui::status_style(), "%u file", files);
        }
        if (!narrow) {
            ui::Style column;
            column.w = ui::px(108);
            ui::begin(column, 0, "tried");
            works_sign(talk.trials);
            ui::end();
        } else {
            works_sign(talk.trials, false);
        }
        char time[40];
        time_ago(!chat_tells(chat) ? talk.when : group == Group::Works ? 0 : chat.tells.when, time); // (since when it works is in the line)
        ui::Style last;
        last.w = ui::px(76);
        last.cross = ui::Align::End;
        ui::begin(last, 0, "time");
        ui::text(ui::frame_str(time), ui::status_style());
        ui::end();
        if (!narrow) { // (the whole row goes there: this says what for)
            ui::Style place;
            place.w = ui::px(82);
            place.cross = ui::Align::End;
            ui::begin(place, 0, "place");
            if (chat_cut(chat)) *go_on = ui::button("Resume", ui::ButtonKind::Primary);
            else if (group == Group::Waits && ui::button(chat_tells(chat) && chat.tells.is != Tells::Waits ? "Vai" : "Rispondi", ui::ButtonKind::Primary)) *go = true;
            ui::end();
        }
    }
    ui::end();
    if (line.len) ui::tooltip(line);
    ui::separator();
    *go = *go || (s.clicked && !*go_on) || (f.keys && ui::key_struck(Key::Enter));
}

} // namespace

Str chat_line(const Repo& r, const Chat& chat) {
    static const Talk none;
    const Talk* const talk = chat_talk(chat);
    const Group group = group_of(chat);
    if (!talk && !chat_tells(chat)) return chat_cut(chat) ? Str(k_cut) : chat_question(chat);
    const Str line = come_to(r, chat, talk ? *talk : none, group);
    return line.len ? line : group == Group::Works ? Str("Lavora") : talk ? Str(talk->asked) : Str();
}

HomeSignal home(Model* m, f32 width) {
    HomeSignal out;
    const ui::Theme& t = ui::theme();
    ui::Style page;
    page.w = page.h = ui::grow();
    page.bg = t.well;
    ui::begin(page, 0, "home");
    ui::access_describe(AccessRole::List, "Tutte le chat");
    ui::begin_scroll("chats", {.w = ui::grow(), .h = ui::grow()});
    const f32 wide = min_of(width - 48, 1100.0f);
    ui::Style middle;
    middle.w = ui::grow();
    middle.cross = ui::Align::Center;
    middle.pad = ui::pad(0, 10);
    ui::begin(middle, 0, "middle");
    ui::Style column;
    column.w = ui::px(wide);
    ui::begin(column, 0, "column");
    bool any = false;
    g_row_count = 0;
    for (u32 g = 0; g < static_cast<u32>(Group::Count); ++g) {
        u32 count = 0;
        for (u32 r = 0; r < m->count; ++r)
            for (u32 c = 0; c < m->repos[r].count; ++c) {
                const Chat& chat = chat_at(m, r, c);
                count += is_told(chat) && group_of(chat) == static_cast<Group>(g) ? 1 : 0;
            }
        if (!count) continue;
        any = true;
        ui::Style title;
        title.dir = ui::Dir::Row;
        title.gap = 7;
        title.pad = ui::Edges{0, 18, 0, 7};
        ui::begin(title, 0, "title");
        ui::caption(k_group_names[g]);
        ui::textf(ui::status_style(), "%u", count);
        ui::end();
        ui::separator();
        for (u32 r = 0; r < m->count; ++r)
            for (u32 c = 0; c < m->repos[r].count; ++c) {
                const Chat& chat = chat_at(m, r, c);
                if (!is_told(chat) || group_of(chat) != static_cast<Group>(g)) continue;
                ui::push_id(m->repos[r].chats[c] + 1);
                bool go = false, go_on = false;
                one_chat(m->repos[r], chat, static_cast<Group>(g), wide, &go, &go_on);
                ui::pop_id();
                if (go || go_on) out = {static_cast<i32>(r), static_cast<i32>(c), go_on};
            }
    }
    const i32 step = ui::key_struck(Key::Down) ? 1 : ui::key_struck(Key::Up) ? -1 : 0;
    if (step && g_row_count) {
        u32 at = 0;
        while (at < g_row_count && g_rows[at] != ui::focus()) ++at;
        const u32 last = g_row_count - 1;
        ui::set_focus(g_rows[at > last ? (step > 0 ? 0 : last) : step > 0 ? min_of(at + 1, last) : at ? at - 1 : 0], true);
    }
    if (!any) {
        ui::Style none;
        none.pad = ui::pad(0, 40);
        ui::begin(none, 0, "none");
        ui::TextStyle words;
        words.color = t.text_muted;
        ui::text("Nessuna chat", words);
        ui::end();
    }
    ui::end();
    ui::end();
    ui::end_scroll();
    ui::end();
    ui::request_frame_in(30); // the time goes on by itself
    return out;
}

} // namespace orbit
