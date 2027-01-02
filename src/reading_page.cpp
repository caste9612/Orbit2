#include "reading_page.h"

#include "celere/core/utf8.h"
#include "clock.h"
#include "signs.h"
#include "talk_line.h"

#include <cmath>
#include <cstring>

namespace orbit {
namespace {

constexpr f32 k_row = 34;
constexpr Str k_field = "Scrivi a Claude##write";
constexpr u32 k_most_named = 8;  // files of a stage; the others are counted
constexpr u32 k_most_words = 320; // of a stage, until one asks for all of them

constexpr f32 k_step = 33;       // from the sign of a stage to its words
constexpr f32 k_card = 18;       // from the edge of a question to its words

// The line from the sign of a stage to that of the next.
void paint_line(void* user, gfx::DrawList* list, ui::Rect r) {
    const f32 k = ui::scale(), x = std::round(r.x0 + 9 * k), wide = max_of(1.0f, std::round(2 * k));
    gfx::draw_rect(list, ui::Rect{x, r.y0, x + wide, r.y1}, *static_cast<const ui::Color*>(user));
}

// What a stage came to, before its words: a tick, a cross, or a light while it goes on. `halted`: it was left half way.
void stage_sign(const Stage& stage, bool goes_on, bool last, ui::Color color, bool halted = false) {
    const ui::Theme& t = ui::theme();
    ui::Style mark;
    mark.w = ui::px(k_step);
    mark.h = ui::pct(100);
    ui::begin(mark, 0, "rail");
    const bool card = stage.kind == StageKind::Heard; // it is the user's: the line goes by
    if (!last) {
        ui::Color* const line = static_cast<ui::Color*>(ui::frame_alloc(sizeof(ui::Color), alignof(ui::Color)));
        *line = gfx::mix(t.well, color, 0.38f);
        ui::Style down;
        down.w = ui::px(20);
        down.h = ui::grow();
        down.pad = {};
        if (!card) {
            ui::Style over;
            over.h = ui::px(24);
            ui::box(over);
        }
        ui::canvas(down, paint_line, line, 0, "rail_line");
    }
    if (!card) {
        const bool bad = stage.ends_badly && !goes_on;
        ui::Style sign;
        sign.floating = true;
        sign.offset_y = 1;
        sign.w = sign.h = ui::px(20);
        sign.radius = 10;
        sign.main = sign.cross = ui::Align::Center;
        sign.bg = gfx::mix(t.well, bad ? t.error : halted ? t.text_muted : color, 0.2f);
        ui::begin(sign, 0, "stage_sign");
        if (goes_on) live_sign(color);
        else if (stage.kind == StageKind::Choice) {
            ui::TextStyle asks;
            asks.size = 12;
            asks.font = t.font_medium;
            asks.color = color;
            ui::text("?", asks);
        } else ui::icon(bad ? ui::Icon::Close : halted ? ui::Icon::Stop : ui::Icon::Check, bad ? t.error : halted ? t.text_muted : color, 12);
        ui::end();
    }
    ui::end();
}

// What the user has written, wherever it is in here: on a card, with the color of the repository on its side.
void paint_card(void* user, gfx::DrawList* list, ui::Rect r) {
    const ui::Color* const colors = static_cast<const ui::Color*>(user);
    const f32 k = ui::scale();
    gfx::Quad* const card = gfx::draw_quad(list);
    card->rect = r;
    for (ui::Color& c : card->color) c = colors[0];
    card->radii[1] = card->radii[2] = std::round(8 * k); // on its right
    gfx::draw_rect(list, ui::Rect{r.x0, r.y0, r.x0 + std::round(3 * k), r.y1}, colors[1]);
}
void card_begin(u64 id, const char* kind, ui::Color color, bool in_middle = false) {
    const ui::Theme& t = ui::theme();
    ui::Style card;
    card.dir = ui::Dir::Row;
    card.w = ui::grow();
    card.pad = ui::Edges{k_card, 10, 15, 10};
    card.gap = 14;
    if (in_middle) card.cross = ui::Align::Center;
    ui::begin(card, id, kind);
    ui::Color* const colors = static_cast<ui::Color*>(ui::frame_alloc(sizeof(ui::Color) * 2, alignof(ui::Color)));
    colors[0] = t.surface;
    colors[1] = color;
    ui::Style under;
    under.floating = true;
    under.w = under.h = ui::pct(100);
    ui::canvas(under, paint_card, colors, 0, "card");
}

constexpr f32 k_plate_text = 13, k_between = 6, k_plate = 28;
constexpr u32 k_notches = 5;

// How much a file has changed, in five notches: how many are lit, and how many of them are of what is gone.
struct Notches {
    u32 added = 0, removed = 0;
    ui::Color more, less, none;
};
Notches notches_of(u32 added, u32 removed) {
    const u32 all = added + removed;
    u32 lit = all >= 150 ? 5 : all >= 60 ? 4 : all >= 20 ? 3 : all >= 5 ? 2 : all ? 1 : 0;
    if (added && removed) lit = max_of(lit, 2u);
    Notches n;
    n.removed = removed ? clamp((removed * lit + all / 2) / all, 1u, added ? lit - 1 : lit) : 0;
    n.added = lit - n.removed;
    return n;
}
void paint_notches(void* user, gfx::DrawList* list, ui::Rect r) {
    const Notches& n = *static_cast<const Notches*>(user);
    const f32 k = ui::scale(), wide = std::round(5 * k), step = std::round(7 * k);
    for (u32 i = 0; i < k_notches; ++i) {
        const f32 x = std::round(r.x0) + static_cast<f32>(i) * step;
        gfx::draw_rect(list, ui::Rect{x, r.y0, x + wide, r.y1}, i < n.added ? n.more : i < n.added + n.removed ? n.less : n.none, k);
    }
}

ui::Style plate_look() {
    const ui::Theme& t = ui::theme();
    ui::Style plate;
    plate.dir = ui::Dir::Row;
    plate.h = ui::px(k_plate);
    plate.pad = ui::pad(9, 0);
    plate.gap = 8;
    plate.cross = ui::Align::Center;
    plate.radius = 7;
    plate.border = 1;
    plate.border_color = t.border_soft;
    plate.bg = t.surface;
    return plate;
}

f32 plate_width(const TurnFile& file) { // to know where a line of them is full
    ui::TextStyle name;
    name.size = k_plate_text;
    return ui::measure_text(path_name(file.path), name).width / ui::scale() + 16 + 8 + (file.added || file.removed ? 33 + 8 : 0) + 19;
}

// What was touched, on a plate of its own that is clicked.
bool file_plate(const TurnFile& file) {
    const ui::Theme& t = ui::theme();
    ui::push_id(hash_str(file.path));
    const u64 id = ui::make_id("file");
    const ui::Signal s = ui::interact(id);
    ui::Style plate = plate_look();
    plate.bg = gfx::mix(t.surface, t.control_hover, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    ui::begin(plate, id, "touched");
    const Str name = ui::frame_str(path_name(file.path));
    ui::access_describe(AccessRole::Button, name);
    ui::TextStyle words;
    words.size = k_plate_text;
    file_sign(name);
    ui::text(name, words);
    if (file.added || file.removed) {
        Notches* const n = static_cast<Notches*>(ui::frame_alloc(sizeof(Notches), alignof(Notches)));
        *n = notches_of(file.added, file.removed);
        n->more = added_color();
        n->less = removed_color();
        n->none = gfx::mix(t.control, t.border_hot, 0.4f);
        ui::Style place;
        place.w = ui::px(33);
        place.h = ui::px(9);
        ui::canvas(place, paint_notches, n, 0, "notches");
    }
    ui::end();
    char how_much[1300];
    format(how_much, sizeof(how_much), "%s   +%u  \xE2\x88\x92%u", file.path, file.added, file.removed);
    ui::tooltip(file.added || file.removed ? ui::frame_str(how_much) : file.path);
    if (s.hovered) ui::set_cursor(ui::Cursor::Hand);
    ui::pop_id();
    return s.clicked;
}

void command_plate(Str which, Str words, ui::Color sign, ui::Color color, Str tip) {
    const u64 id = ui::make_id(which);
    ui::interact(id);
    const ui::Style plate = plate_look();
    ui::begin(plate, id, "plate");
    ui::icon(ui::Icon::Terminal, sign, 13);
    ui::TextStyle look;
    look.size = k_plate_text;
    look.color = color;
    look.ellipsis = true;
    ui::text(words, look);
    ui::end();
    if (tip.len) ui::tooltip(tip);
}

// The words of a stage, a line for each of theirs. True: they are not all here.
bool plain_words(Str text, char* out, usize capacity) {
    usize length = 0;
    bool code = false, cut = false;
    out[0] = 0;
    for (Str line; !cut && next_line(&text, &line);) {
        line = str_trim(line);
        if (str_begins(line, "```")) code = !code;
        if (!line.len || str_begins(line, "```")) continue;
        while (!code && line.len > 1 && line.ptr[0] == '#') line = str_trim(Str(line.ptr + 1, line.len - 1));
        const bool item = !code && line.len > 2 && (line.ptr[0] == '-' || line.ptr[0] == '*') && line.ptr[1] == ' ';
        if (item) line = str_trim(Str(line.ptr + 2, line.len - 2));
        if (length + 16 > capacity) {
            cut = true;
            break;
        }
        if (length) out[length++] = '\n';
        if (item) length += format(out + length, capacity - length, "\xE2\x80\xA2 ");
        one_line(line, out + length, capacity - length, !code);
        const usize written = std::strlen(out + length);
        cut = length + written + 8 > capacity && line.len + 1 > written;
        length += written;
    }
    if (!cut) return str_trim(text).len != 0;
    while (length && out[length - 1] != ' ' && out[length - 1] != '\n') --length; // at the end of a word
    if (length) out[length - 1] = 0;
    return true;
}

struct Clicked {
    Str file, note;
    bool whole = false;
};

// Of the words just declared. `picked`: those of them that are selected, where one can.
void words_menu(Str whole, Str copies, Str* note, const Str* picked = nullptr) {
    if (!whole.len || !ui::begin_context_menu("words_menu")) return;
    const Str said = picked && picked->len ? *picked : whole;
    if (picked && ui::menu_item(ui::Icon::Copy, "&Copia", ui::keys_text({Key::C, Mod_Ctrl}), {.enabled = picked->len != 0})) ui::clipboard_set(*picked);
    if (ui::menu_item(picked ? ui::Icon::None : ui::Icon::Copy, copies)) ui::clipboard_set(whole);
    if (ui::menu_item(ui::Icon::Note, "Metti nello Scratch&pad", {}, {.enabled = said.len < k_most_note})) *note = ui::frame_str(said);
    ui::end_menu();
}

Clicked one_stage(const Stage& stage, bool whole, bool last, bool goes_on, bool halted, ui::Color color, f32 width) {
    const ui::Theme& t = ui::theme();
    Clicked clicked;
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.gap = 0;
    ui::begin(row, 0, "stage");
    stage_sign(stage, goes_on, last, color, halted);
    ui::Style column;
    column.w = ui::px(max_of(60.0f, width - k_step));
    column.gap = 6;
    column.pad = ui::Edges{0, 0, 0, last ? 4.0f : 14.0f};
    ui::begin(column, 0, "stage_words");
    if (stage.said.len) {
        const usize all = stage.said.len * 2 + 64;
        char* words = static_cast<char*>(ui::frame_alloc(all, 1));
        const bool cut = plain_words(stage.said, words, whole ? all - 8 : min_of<usize>(all - 8, k_most_words)) && !whole;
        ui::TextStyle look;
        look.size = 14.5f;
        look.wrap = true;
        look.color_emoji = true;
        if (stage.kind == StageKind::Choice) look.font = t.font_medium;
        const u64 id = ui::make_id("said");
        const ui::Signal s = ui::interact(id);
        if (stage.kind == StageKind::Heard) {
            card_begin(id, "said", color);
        } else {
            ui::Style box;
            box.w = ui::grow();
            ui::begin(box, id, "said");
        }
        if (cut) std::memcpy(words + std::strlen(words), " \xE2\x80\xA6", 5); // (there is room: it was cut there)
        ui::text(Str(words), look);
        ui::end();
        words_menu(stage.said, "&Copia", &clicked.note);
        if (cut && s.hovered) ui::set_cursor(ui::Cursor::Hand);
        clicked.whole = cut && s.clicked;
    }
    if (stage.reply.len) {
        ui::Style reply;
        reply.w = ui::px(min_of(ui::measure_text(stage.reply).width / ui::scale() + 20, max_of(60.0f, width - k_step)));
        reply.pad = ui::pad(9, 3);
        reply.radius = 7;
        reply.bg = gfx::mix(t.well, color, 0.22f);
        ui::begin(reply, 0, "reply");
        ui::TextStyle look;
        look.wrap = true;
        ui::text(stage.reply, look);
        ui::end();
    }
    if (stage.file_count || stage.commands) {
        ui::Style plates;
        plates.dir = ui::Dir::Row;
        plates.w = ui::grow();
        plates.gap = k_between;
        plates.cross = ui::Align::Center;
        ui::begin(plates, 0, "done");
        const f32 room = max_of(60.0f, width - k_step);
        f32 taken = 0;
        const auto place_for = [&](f32 wide) { // in this line, or in the one below
            if (taken > 0 && taken + wide > room) {
                ui::end();
                ui::begin(plates, 0, "done");
                taken = 0;
            }
            taken += wide + k_between;
        };
        const auto words_for = [&](Str words) {
            ui::TextStyle look;
            look.size = k_plate_text;
            return min_of(ui::measure_text(words, look).width / ui::scale() + 13 + 8 + 20, room);
        };
        for (u32 i = 0; i < min_of(stage.file_count, k_most_named); ++i) {
            place_for(plate_width(stage.files[i]));
            if (file_plate(stage.files[i])) clicked.file = stage.files[i].path;
        }
        if (stage.file_count > k_most_named) {
            place_for(30);
            ui::textf(ui::status_style(), "+%u", stage.file_count - k_most_named);
        }
        if (stage.ends_badly) {
            place_for(words_for(stage.failure));
            command_plate("failed", stage.failure, t.error, t.error, stage.failure);
        }
        const bool runs = goes_on && stage.running.len; // (of a turn that was stopped it has not ended either)
        if (runs) {
            place_for(words_for(stage.running));
            command_plate("runs", stage.running, color, t.text, stage.running);
        }
        if (const u32 ended = stage.commands - runs) {
            place_for(40);
            command_plate("ran", ui::number(ended), t.text_muted, t.text_muted, stage.did);
        }
        ui::end();
    }
    ui::end();
    ui::end();
    return clicked;
}

// A question that is closed. Clicked: it opens.
bool closed_row(const TurnRow& turn, f32 side) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("turn");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.h = ui::px(k_row);
    row.pad = ui::Edges{side + k_card, 0, side + 15, 0};
    row.gap = 9;
    row.cross = ui::Align::Baseline;
    row.bg = gfx::fade(t.control, ui::animate(id, 0, s.hovered ? 0.7f : 0.0f, 30.0f));
    row.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(row, id, "turn");
    const Str asked = turn.asked[0] ? Str(turn.asked) : Str("Prima");
    ui::access_describe(AccessRole::ListItem, asked);
    ui::TextStyle words;
    words.ellipsis = true;
    words.color_emoji = true;
    words.color = gfx::mix(t.text_muted, t.text, 0.45f);
    ui::text(asked, words);
    ui::spacer();
    if (turn.failed) ui::icon(ui::Icon::Warning, t.error, 13);
    line_counts(turn.added, turn.removed);
    char time[40];
    time_at(turn.began, time);
    ui::Style when; // the lines are one under the other
    when.min_w = 46;
    when.cross = ui::Align::End;
    ui::begin(when, 0, "when");
    ui::text(ui::frame_str(time), ui::status_style());
    ui::end();
    ui::end();
    return s.clicked || (f.keys && ui::key_struck(Key::Enter));
}

// As it was written, line by line. Of several empty lines one is left; `capacity` cuts it, not inside a letter.
void as_written(Str text, char* out, usize capacity) {
    usize length = 0;
    u32 breaks = 0;
    text = str_trim(text);
    for (usize i = 0; i < text.len; ++i) {
        const char c = text.ptr[i];
        if (c == '\r') continue;
        breaks = c == '\n' ? breaks + 1 : 0;
        if (breaks > 2) continue;
        if (length + 5 > capacity) { // (three for the sign that it goes on, and the end)
            if (utf8_inside(c))
                while (length && utf8_inside(out[--length])) {} // and the first of its bytes
            std::memcpy(out + length, "\xE2\x80\xA6", 3);
            length += 3;
            break;
        }
        out[length++] = c == '\t' ? ' ' : c;
    }
    out[length] = 0;
}

// The room around a card, so that it stands on the page.
void around_card(f32 side) {
    ui::Style around;
    around.w = ui::grow();
    around.pad = ui::Edges{side, 8, side, 0};
    ui::begin(around, 0, "around");
}

bool asked_card(const Reading& r, ui::Color color, f32 side, Str* note) {
    around_card(side);
    const u64 id = ui::make_id("open_turn");
    const ui::Signal s = ui::interact(id);
    card_begin(id, "asked_whole", color);
    ui::TextStyle words;
    words.size = 14.5f;
    words.wrap = true;
    words.color_emoji = true;
    constexpr usize k_most = 3000; // a whole file may have been pasted there
    char* text = static_cast<char*>(ui::frame_alloc(k_most, 1));
    as_written(r.asked.len ? r.asked : Str("Prima"), text, k_most);
    ui::text(Str(text), words);
    char time[40];
    time_at(r.began, time);
    ui::Style when; // on the first line of the words
    when.pad = ui::Edges{0, 2, 0, 0};
    ui::begin(when, 0, "when");
    ui::text(ui::frame_str(time), ui::status_style());
    ui::end();
    ui::end();
    words_menu(r.asked, "&Copia", note);
    ui::end();
    return s.clicked;
}

// What was sent and is not in the conversation yet, as it will be there; and beside it where it is.
void sent_card(Sent* sent, u32 which, const Repo& repo, f32 side, ReadingSignal* out) {
    const ui::Theme& t = ui::theme();
    const SentItem& item = sent->items[which];
    ui::push_id(which + 1);
    const u64 id = ui::make_id("sent");
    around_card(side);
    card_begin(id, "sent", ui::group_color(repo.color), item.state == SentState::Quiet);
    ui::TextStyle words;
    words.size = 14.5f;
    words.wrap = true;
    words.color_emoji = true;
    words.color = gfx::mix(t.text_muted, t.text, 0.6f);
    ui::text(ui::frame_str(item.words), words);
    ui::Style state;
    state.dir = ui::Dir::Row;
    state.gap = 8;
    state.cross = ui::Align::Center;
    if (item.state != SentState::Quiet) state.pad = ui::Edges{0, 2, 0, 0};
    ui::begin(state, 0, "sent_state");
    bool gone = false;
    if (item.state == SentState::Quiet) {
        if (ui::button(ui::Icon::Terminal, "Guarda nel terminal", ui::ButtonKind::Ghost)) out->terminal = true;
        gone = ui::icon_button(ui::Icon::Close, "sent_gone");
        ui::tooltip("Toglila da qui");
    } else {
        if (item.state == SentState::Going) working_sign(ui::group_color(repo.color));
        ui::text(item.state == SentState::Going ? "mandato" : "in coda", ui::status_style());
    }
    ui::end();
    ui::end();
    if (item.state == SentState::Queue) ui::tooltip("Claude lavora: la legge appena pu\xC3\xB2");
    ui::end();
    ui::pop_id();
    if (gone) sent_forget(sent, which);
}

// It has begun, and has not said nor done anything yet.
void begins_row(ui::Color color, f32 side) {
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.pad = ui::Edges{side, 16, side, 16};
    ui::begin(row, 0, "begins");
    Stage begun;
    stage_sign(begun, true, true, color);
    ui::TextStyle words;
    words.size = 14.5f;
    words.color = ui::theme().text_muted;
    ui::text("Ci pensa", words);
    ui::end();
}

// Of the field: to send, or to stop. `lit`: there is something to send.
bool round_button(ui::Icon icon, Str name, bool enabled, bool lit, ui::Color color, Str tip) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id(name);
    ui::begin_disabled(!enabled);
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    const f32 hot = ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f), on = ui::animate(id, 1, lit ? 1.0f : 0.0f, 24.0f);
    ui::Style button;
    button.w = button.h = ui::px(32);
    button.radius = 8;
    button.main = button.cross = ui::Align::Center;
    button.bg = gfx::mix(gfx::mix(t.control, t.control_hover, hot), gfx::mix(color, t.text, hot * 0.2f), on);
    button.ring = f.visible ? ui::Ring::Outside : ui::Ring::None;
    ui::begin(button, id, "round_button");
    ui::access_describe(AccessRole::Button, name);
    ui::icon(icon, gfx::mix(t.text, t.well, on));
    ui::end();
    ui::end_disabled();
    if (tip.len) ui::tooltip(tip);
    if (s.hovered) ui::set_cursor(ui::Cursor::Hand);
    return s.clicked || (f.keys && (ui::key_struck(Key::Space) || ui::key_struck(Key::Enter)));
}

