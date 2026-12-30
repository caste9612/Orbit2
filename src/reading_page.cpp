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

struct Rail {
    ui::Color dot, line;
    bool above = false, below = false;
};

// The dot of a stage, on the line that goes from one to the next.
void paint_rail(void* user, gfx::DrawList* list, ui::Rect r) {
    const Rail& rail = *static_cast<const Rail*>(user);
    const f32 k = ui::scale(), x = std::round(r.x0 + 4 * k), y = std::round(r.y0 + 10 * k), wide = max_of(1.0f, std::round(k)), size = std::round(4 * k);
    if (rail.above) gfx::draw_rect(list, ui::Rect{x, r.y0, x + wide, y - size - 2 * k}, rail.line);
    if (rail.below) gfx::draw_rect(list, ui::Rect{x, y + size + 2 * k, x + wide, r.y1}, rail.line);
    const f32 middle = x + wide * 0.5f;
    gfx::draw_rect(list, ui::Rect{middle - size, y - size, middle + size, y + size}, rail.dot, size);
}

constexpr f32 k_plate_text = 13, k_between = 6;

f32 plate_width(const TurnFile& file) { // to know where a line of them is full
    ui::TextStyle name, counts = ui::status_style();
    name.size = k_plate_text;
    char lines[40];
    format(lines, sizeof(lines), "+%u  -%u", file.added, file.removed);
    counts.font = ui::theme().font_mono;
    return (ui::measure_text(path_name(file.path), name).width + (file.added || file.removed ? ui::measure_text(lines, counts).width : 0.0f)) / ui::scale() + 24;
}

