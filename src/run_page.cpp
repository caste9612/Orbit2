#include "run_page.h"

#include "clock.h"
#include "commands.h"
#include "signs.h"

#include <cmath>
#include <cstring>

namespace orbit {
namespace {

constexpr u32 k_most_found = 8; // of those that nobody has asked for: beyond, it is a list to be read
constexpr f32 k_widest_name = 120;

struct Asking { // the dialog
    RunList list;
    bool opens = false;
    bool to_last = false; // the keyboard goes to the row that has just been added
    char wrong[160] = "";
    char folder[600] = ""; // of which repository
    RunList was;           // what the file said when `list` was made of it
};
Asking g;

template <typename... A> Str words(const char* text, A... parts) { // until the end of the frame
    Scratch scratch;
    return ui::frame_str(push_strf(scratch.arena, text, parts...));
}

bool known(const RunList& list, const RunEntry& e) {
    for (u32 i = 0; i < list.count; ++i)
        if (run_same(list.items[i], e)) return true;
    return false;
}

// How long it has been going, and a frame when that changes.
Str going_for(const Run& run) {
    char time[40];
    time_for(run.started, time);
    const i64 so_far = time_now() - run.started;
    if (!g_still_time) ui::request_frame_in(so_far < 60 ? 1.0f : static_cast<f32>(60 - so_far % 60));
    return ui::frame_str(time);
}

Str lasted(const Run& run) {
    char time[40];
    time_for(time_now() - run.lasted, time);
    return ui::frame_str(time);
}

bool same_entry(const RunEntry& a, const RunEntry& b) { return run_same(a, b) && str_eq(a.name, b.name); }
bool has_entry(const RunList& list, const RunEntry& e) {
    for (u32 i = 0; i < list.count; ++i)
        if (same_entry(list.items[i], e)) return true;
    return false;
}

// The file says something else than when the dialog was opened: a chat has written in it, or what was wrong in it was put right. What is new there
// comes in and what is gone goes, and what the user has written here stays: saved as they were, they would take the place of those.
void take_news(const RunList& now) {
    bool other = now.count != g.was.count, came = false;
    for (u32 i = 0; i < now.count && !other; ++i) other = !same_entry(now.items[i], g.was.items[i]);
    if (!other) return;
    u32 kept = 0;
    for (u32 i = 0; i < g.list.count; ++i)
        if (!has_entry(g.was, g.list.items[i]) || has_entry(now, g.list.items[i])) g.list.items[kept++] = g.list.items[i];
    g.list.count = kept;
    for (u32 i = 0; i < now.count; ++i) {
        if (has_entry(g.was, now.items[i]) || known(g.list, now.items[i])) continue;
        if (!came) { // the empty lines give their place
            came = true;
            kept = 0;
            for (u32 k = 0; k < g.list.count; ++k)
                if (str_trim(g.list.items[k].command).len || str_trim(g.list.items[k].name).len) g.list.items[kept++] = g.list.items[k];
            g.list.count = kept;
        }
        if (g.list.count < k_most_entries) g.list.items[g.list.count++] = now.items[i];
    }
    g.was = now;
    app::request_frame();
}

void state_sign(const Run& run, ui::Color color) {
    if (run_goes(run)) working_sign(color);
    else if (run_failed(run)) ui::icon(ui::Icon::Error, removed_color(), 14); // (a cross beside a name would be there to close it)
    else if (run.stopped) ui::icon(ui::Icon::Stop, ui::theme().text_muted, 13);
    else ui::icon(ui::Icon::Check, added_color(), 13);
}

void start(Repo* r, const RunEntry& e) {
    if (!run_start(r->runs, e)) ui::toast("Ne girano gi\xC3\xA0 quattro: prima fermane uno", ui::TagKind::Warn);
}

// One of the list: what it is called and what it does. Those that go are shown, the others start.
bool row(Repo* r, const RunEntry& e, u32 at) {
    const ui::Theme& t = ui::theme();
    ui::push_id(at + 1);
    const u64 id = ui::make_id("run_row");
    const ui::Signal s = ui::interact(id);
    const ui::PopupItem item = ui::popup_item(id, s.hovered);
    const i32 place = run_place(*r->runs, e);
    const bool goes = place >= 0 && run_goes(r->runs->live[place]);
    ui::Style line;
    line.dir = ui::Dir::Row;
    line.w = ui::grow();
    line.h = ui::px(32);
    line.gap = 10;
    line.pad = ui::pad(12, 0);
    line.cross = ui::Align::Center;
    line.bg = item.highlighted ? t.control_hover : ui::Color{};
    ui::begin(line, id, "run_row");
    ui::access_describe(AccessRole::MenuItem, e.name, e.command);
    ui::Style sign;
    sign.w = ui::px(15);
    sign.cross = ui::Align::Center;
    ui::begin(sign, 0, "sign");
    if (goes) working_sign(ui::group_color(r->color));
    else ui::icon(ui::Icon::Play, added_color(), 13);
    ui::end();
    ui::TextStyle name;
    name.ellipsis = true;
    ui::text(e.name, name);
    ui::Style rest;
    rest.w = ui::grow();
    rest.cross = ui::Align::End;
    ui::begin(rest, 0, "does");
    if (goes) {
        ui::text(going_for(r->runs->live[place]), ui::status_style());
    } else if (!str_eq(e.name, e.command)) {
        ui::TextStyle does;
        does.font = t.font_mono;
        does.size = 12;
        does.color = t.text_muted;
        does.ellipsis = true;
        ui::text(e.command, does);
    }
    ui::end();
    ui::end();
    ui::pop_id();
    if (!s.clicked && !item.chosen) return false;
    if (goes) {
        r->runs->shown = true;
        r->runs->current = static_cast<u32>(place);
        app::request_frame();
    } else {
        start(r, e);
    }
    return true;
}

bool last_row() {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("configure");
    const ui::Signal s = ui::interact(id);
    const ui::PopupItem item = ui::popup_item(id, s.hovered);
    ui::Style line;
    line.dir = ui::Dir::Row;
    line.w = ui::grow();
    line.h = ui::px(32);
    line.gap = 10;
    line.pad = ui::pad(12, 0);
    line.cross = ui::Align::Center;
    line.bg = item.highlighted ? t.control_hover : ui::Color{};
    ui::begin(line, id, "configure");
    ui::access_describe(AccessRole::MenuItem, "Configura");
    ui::icon(ui::Icon::Adjust, t.text_muted, 15);
    ui::text("Configura\xE2\x80\xA6");
    ui::end();
    return s.clicked || item.chosen;
}

void list_of_all(Repo* r, u64 list, ui::Rect under) {
    if (!ui::begin_popup(list, under, 340)) return;
    const Runs& runs = *r->runs;
    bool done = false;
    u32 at = 0;
    for (u32 i = 0; i < runs.list.count; ++i) done = row(r, runs.list.items[i], at++) || done;
    u32 found = 0;
    for (u32 i = 0; runs.found_ready && i < runs.found.count && found < k_most_found; ++i) {
        if (known(runs.list, runs.found.items[i])) continue;
        if (!found && at) ui::separator();
        if (!found++) {
            ui::Style head;
            head.pad = ui::Edges{12, 9, 12, 5};
            ui::begin(head, 0, "found");
            ui::text("Trovati nel repository", ui::status_style());
            ui::end();
        }
        done = row(r, runs.found.items[i], at++) || done;
    }
    if (at) ui::separator();
    if (last_row()) {
        run_ask();
        done = true;
    }
    ui::end_popup();
    if (done) ui::close_popup();
}

// A part of the button: the pointer lights that alone.
struct Part {
    bool pressed;
    u64 id;
};
Part begin_part(const char* kind, Str says, f32 pad, bool open = false) {
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id(kind);
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::Style part;
    part.dir = ui::Dir::Row;
    part.h = ui::px(28);
    part.pad = ui::pad(pad, 0);
    part.gap = 7;
    part.cross = ui::Align::Center;
    part.radius = t.radius;
    part.bg = open ? t.control_active : gfx::fade(t.control_hover, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    part.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(part, id, kind);
    ui::access_describe(AccessRole::Button, says);
    return {s.clicked || f.activated, id};
}

f32 name_width(Str name) { return min_of(std::ceil(ui::measure_text(name).width / ui::scale()), k_widest_name); }

// The last thing it wrote, for the chat, with what it was.
Str to_tell(const Run& run) {
    Scratch scratch;
    const Str lines = run_last_lines(run, 60, 4000, scratch.arena);
    constexpr const char* k_text = "`%s` non \xC3\xA8 riuscito (codice %i).%s\n\n```\n%s\n```\n";
    const char* const where = run.entry.folder[0] ? push_strf(scratch.arena, " Nella cartella %s.", run.entry.folder).ptr : "";
    return ui::frame_str(push_strf(scratch.arena, k_text, run.entry.command, run.code, where, lines));
}

bool tab(const Run& run, u32 at, bool chosen, ui::Color color) {
    const ui::Theme& t = ui::theme();
    ui::push_id(at + 1);
    const u64 id = ui::make_id("run_tab");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    ui::tooltip(run.entry.command);
    ui::Style style;
    style.dir = ui::Dir::Row;
    style.h = ui::grow();
    style.pad = ui::pad(14, 0);
    style.gap = 8;
    style.cross = ui::Align::Center;
    style.bg = chosen ? t.well : ui::Color{};
    style.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(style, id, "run_tab");
    ui::access_describe(AccessRole::TabItem, run.entry.name, {}, static_cast<u16>(chosen ? Access_Selected : 0));
    state_sign(run, color);
    ui::TextStyle name;
    name.ellipsis = true;
    name.color = chosen || s.hovered ? t.text : t.text_muted;
    if (chosen) name.font = t.font_medium;
    ui::text(run.entry.name, name);
    ui::end();
    ui::divider();
    ui::pop_id();
    return s.pressed || s.clicked || f.activated;
}

void add_entry(const RunEntry& e) {
    if (g.list.count == k_most_entries) return;
    g.list.items[g.list.count++] = e;
    app::request_frame();
}

bool save(Repo* r) {
    Scratch scratch;
    RunList* const out = push_new<RunList>(scratch.arena);
    for (u32 i = 0; i < g.list.count; ++i) {
        RunEntry e = g.list.items[i];
        if (!str_trim(e.command).len) continue;
        for (char& c : e.folder)
            if (c == '\\') c = '/';
        if (!str_trim(e.name).len) format(e.name, sizeof(e.name), "%s", run_name_of(e.command)); // whoever has not said what it is called has said what it does
        if (!run_folder_inside(e.folder)) {
            format(g.wrong, sizeof(g.wrong), "%s: la cartella deve stare nel repository", e.name);
            return false;
        }
        out->items[out->count++] = e;
    }
    runs_save(r->runs, *out);
    return true;
}

} // namespace

void run_go(Repo* r) {
    if (!r->runs) return;
    const RunEntry* const e = run_first(*r->runs);
    if (!e) return run_ask();
    const i32 place = run_place(*r->runs, *e);
    if (place >= 0 && run_goes(r->runs->live[place])) run_stop(r->runs, static_cast<u32>(place));
    else start(r, *e);
}

f32 run_button_width(const Repo& r, bool named) {
    if (!r.runs) return 0;
    const RunEntry* const e = run_first(*r.runs);
    return 60 + (named ? name_width(e ? Str(e->name) : Str("Run")) + 72 : 0);
}

void run_button(Model* m, Repo* r, bool named) {
    if (!r->runs) return;
    const ui::Theme& t = ui::theme();
    Runs& runs = *r->runs;
    const RunEntry* const e = run_first(runs);
    const i32 place = e ? run_place(runs, *e) : -1;
    Run* const run = place >= 0 ? &runs.live[place] : nullptr;
    const bool goes = run && run_goes(*run);
    const u64 list = ui::make_id("run_list");
    const bool open = ui::popup_is_open(list);
    ui::push_id(ui::make_id("run_button"));
    ui::Style place_of_it;
    place_of_it.dir = ui::Dir::Row;
    place_of_it.h = ui::grow();
    place_of_it.cross = ui::Align::Center;
    const u64 whole = ui::make_id("whole");
    ui::begin(place_of_it, whole, "run_button");
    ui::TextStyle name;
    name.ellipsis = true;
    ui::Style narrow;
    narrow.w = ui::px(name_width(e ? Str(e->name) : Str("Run")));
    bool opens = false;
    if (goes) { // the sign stops it, and its name shows what it writes
        const Part stop = begin_part("stop", "Stop", 7);
        ui::icon(ui::Icon::Stop, removed_color(), 14);
        ui::end();
        ui::tooltip(run->end_at > 0 ? Str("Si sta fermando: ancora, e finisce subito") : with_keys("Stop", k_run));
        if (stop.pressed) run_stop(&runs, static_cast<u32>(place));
        if (named) {
            const bool there = runs.shown && runs.current == static_cast<u32>(place);
            const Part output = begin_part("output", "Che cosa scrive", 5);
            ui::begin(narrow, 0, "name");
            ui::text(e->name, name);
            ui::end();
            ui::text(going_for(*run), ui::status_style());
            ui::end();
            ui::tooltip(there ? "Nascondi ci\xC3\xB2 che scrive" : "Mostra ci\xC3\xB2 che scrive");
            if (output.pressed) {
                runs.shown = !there;
                runs.current = static_cast<u32>(place);
                app::request_frame();
            }
        }
    } else {
        const Part play = begin_part("play", e ? Str(e->name) : Str("Run"), 7, !e && open);
        ui::icon(ui::Icon::Play, e ? added_color() : t.text_muted, 14);
        if (named) {
            ui::begin(narrow, 0, "name");
            ui::text(e ? Str(e->name) : Str("Run"), name);
            ui::end();
            if (run) state_sign(*run, ui::group_color(r->color));
        }
        ui::end();
        if (e) ui::tooltip(with_keys(e->command, k_run));
        if (play.pressed && e) start(r, *e);
        opens = play.pressed && !e;
    }
    const Part more = begin_part("more", "Che cosa lanciare", 6, open);
    opens_sign(open ? t.text : t.text_muted);
    ui::end();
    if (!open) ui::tooltip("Che cosa lanciare");
    ui::end();
    ui::pop_id();
    if (more.pressed || opens) {
        if (open) {
            ui::close_popup();
        } else {
            runs_look(&runs);
            ui::open_popup(list);
        }
    }
    list_of_all(r, list, ui::last_rect(whole));
    m->changed = m->changed || runs.changed;
}

RunPage run_page(Repo* r, const ui::TerminalDesc& look, Str chat) {
    const ui::Theme& t = ui::theme();
    Runs& runs = *r->runs;
    RunPage page;
    runs.current = min_of(runs.current, runs.count - 1);
    Run& run = runs.live[runs.current];
    const u32 which = runs.current;
    ui::push_id(ui::make_id("run_page"));
    ui::Style bar;
    bar.dir = ui::Dir::Row;
    bar.w = ui::grow();
    bar.h = ui::px(34);
    bar.pad = ui::Edges{0, 0, 3, 0};
    bar.cross = ui::Align::Center;
    bar.bg = t.surface;
    ui::begin(bar, 0, "run_bar");
    for (u32 i = 0; i < runs.count; ++i)
        if (tab(runs.live[i], i, i == runs.current, ui::group_color(r->color)) && i != runs.current) {
            runs.current = i;
            app::request_frame();
        }
    ui::spacer();
    const bool goes = run_goes(run), failed = run_failed(run);
    if (goes) ui::text(run.end_at > 0 ? Str("si ferma") : going_for(run), ui::status_style());
    else if (!failed) ui::text(run.stopped ? Str("fermato") : lasted(run), ui::status_style());
    ui::Style gap;
    gap.w = ui::px(8);
    ui::box(gap);
    bool again = false, stop = false, hide = false;
    if (goes) {
        stop = ui::icon_button(ui::Icon::Stop, "stop");
        ui::tooltip("Stop");
    } else {
        again = ui::icon_button(ui::Icon::Refresh, "again");
        ui::tooltip("Rerun");
    }
    hide = ui::icon_button(ui::Icon::Close, "hide");
    ui::tooltip(runs_going(runs) ? "Nascondi: chi gira continua" : "Chiudi");
    ui::end();
    ui::separator();
    if (run.terminal) {
        ui::push_id(which + 1);
        const u64 id = ui::make_id("##run_terminal");
        page.terminal = ui::terminal("##run_terminal", run.terminal, &run.view, look);
        if (goes && ui::focus() == id && ui::window_active() && ui::key_struck(Key::C, Mod_Ctrl)) run.interrupted_at = ui::now();
        if (!goes && ui::focus() == id && ui::window_active() && ui::key_struck(Key::Enter)) again = true;
        ui::pop_id();
    } else {
        ui::Style none;
        none.w = none.h = ui::grow();
        none.pad = ui::pad(14, 12);
        none.bg = t.well;
        ui::begin(none, 0, "run_problem");
        ui::text(run.problem ? Str(run.problem) : Str(), ui::status_style());
        ui::end();
    }
    if (failed) {
        ui::separator();
        ui::Style foot;
        foot.dir = ui::Dir::Row;
        foot.w = ui::grow();
        foot.h = ui::px(40);
        foot.gap = 10;
        foot.pad = ui::Edges{14, 0, 8, 0};
        foot.cross = ui::Align::Center;
        foot.bg = t.surface;
        ui::begin(foot, 0, "run_failed");
        ui::icon(ui::Icon::Error, removed_color(), 14);
        ui::text(run.problem ? "Non \xC3\xA8 partito" : "Non riuscito");
        if (!run.problem) ui::textf(ui::status_style(), "codice %i \xC2\xB7 %s", run.code, lasted(run));
        ui::spacer();
        if (ui::button("Riprova")) again = true;
        if (chat.len && run.terminal) {
            if (ui::button(ui::Icon::ArrowRight, words("Passa a \xC2\xAB%s\xC2\xBB", chat))) page.give = to_tell(run);
            ui::tooltip("Ci\xC3\xB2 che ha scritto va nella chat; Invio lo dai tu");
        }
        ui::end();
    }
    ui::pop_id();
    if (stop) run_stop(&runs, which);
    if (again) start(r, run.entry);
    if (hide) {
        runs.shown = false;
        runs_tidy(&runs);
        app::request_frame();
    }
    return page;
}

void run_ask() {
    g.opens = true;
    app::request_frame();
}

void run_dialog(Model* m, f32 height) {
    Repo* r = m->count ? &m->repos[m->current] : nullptr;
    if (g.opens && r) format(g.folder, sizeof(g.folder), "%s", r->folder);
    else if (!g.opens) {
        r = nullptr;
        for (u32 i = 0; i < m->count; ++i)
            if (str_eq(m->repos[i].folder, g.folder)) r = &m->repos[i];
    }
    if (g.opens && r && r->runs) {
        g.list = g.was = r->runs->list;
        g.wrong[0] = 0;
        runs_look(r->runs);
        if (!g.list.count) add_entry(RunEntry{});
        g.to_last = true;
        ui::open_dialog("runs");
    }
    g.opens = false;
    if (!r || !r->runs) return;
    if (const char* const said = runs_saved(r->runs); said && said[0]) ui::toast(said, ui::TagKind::Error);
    if (!ui::begin_dialog("runs", words("Run di %s", r->name), {.width = 720})) return;
    const Runs& runs = *r->runs;
    if (!runs.list.broken) take_news(runs.list);
    if (runs.list.broken) {
        ui::TextStyle whole;
        whole.wrap = true;
        if (runs.list.held) ui::text("Il file .orbit/run.json non si legge adesso: appena si pu\xC3\xB2, i comandi tornano qui.", whole);
        else ui::text("Il file .orbit/run.json non si legge: c'\xC3\xA8 un errore dentro. Correggilo, e i comandi tornano qui.", whole);
        ui::Style foot;
        foot.dir = ui::Dir::Row;
        foot.w = ui::grow();
        foot.main = ui::Align::End;
        ui::begin(foot, 0, "foot");
        if (ui::button("Chiudi") || ui::dialog_key(Key::Enter) || ui::dialog_key(Key::Escape)) ui::close_dialog();
        ui::end();
        ui::end_dialog();
        return;
    }
    constexpr f32 k_name = 150, k_folder = 140, k_row = 36;
    ui::Style rows;
    rows.w = ui::grow();
    rows.max_h = max_of(k_row * 3, min_of(k_row * 9, height - 330));
    ui::begin_scroll("rows", rows);
    i32 gone = -1;
    for (u32 i = 0; i < g.list.count; ++i) {
        RunEntry& e = g.list.items[i];
        ui::push_id(i + 1);
        ui::Style line;
        line.dir = ui::Dir::Row;
        line.w = ui::grow();
        line.h = ui::px(k_row);
        line.gap = 8;
        line.cross = ui::Align::Center;
        ui::begin(line, 0, "run_line");
        const auto field = [](Str id, char* buffer, usize capacity, Str placeholder, f32 width) {
            ui::Style place;
            place.w = width > 0 ? ui::px(width) : ui::grow();
            ui::begin(place, 0, "field");
            ui::text_field(id, buffer, capacity, placeholder);
            ui::end();
        };
        if (g.to_last && i + 1 == g.list.count) {
            ui::set_focus(ui::make_id(e.command[0] ? "##name" : "##command"), true);
            ui::scroll_to("rows", static_cast<f64>(i) * k_row, static_cast<f64>(i + 1) * k_row);
        }
        field("##name", e.name, sizeof(e.name), "Nome", k_name);
        field("##command", e.command, sizeof(e.command), "Comando", 0);
        field("##folder", e.folder, sizeof(e.folder), "Cartella", k_folder);
        if (ui::icon_button(ui::Icon::Delete, "gone")) gone = static_cast<i32>(i);
        ui::tooltip("Togli");
        ui::end();
        ui::pop_id();
    }
    g.to_last = false;
    ui::end_scroll();
    if (gone >= 0) {
        for (u32 i = static_cast<u32>(gone); i + 1 < g.list.count; ++i) g.list.items[i] = g.list.items[i + 1];
        --g.list.count;
        app::request_frame();
    }
    ui::Style line;
    line.dir = ui::Dir::Row;
    line.w = ui::grow();
    line.gap = 6;
    line.cross = ui::Align::Center;
    ui::begin(line, 0, "add");
    if (ui::button(ui::Icon::Add, "Un comando", ui::ButtonKind::Ghost, g.list.count < k_most_entries)) {
        add_entry(RunEntry{});
        g.to_last = true;
    }
    // Those that are there to be taken, as many as there is room for.
    f32 left = 720 - 40 - 130;
    for (u32 i = 0; runs.found_ready && i < runs.found.count && g.list.count < k_most_entries; ++i) {
        const RunEntry& e = runs.found.items[i];
        const f32 wide = std::ceil(ui::measure_text(e.name).width / ui::scale()) + 56;
        if (known(g.list, e) || wide > left) continue;
        left -= wide;
        ui::push_id(i + 1000);
        if (ui::button(ui::Icon::Add, e.name, ui::ButtonKind::Ghost)) {
            if (g.list.count && !str_trim(g.list.items[g.list.count - 1].command).len) --g.list.count; // the empty one is this one
            add_entry(e);
        }
        ui::tooltip(e.command);
        ui::pop_id();
    }
    ui::end();
    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.gap = 8;
    foot.cross = ui::Align::Center;
    ui::begin(foot, 0, "foot");
    ui::TextStyle where = ui::status_style();
    where.ellipsis = true;
    if (g.wrong[0]) {
        ui::icon(ui::Icon::Warning, removed_color(), 14);
        where.color = ui::theme().text;
    }
    ui::text(g.wrong[0] ? Str(g.wrong) : Str("Stanno in .orbit/run.json, con il repository"), where);
    ui::spacer();
    if (ui::button("Annulla", ui::ButtonKind::Ghost) || ui::dialog_key(Key::Escape)) ui::close_dialog();
    if ((ui::button("Salva") || ui::dialog_key(Key::Enter)) && save(r)) ui::close_dialog();
    ui::end();
    ui::end_dialog();
}

} // namespace orbit