void field_row(Reading* r, const Chat& chat, ui::Color color, Str question, f32 height, f32 side, bool take_focus, ReadingSignal* out) {
    const ui::Theme& t = ui::theme();
    const Talk* const talk = chat_talk(chat);
    const bool cut = chat_cut(chat), chooses = !cut && talk && talk->chooses && question.len, allows = !cut && !question.len && chat.doing == Doing::Asking && chat.terminal;
    if (question.len || allows || cut) {
        ui::Style strip;
        strip.dir = ui::Dir::Row;
        strip.w = ui::grow();
        strip.pad = ui::Edges{side + 6, 6, side - 8, 6};
        strip.gap = 8;
        strip.cross = ui::Align::Center;
        strip.bg = gfx::mix(t.surface, t.accent, 0.2f);
        ui::begin(strip, 0, "asks_whole");
        ui::TextStyle words;
        words.size = 14;
        words.font = t.font_medium;
        words.wrap = true;
        words.color_emoji = true;
        char permission[300] = "Chiede qualcosa"; // of a file its name is enough: the terminal has the rest
        if (talk && talk->wants[0]) format(permission, sizeof(permission), "Chiede il permesso: %s", std::strchr(talk->wants, ' ') ? Str(talk->wants) : path_name(talk->wants));
        ui::text(cut ? Str(k_cut) : question.len ? question : ui::frame_str(permission), words);
        if (cut) {
            ui::tooltip(k_why_cut);
            out->go_on = ui::button("Resume", ui::ButtonKind::Primary);
            ui::tooltip(k_what_goes_on);
            if (ui::icon_button(ui::Icon::Close, "heard")) out->heard = true;
            ui::tooltip("Non serve riprendere");
        } else if (chooses || allows) {
            if (ui::button(ui::Icon::Terminal, "Rispondi", ui::ButtonKind::Ghost)) out->terminal = true;
        } else {
            if (ui::icon_button(ui::Icon::Close, "heard")) out->heard = true;
            ui::tooltip("Non serve rispondere");
        }
        ui::end();
    } else {
        ui::separator();
    }
    ui::Style foot;
    foot.w = ui::grow();
    foot.pad = ui::Edges{side - 8, 12, side - 8, 12};
    foot.gap = 9;
    foot.bg = t.surface;
    if (!chat.terminal || chat.ended) foot.cross = ui::Align::Center;
    ui::begin(foot, 0, "write");
    if (!chat.terminal || chat.ended) {
        out->wake = ui::button(ui::Icon::Refresh, "Riprendi", ui::ButtonKind::Ghost);
    } else {
        const bool at_work = chat.doing == Doing::Working;
        if (at_work && talk && talk->began) { // for how long
            ui::Style line;
            line.dir = ui::Dir::Row;
            line.gap = 9;
            line.pad = ui::Edges{6, 0, 0, 0};
            line.cross = ui::Align::Center;
            ui::begin(line, 0, "at_work_for");
            live_sign(color);
            const i64 seconds = clamp<i64>(time_now() - talk->began, 0, 360000);
            char words[60];
            if (seconds < 3600) format(words, sizeof(words), "Claude lavora da %lld:%02lld", static_cast<long long>(seconds / 60), static_cast<long long>(seconds % 60));
            else format(words, sizeof(words), "Claude lavora da %lld:%02lld:%02lld", static_cast<long long>(seconds / 3600), static_cast<long long>(seconds / 60 % 60), static_cast<long long>(seconds % 60));
            ui::text(ui::frame_str(words), ui::status_style());
            ui::end();
        }
        // While there is something to answer in the terminal the keyboard is here all the same, and its Enter goes there.
        const bool can = !chooses && !allows;
        const u64 field = ui::make_id(k_field), waits = ui::make_id("answers"), now = ui::focus();
        if (take_focus || now == field || now == waits)
            if (const u64 to = can ? field : waits; now != to) ui::set_focus(to);
        if (!can && ui::focusable(waits).keys && ui::key_struck(Key::Enter)) out->terminal = true;
        const bool grown = can && r->draft_grown;
        if (grown) {
            const u32 end = static_cast<u32>(std::strlen(r->draft));
            ui::field_focus(field, end, end);
            r->draft_grown = false;
        }
        out->pastes = can && ui::focus() == field && ui::key_pressed(Key::V, Mod_Ctrl); // (a text the field takes by itself)
        ui::Style well;
        well.dir = ui::Dir::Row;
        well.w = ui::grow();
        well.pad = ui::Edges{7, 6, 6, 6};
        well.gap = 6;
        well.cross = ui::Align::End;
        well.radius = 8;
        well.border = 1;
        well.bg = t.well;
        well.border_color = gfx::mix(t.border, color, ui::animate(ui::make_id("write_in"), 0, ui::focus() == field ? 1.0f : 0.0f, 24.0f));
        ui::begin(well, 0, "write_in");
        ui::begin_disabled(!can);
        ui::AreaDesc desc; // it grows with what is written, and leaves most of the place to what one reads
        desc.rows = 1;
        desc.most_rows = clamp(std::floor(height * 0.4f / 19), 2.0f, 10.0f);
        desc.enter_confirms = true;
        desc.bare = true; // the frame is the one around
        desc.size = 15;
        desc.placeholder = at_work && can ? "Scrivi: lo legge appena pu\xC3\xB2" : "Scrivi a Claude";
        const usize before = std::strlen(r->draft);
        ui::Style words; // the frame is the one around, with the button in it
        words.w = ui::grow();
        words.pad = ui::pad(0, 2);
        ui::begin(words, 0, "words");
        out->send = ui::text_area(k_field, r->draft, sizeof(r->draft), desc) && str_trim(Str(r->draft)).len;
        out->full = ui::field_full();
        const bool works = can && at_work, empty = !str_trim(Str(r->draft)).len;
        if (ui::field_ended() == Key::Escape && works) out->stop = true;
        const bool sends = ui::field_ended() == Key::Enter;
        ui::end();
        if (sends) ui::set_focus(field); // one goes on writing, also when there was nothing to send
        if (works && empty) { // in the place of the other: there is nothing to send, and the field is as wide as before
            if (round_button(ui::Icon::Stop, "stop", true, false, color, "Stop (Esc)")) out->stop = true;
        } else if (round_button(ui::Icon::ArrowRight, "send", !empty, !empty, color, empty ? Str() : Str("Manda (Invio)"))) {
            out->send = true;
        }
        out->written = grown || std::strlen(r->draft) != before;
        ui::end_disabled();
        ui::end();
        out->typing = ui::focus() == field || ui::focus() == waits;
    }
    ui::end();
}