// What was touched, on a plate of its own that is clicked.
bool file_plate(const TurnFile& file) {
    const ui::Theme& t = ui::theme();
    ui::push_id(hash_str(file.path));
    const u64 id = ui::make_id("file");
    const ui::Signal s = ui::interact(id);
    ui::Style plate;
    plate.dir = ui::Dir::Row;
    plate.h = ui::px(23);
    plate.pad = ui::pad(8, 0);
    plate.gap = 7;
    plate.cross = ui::Align::Baseline;
    plate.radius = 2;
    plate.bg = gfx::mix(t.surface, t.control_hover, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    ui::begin(plate, id, "touched");
    const Str name = ui::frame_str(path_name(file.path));
    ui::access_describe(AccessRole::Button, name);
    ui::TextStyle words;
    words.size = k_plate_text;
    ui::text(name, words);
    line_counts(file.added, file.removed);
    ui::end();
    ui::tooltip(file.path);
    if (s.hovered) ui::set_cursor(ui::Cursor::Hand);
    ui::pop_id();
    return s.clicked;
}

void small_plate(Str which, ui::Icon icon, Str words, ui::Color sign, ui::Color color, Str tip) {
    const u64 id = ui::make_id(which);
    ui::interact(id);
    ui::Style plate;
    plate.dir = ui::Dir::Row;
    plate.h = ui::px(23);
    plate.pad = ui::pad(2, 0);
    plate.gap = 5;
    plate.cross = ui::Align::Baseline;
    ui::begin(plate, id, "plate");
    ui::icon(icon, sign, 13);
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

Clicked one_stage(const Stage& stage, bool whole, bool first, bool last, bool goes_on, ui::Color color, f32 width) {
    const ui::Theme& t = ui::theme();
    Clicked clicked;
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.gap = 0;
    ui::begin(row, 0, "stage");
    Rail* rail = static_cast<Rail*>(ui::frame_alloc(sizeof(Rail), alignof(Rail)));
    rail->line = t.border;
    rail->dot = goes_on ? color : stage.ends_badly ? t.error : stage.kind == StageKind::Work ? t.text_muted : t.text;
    rail->above = !first;
    rail->below = !last;
    ui::Style mark;
    mark.w = ui::px(22);
    mark.h = ui::pct(100);
    ui::canvas(mark, paint_rail, rail, 0, "rail");
    ui::Style column;
    column.w = ui::px(max_of(60.0f, width - 22));
    column.gap = 6;
    column.pad = ui::Edges{0, 0, 0, last ? 4.0f : 13.0f};
    ui::begin(column, 0, "stage_words");
    if (stage.said.len) {
        const usize all = stage.said.len * 2 + 64;
        char* words = static_cast<char*>(ui::frame_alloc(all, 1));
        const bool cut = plain_words(stage.said, words, whole ? all - 8 : min_of<usize>(all - 8, k_most_words)) && !whole;
        ui::TextStyle look;
        look.size = 14;
        look.wrap = true;
        look.color_emoji = true;
        if (stage.kind != StageKind::Work) look.font = t.font_medium;
        const u64 id = ui::make_id("said");
        ui::Style box;
        box.w = ui::grow();
        const ui::Signal s = ui::interact(id);
        ui::begin(box, id, "said");
        if (cut) std::memcpy(words + std::strlen(words), " \xE2\x80\xA6", 5); // (there is room: it was cut there)
        ui::text(Str(words), look);
        ui::end();
        words_menu(stage.said, "&Copia", &clicked.note);
        if (cut && s.hovered) ui::set_cursor(ui::Cursor::Hand);
        clicked.whole = cut && s.clicked;
    }
    if (stage.reply.len) {
        ui::Style reply;
        reply.w = ui::px(min_of(ui::measure_text(stage.reply).width / ui::scale() + 20, max_of(60.0f, width - 22)));
        reply.pad = ui::pad(9, 3);
        reply.radius = 2;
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
        ui::begin(plates, 0, "done");
        const f32 room = max_of(60.0f, width - 22);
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
            return min_of(ui::measure_text(words, look).width / ui::scale() + 24, room);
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
            small_plate("failed", ui::Icon::Close, stage.failure, t.error, t.error, stage.failure);
        }
        const bool runs = goes_on && stage.running.len; // (of a turn that was stopped it has not ended either)
        if (runs) {
            place_for(words_for(stage.running));
            small_plate("runs", ui::Icon::Terminal, stage.running, color, t.text, stage.running);
        }
        if (const u32 ended = stage.commands - runs) {
            place_for(40);
            small_plate("ran", ui::Icon::Terminal, ui::number(ended), t.text_muted, t.text_muted, stage.did);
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
    row.pad = ui::Edges{side, 0, side, 0};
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

bool asked_band(const Reading& r, f32 side, Str* note) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("open_turn");
    const ui::Signal s = ui::interact(id);
    ui::Style band;
    band.dir = ui::Dir::Row;
    band.w = ui::grow();
    band.pad = ui::Edges{side, 11, side, 11};
    band.gap = 14;
    band.bg = gfx::mix(t.surface, t.control, 0.6f);
    ui::begin(band, id, "asked_whole");
    ui::TextStyle words;
    words.size = 14;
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
    return s.clicked;
}

// What was sent and is not in the conversation yet, as it will be there; and beside it where it is.
void sent_band(Sent* sent, u32 which, const Repo& repo, f32 side, ReadingSignal* out) {
    const ui::Theme& t = ui::theme();
    const SentItem& item = sent->items[which];
    ui::push_id(which + 1);
    const u64 id = ui::make_id("sent");
    ui::Style band;
    band.dir = ui::Dir::Row;
    band.w = ui::grow();
    band.pad = ui::Edges{side, 11, item.state == SentState::Quiet ? side - 8 : side, 11};
    band.gap = 14;
    if (item.state == SentState::Quiet) band.cross = ui::Align::Center;
    band.bg = gfx::mix(t.surface, t.control, 0.6f);
    ui::begin(band, id, "sent");
    ui::TextStyle words;
    words.size = 14;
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
        if (item.state == SentState::Going) working_sign(repo_color(repo.color));
        ui::text(item.state == SentState::Going ? "mandato" : "in coda", ui::status_style());
    }
    ui::end();
    ui::end();
    if (item.state == SentState::Queue) ui::tooltip("Claude lavora: la legge appena pu\xC3\xB2");
    ui::pop_id();
    if (gone) sent_forget(sent, which);
}

// It has begun, and has not said nor done anything yet.
void begins_row(ui::Color color, f32 side) {
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.pad = ui::Edges{side, 16, side, 16};
    row.gap = 9;
    row.cross = ui::Align::Center;
    ui::begin(row, 0, "begins");
    working_sign(color);
    ui::text("Ci pensa", ui::status_style());
    ui::end();
}

void field_row(Reading* r, const Chat& chat, Str question, f32 height, f32 side, bool take_focus, ReadingSignal* out) {
    const ui::Theme& t = ui::theme();
    const Talk* const talk = chat_talk(chat);
    const bool chooses = talk && talk->chooses && question.len, allows = !question.len && chat.doing == Doing::Asking && chat.terminal;
    if (question.len || allows) {
        ui::Style strip;
        strip.dir = ui::Dir::Row;
        strip.w = ui::grow();
        strip.pad = ui::Edges{side, 5, 6, 5};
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
        ui::text(question.len ? question : ui::frame_str(permission), words);
        if (chooses || allows) {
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
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.pad = ui::Edges{side - 8, 9, side - 8, 9};
    foot.gap = 8;
    foot.cross = ui::Align::End;
    foot.bg = t.surface;
    ui::begin(foot, 0, "write");
    if (!chat.terminal || chat.ended) {
        ui::spacer();
        out->wake = ui::button(ui::Icon::Refresh, "Riprendi", ui::ButtonKind::Ghost);
        ui::spacer();
    } else {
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
        ui::begin_disabled(!can);
        ui::AreaDesc desc; // it grows with what is written, and leaves most of the place to what one reads
        desc.rows = 1;
        desc.most_rows = clamp(std::floor(height * 0.4f / 19), 2.0f, 10.0f);
        desc.enter_confirms = true;
        desc.placeholder = "Scrivi a Claude";
        const usize before = std::strlen(r->draft);
        out->send = ui::text_area(k_field, r->draft, sizeof(r->draft), desc) && str_trim(Str(r->draft)).len;
        out->full = ui::field_full();
        const bool works = can && chat.doing == Doing::Working, empty = !str_trim(Str(r->draft)).len;
        if (ui::field_ended() == Key::Escape && works) out->stop = true;
        if (ui::field_ended() == Key::Enter) ui::set_focus(field); // one goes on writing, also when there was nothing to send
        if (works && empty) { // in the place of the other: there is nothing to send, and the field is as wide as before
            if (ui::icon_button(ui::Icon::Stop, "stop")) out->stop = true;
            ui::tooltip("Stop (Esc)");
        } else {
            ui::begin_disabled(empty);
            if (ui::icon_button(ui::Icon::ArrowRight, "send")) out->send = true;
            ui::end_disabled();
            if (!empty) ui::tooltip("Manda (Invio)");
        }
        out->written = grown || std::strlen(r->draft) != before;
        ui::end_disabled();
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
    const ui::Color color = repo_color(repo.color);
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
        if (asked_band(*r, side, &out.note) && r->row_count > 1) opens = r->open;
        const Stages& stages = r->stages;
        const bool works = chat_works(chat) && r->last;
        if (stages.count) {
            ui::Style steps;
            steps.w = ui::grow();
            steps.pad = ui::Edges{side, 16, side, stages.answer.len ? 0.0f : 16.0f};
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
            for (u32 i = r->from; i < stages.count; ++i) {
                ui::push_id(i + 1);
                const bool last = i + 1 == stages.count;
                const Clicked c = one_stage(stages.items[i], r->whole == static_cast<i32>(i), i == r->from, last, last && works, color, room);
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
    for (u32 i = 0; i < r->sent.count; ++i) sent_band(&r->sent, i, repo, side, &out);
    ui::end();
    ui::end_scroll();
    if (opens >= 0) reading_open(r, opens);
    const bool can_write = chat.terminal && !chat.ended && chat.doing != Doing::Asking;
    if (opens >= 0) ui::spend_keys(); // the Enter that opens it does not send what is written
    take_focus = take_focus || opens >= 0 || (can_write && writes_from(r, view));
    const bool answered = r->sent.count && r->sent.items[r->sent.count - 1].state != SentState::Quiet; // the question waits no more
    field_row(r, chat, answered ? Str() : chat_question(chat), height, side, take_focus, &out);
    return out;
}

} // namespace orbit