// The keyboard is on something of the page: a question, the answer one was copying from.
bool keyboard_in(const ui::Rect& page) {
    const u64 now = ui::focus();
    if (!now || now == ui::make_id(k_field) || now == ui::make_id("answers")) return false;
    const ui::Rect on = ui::last_rect(now);
    return gfx::rect_h(on) > 0 && on.x0 >= page.x0 && on.x1 <= page.x1 && on.y0 < page.y1 && on.y1 > page.y0;
}

// The keyboard is there and one begins to write: it is an answer,
// wherever one had clicked. The letters of this frame would be of nobody: they are put there. A space is for what the keyboard is on.
bool writes_from(Reading* r, const ui::Rect& page) {
    const ui::Input& in = ui::input(); // (nothing, under a menu that is open)
    if (!in.char_count || in.chars[0] <= ' ' || !keyboard_in(page)) return false;
    usize at = std::strlen(r->draft);
    for (u32 i = 0; i < in.char_count && at + 5 < sizeof(r->draft); ++i)
        if (in.chars[i] >= ' ') at += utf8_put(in.chars[i], r->draft + at);
    r->draft[at] = 0;
    r->draft_grown = true;
    return true;
}

} // namespace

ReadingSignal reading_page(Reading* r, const Chat& chat, const Repo& repo, const Lettering& text, f32 width, f32 height, bool take_focus) {
    const ui::Theme& t = ui::theme();
    ReadingSignal out;
    const ui::Color color = ui::group_color(repo.color);
    const f32 least = width < 480 ? 18.0f : 32.0f, room = clamp(width - 2 * least, 80.0f, 820.0f), side = std::floor(max_of(least, (width - room) * 0.5f)); // as ui::reader does
    const u64 area = ui::make_id("reading"), all = ui::make_id("all");
    const ui::Rect view = ui::last_rect(area), content = ui::last_rect(all);
    if (gfx::rect_h(view) > 0 && gfx::rect_h(content) > 0) { // it follows what comes, unless one has gone up to read
        const bool end = content.y1 <= view.y1 + 2;
        const ui::Input& in = ui::input();
        const bool wheel = in.wheel > 0 && gfx::rect_contains(view, in.mouse_x, in.mouse_y), same = std::abs(gfx::rect_h(content) - r->height) < 1;
        if (wheel || (!end && content.y0 > r->top + 1 && same)) r->at_end = false;
        else if (end && !r->bring_for) r->at_end = true; // (a question that was just opened is not laid out yet)
        const f64 high = static_cast<f64>(gfx::rect_h(content) / ui::scale());
        if (r->at_end && !end) ui::scroll_to("reading", high - 1, high);
        if (r->bring_for && !r->turned) { // what was open above it has closed: the others have moved
            const f64 at = static_cast<f64>(r->bring) * k_row - static_cast<f64>(r->bring_at);
            ui::scroll_to("reading", max_of(at, 0.0), max_of(at, 0.0) + static_cast<f64>(gfx::rect_h(view) / ui::scale()));
            if (--r->bring_for) app::request_frame();
        }
        const u64 field = ui::make_id(k_field); // one reads with the keys of the pages, without leaving what one writes
        const i32 page = ui::focus() != field && !keyboard_in(view) ? 0 : ui::key_pressed(Key::PageDown) ? 1 : ui::key_pressed(Key::PageUp) ? -1 : 0;
        if (page) {
            const f64 k = static_cast<f64>(ui::scale()), seen = static_cast<f64>(gfx::rect_h(view)) / k, at = max_of(0.0, static_cast<f64>(view.y0 - content.y0) / k + page * seen * 0.9);
            ui::scroll_to("reading", at, at + seen);
            if (page < 0) r->at_end = false;
        }
        r->top = content.y0;
        r->height = gfx::rect_h(content);
    }
    ui::begin_scroll("reading", {.w = ui::grow(), .h = ui::grow(), .bg = t.well});
    ui::Style column;
    column.w = ui::grow();
    ui::begin(column, all, "all_of_it");
    const u32 before = r->open >= 0 ? static_cast<u32>(r->open) : r->row_count;
    i32 opens = -1;
    const auto rows = [&](u32 from, u32 to) { // those far from what is in view are only room
        const f32 k = ui::scale(), row = k_row * k;
        const u64 id = ui::make_id(from ? "after" : "before");
        const ui::Rect at = ui::last_rect(id);
        u32 first = from, last = to;
        if (gfx::rect_h(at) > 0 && gfx::rect_h(view) > 0) {
            const f32 high = gfx::rect_h(view);
            first = min_of(from + static_cast<u32>(max_of(0.0f, (view.y0 - high - at.y0) / row)), to);
            last = clamp(from + static_cast<u32>(max_of(0.0f, (view.y1 + high - at.y0) / row)) + 1, first, to);
        } else {
            first = to - min_of(to - from, 60u);
        }
        ui::Style list;
        list.w = ui::grow();
        ui::begin(list, id, "turns");
        const auto skip = [](u32 count) {
            ui::Style none;
            none.h = ui::px(static_cast<f32>(count) * k_row);
            if (count) ui::box(none, 0, "skipped");
        };
        skip(first - from);
        for (u32 i = first; i < last; ++i) {
            ui::push_id(i + 1);
            if (closed_row(r->rows[i], side)) {
                opens = static_cast<i32>(i);
                r->bring = opens;
                r->bring_at = (at.y0 + static_cast<f32>(i - from) * row - view.y0) / k;
                r->bring_for = 3;
            }
            ui::pop_id();
        }
        skip(to - last);
        ui::end();
    };
    if (before) rows(0, before);
    if (r->open >= 0 && r->open < static_cast<i32>(r->row_count)) {
        ui::push_id(static_cast<u64>(r->open) + 1);
        if (asked_card(*r, color, side, &out.note) && r->row_count > 1) opens = r->open;
        const Stages& stages = r->stages;
        const bool works = chat_works(chat) && r->last;
        if (stages.count) {
            ui::Style steps;
            steps.w = ui::grow();
            steps.pad = ui::Edges{side, 16, side, stages.answer.len ? 0.0f : 10.0f};
            ui::begin(steps, 0, "stages");
            if (r->from) {
                char words[60];
                format(words, sizeof(words), "Altre %u prima", r->from);
                if (ui::button(ui::Icon::ArrowUp, ui::frame_str(words), ui::ButtonKind::Ghost)) {
                    r->from -= min_of(r->from, k_stages_shown * 2);
                    r->at_end = false;
                    app::request_frame();
                }
            }
            const bool halted = !stages.answer.len && (r->stopped || (r->last && chat_cut(chat)));
            for (u32 i = r->from; i < stages.count; ++i) {
                ui::push_id(i + 1);
                const bool last = i + 1 == stages.count;
                const Clicked c = one_stage(stages.items[i], r->whole == static_cast<i32>(i), last, last && works, last && halted, color, room);
                if (c.file.len) out.file = c.file;
                if (c.note.len) out.note = c.note;
                if (c.whole) {
                    r->whole = static_cast<i32>(i);
                    app::request_frame();
                }
                ui::pop_id();
            }
            ui::end();
        }
        if (stages.answer.len) {
            ui::ReaderLook look;
            look.font_mono = lettering_font(text);
            look.link = color;
            look.code = code_colors();
            ui::Style page;
            page.w = ui::grow();
            page.h = ui::px(r->answer.height > 0 ? std::ceil(static_cast<f32>(r->answer.height) / ui::scale()) + 46 : 200); // as tall as it is: it is this that scrolls
            ui::begin(page, 0, "answer");
            const f64 was = r->answer.height;
            const ui::ReaderSignal s = ui::reader(&r->answer, look, {.name = "Risposta"});
            if (r->answer.height != was) ui::request_frame_in(0);
            if (s.link.len) out.link = s.link;
            ui::end();
            const Str picked = ui::reader_selected(r->answer);
            words_menu(stages.answer, "Copia &tutta la risposta", &out.note, &picked);
        }
        const Str asks = stages.question;
        if (asks.len && (!r->last || !chat_question(chat).len)) { // it has been answered, or needs no answer: a line as the others
            ui::Style line;
            line.w = ui::grow();
            line.pad = ui::Edges{side, 0, side, 18};
            ui::begin(line, 0, "asked_then");
            ui::TextStyle words;
            words.size = 15;
            words.wrap = true;
            words.font = t.font_medium;
            char* plain = static_cast<char*>(ui::frame_alloc(asks.len + 1, 1));
            one_line(asks, plain, asks.len + 1, true);
            ui::text(Str(plain), words);
            ui::end();
        }
        if (r->stopped) {
            ui::Style line;
            line.dir = ui::Dir::Row;
            line.w = ui::grow();
            line.gap = 7;
            line.cross = ui::Align::Baseline;
            line.pad = ui::Edges{side, 0, side, 16};
            ui::begin(line, 0, "stopped");
            ui::icon(ui::Icon::Stop, t.text_muted, 13);
            ui::text("Interrotta", ui::status_style());
            ui::end();
        }
        ui::pop_id();
        if (before + 1 < r->row_count) rows(before + 1, r->row_count);
        if (works && !stages.count && !stages.answer.len && !r->sent.count) begins_row(color, side);
    }
    if (const f64 wait = sent_wait(&r->sent, chat_works(chat), ui::now()); wait > 0) ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
    for (u32 i = 0; i < r->sent.count; ++i) sent_card(&r->sent, i, repo, side, &out);
    ui::Style under; // the last thing does not stand on the field
    under.h = ui::px(14);
    ui::box(under);
    ui::end();
    ui::end_scroll();
    if (opens >= 0) reading_open(r, opens);
    const bool can_write = chat.terminal && !chat.ended && chat.doing != Doing::Asking;
    if (opens >= 0) ui::spend_keys(); // the Enter that opens it does not send what is written
    take_focus = take_focus || opens >= 0 || (can_write && writes_from(r, view));
    const bool answered = r->sent.count && r->sent.items[r->sent.count - 1].state != SentState::Quiet; // the question waits no more
    field_row(r, chat, color, answered ? Str() : chat_question(chat), height, side, take_focus, &out);
    return out;
}

} // namespace orbit
