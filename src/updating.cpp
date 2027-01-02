#include "updating.h"

#include "signs.h"

#include "celere/core/text.h"

#include <cmath>

namespace orbit {
namespace {

constexpr const char* k_releases = "https://github.com/caste9612/Orbit2/releases";
constexpr f64 k_quiet = 30;  // seconds without a key before Orbit goes away by itself: somebody may be in the middle of a sentence
constexpr f32 k_notice = 15; // seconds to say no
constexpr u32 k_most_lines = 6;

struct Updating {
    const char* mine = CELERE_APP_VERSION;
    UpdateWhen when = UpdateWhen::Unsaid;
    bool started = false; // what the last start has to say, is said
    bool tried = false;   // to install it: if that fails, it is to be said wherever the user is
    u64 brought = 0;      // the notice that it is a new one
    f64 touched_at = 0; // the last key, or press
    u64 notice = 0;     // it is about to go away...
    f64 goes_at = 0;    // ...then
};
Updating g;

bool rests(const AtWork& w) { return !w.chats && !w.programs; }

// What it waits for, in few words.
Str waits_for(const AtWork& w) {
    Scratch scratch;
    if (w.chats == 1 && !w.programs) return "una chat lavora";
    if (w.chats && !w.programs) return ui::frame_str(push_strf(scratch.arena, "%u chat lavorano", w.chats));
    if (w.chats) return ui::frame_str(push_strf(scratch.arena, "%u chat, e %s", w.chats, w.program));
    if (w.programs == 1) return ui::frame_str(push_strf(scratch.arena, "%s gira", w.program));
    return ui::frame_str(push_strf(scratch.arena, "%u programmi girano", w.programs));
}

void say_when(UpdateWhen when) {
    g.when = when;
    app::updates_install_at_close(when != UpdateWhen::Unsaid); // (who closes Orbit while the chats are at work has stopped them already)
    app::request_frame();
}

void install() { // Orbit is closed as when the user closes it: what is open is written then
    g.tried = true;
    if (!app::updates_install_now()) say_when(UpdateWhen::Unsaid);
}

const char* why_not(app::UpdateFailure why) {
    switch (why) {
    case app::UpdateFailure::Away: return "GitHub non risponde";
    case app::UpdateFailure::Refused: return "Su GitHub non ci sono i file della versione";
    case app::UpdateFailure::Untrusted: return "I file su GitHub non hanno la firma di Orbit: non si installano";
    case app::UpdateFailure::Disk: return "Sul disco non si riesce a scrivere";
    case app::UpdateFailure::Blocked: return "Windows non ha fatto partire l'installazione";
    case app::UpdateFailure::InUse: return "Un file di Orbit era in uso da un altro programma";
    default: return "L'installazione non \xC3\xA8 riuscita";
    }
}

// What the new version brings: the first lines of the list in its notes, each on one row.
void brings(Str notes) {
    const ui::Theme& t = ui::theme();
    ui::Style list;
    list.w = ui::grow();
    list.gap = 8;
    ui::begin(list, 0, "brings");
    u32 shown = 0;
    for (Str line; next_line(&notes, &line) && shown < k_most_lines;) {
        line = str_trim(line);
        if (!str_begins(line, "- ") && !str_begins(line, "* ")) continue;
        line = str_trim(str_part(line, 2));
        Scratch scratch;
        char* const plain = static_cast<char*>(arena_push(scratch.arena, line.len + 1, 1)); // without the signs of what is heavier
        usize at = 0;
        for (usize i = 0; i < line.len; ++i)
            if (line.ptr[i] != '*' && line.ptr[i] != '`') plain[at++] = line.ptr[i];
        ++shown;
        ui::push_id(shown);
        ui::Style row;
        row.dir = ui::Dir::Row;
        row.w = ui::grow();
        row.gap = 10;
        ui::begin(row, 0, "thing");
        ui::Style dot;
        dot.w = dot.h = ui::px(4);
        dot.bg = t.text_muted;
        ui::Style place;
        place.pad = ui::Edges{2, 7, 0, 0};
        ui::begin(place, 0, "dot");
        ui::box(dot);
        ui::end();
        ui::TextStyle words;
        words.wrap = true;
        ui::text(ui::frame_str(Str(plain, at)), words);
        ui::end();
        ui::pop_id();
    }
    ui::end();
}

void small(Str words) { ui::text(words, ui::status_style()); }

// What can be done with one that is ready. True: something was chosen.
bool choices(const AtWork& w) {
    if (!rests(w) && g.when != UpdateWhen::Closing) small(waits_for(w));
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.gap = 8;
    row.cross = ui::Align::Baseline;
    ui::begin(row, 0, "choices");
    bool done = false;
    if (g.when == UpdateWhen::Unsaid) {
        if (!rests(w) && ui::button("Quando hanno finito")) { // first, when somebody is at work
            say_when(UpdateWhen::Resting);
            done = true;
        }
        if (ui::button("Aggiorna e riapri", rests(w) ? ui::ButtonKind::Secondary : ui::ButtonKind::Ghost)) {
            install();
            done = true;
        }
        if (!rests(w)) ui::tooltip("Chi lavora si ferma a met\xC3\xA0");
        ui::spacer();
        if (ui::button("Alla chiusura", ui::ButtonKind::Ghost)) {
            say_when(UpdateWhen::Closing);
            done = true;
        }
        ui::tooltip("Si installa quando chiudi Orbit");
    } else {
        ui::icon(ui::Icon::Clock, ui::theme().text_muted, 14);
        ui::text(g.when == UpdateWhen::Closing ? "Si installa quando chiudi Orbit" : "Si installa appena hanno finito");
        ui::spacer();
        if (ui::button("Annulla", ui::ButtonKind::Ghost)) say_when(UpdateWhen::Unsaid);
        if (ui::button("Adesso")) {
            install();
            done = true;
        }
    }
    ui::end();
    return done;
}

void names() {
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = ui::grow();
    row.gap = 10;
    row.cross = ui::Align::Baseline;
    ui::begin(row, 0, "names");
    ui::TextStyle title;
    title.font = ui::theme().font_medium;
    title.size = 16;
    Scratch scratch;
    ui::text(push_strf(scratch.arena, "Orbit %s", app::updates().version), title);
    small(ui::frame_str(push_strf(scratch.arena, "hai la %s", g.mine)));
    ui::spacer();
    if (ui::icon_button(ui::Icon::Globe, "news")) app::open_outside(k_releases);
    ui::tooltip("Le novit\xC3\xA0, su GitHub");
    ui::end();
}

// At the first frame, how the one before this start did; and after that, one that could not begin.
void tell_how_it_went() {
    const app::Updates& u = app::updates();
    if (ui::toast_pressed(g.brought)) app::open_outside(k_releases);
    if (!g.started && u.before.len) {
        Scratch scratch;
        g.brought = ui::toast_button(push_strf(scratch.arena, "Orbit \xC3\xA8 alla %s", g.mine), "Le novit\xC3\xA0", ui::TagKind::Ok, 10);
    }
    if (u.state == app::UpdateState::Failed && (g.tried || !g.started)) {
        Scratch scratch;
        ui::toast(push_strf(scratch.arena, "Orbit non si \xC3\xA8 aggiornato. %s", why_not(u.why)), ui::TagKind::Warn);
        g.tried = false;
    }
    g.started = true;
}

} // namespace

void updating_start(bool by_itself) {
    app::updates_enable({.address = CELERE_APP_UPDATES, .key = CELERE_APP_UPDATE_KEY, .version = CELERE_APP_VERSION});
    app::updates_by_itself(by_itself);
}

void updating_frame(const AtWork& w) {
    tell_how_it_went();
    const ui::Input& in = ui::input();
    if (in.key_count || in.char_count || in.pressed[0] || in.pressed[1] || in.pressed[2]) g.touched_at = ui::now();
    const bool could = updating_ready() && g.when == UpdateWhen::Resting && rests(w);
    if (!could) {
        if (g.goes_at > 0) ui::toast_close(g.notice);
        g.goes_at = 0;
        if (updating_ready() && g.when == UpdateWhen::Resting) ui::request_frame_in(5); // nobody says when a program ends
        return;
    }
    if (g.goes_at > 0) {
        if (ui::toast_pressed(g.notice)) {
            g.goes_at = 0;
            say_when(UpdateWhen::Closing);
        } else if (in.key_count || in.char_count) { // one has begun to write: what is not sent yet would be lost
            ui::toast_close(g.notice);
            g.goes_at = 0;
            ui::request_frame_in(static_cast<f32>(k_quiet) + 0.01f);
        } else if (ui::now() >= g.goes_at) {
            g.goes_at = 0;
            install();
        } else {
            ui::request_frame_in(static_cast<f32>(g.goes_at - ui::now()) + 0.01f);
        }
        return;
    }
    if (const f64 left = g.touched_at + k_quiet - ui::now(); left > 0 && ui::window_active()) { // who is at the keyboard finishes what they are writing
        ui::request_frame_in(static_cast<f32>(left) + 0.01f);
        return;
    }
    g.notice = ui::toast_button("Orbit si aggiorna e si riapre", "Pi\xC3\xB9 tardi", ui::TagKind::Neutral, k_notice);
    g.goes_at = ui::now() + k_notice;
    ui::request_frame_in(k_notice + 0.01f);
}

bool updating_known() { return app::updates().state != app::UpdateState::Off; }
bool updating_ready() { return app::updates().state == app::UpdateState::Ready; }

f32 updating_button_width() { return updating_ready() ? std::ceil(ui::measure_text(app::updates().version).width / ui::scale()) + 46 : 0; }

void updating_button(const AtWork& w) {
    if (!updating_ready()) return;
    const app::Updates& u = app::updates();
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("update"), card = ui::make_id("update_card");
    const ui::Signal s = ui::interact(id);
    const ui::Focus f = ui::focusable(id);
    const bool open = ui::popup_is_open(card);
    if (!open) ui::tooltip(g.when == UpdateWhen::Unsaid ? "C'\xC3\xA8 una versione nuova, gi\xC3\xA0 scaricata" : g.when == UpdateWhen::Closing ? "Si installa quando chiudi Orbit" : "Si installa appena le chat hanno finito");
    ui::Style button;
    button.dir = ui::Dir::Row;
    button.h = ui::px(28);
    button.pad = ui::pad(9, 0);
    button.gap = 7;
    button.cross = ui::Align::Center;
    button.radius = t.radius;
    button.bg = open ? t.control_active : gfx::mix(t.control, t.control_hover, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    button.ring = f.visible ? ui::Ring::Inside : ui::Ring::None;
    ui::begin(button, id, "update");
    ui::access_describe(AccessRole::Button, "Versione nuova", u.version);
    ui::icon(g.when == UpdateWhen::Unsaid ? ui::Icon::Import : ui::Icon::Clock, t.text, 14);
    ui::text(u.version);
    ui::end();
    if (s.clicked || f.activated) open ? ui::close_popup() : ui::open_popup(card);
    if (!ui::begin_popup(card, ui::last_rect(id), 460)) return;
    ui::Style inside;
    inside.w = ui::px(460);
    inside.pad = ui::pad(16, 14);
    inside.gap = 14;
    ui::begin(inside, 0, "update_card");
    names();
    brings(u.notes);
    ui::separator();
    const bool done = choices(w);
    ui::end();
    ui::end_popup();
    if (done) ui::close_popup();
}

bool updating_page(const AtWork& w, bool* by_itself) {
    const ui::Theme& t = ui::theme();
    const app::Updates& n = app::updates();
    ui::Style page;
    page.w = page.h = ui::grow();
    page.gap = 16;
    ui::begin(page, 0, "updating");
    Scratch scratch;
    if (n.state == app::UpdateState::Ready) {
        names();
        brings(n.notes);
        choices(w);
    } else {
        ui::Style row;
        row.dir = ui::Dir::Row;
        row.w = ui::grow();
        row.h = ui::px(56);
        row.gap = 16;
        row.cross = ui::Align::Center;
        ui::begin(row, 0, "mine");
        orbit_sign(30, t.text_muted);
        ui::Style words;
        words.gap = 3;
        words.w = ui::grow();
        ui::begin(words, 0, "words");
        ui::TextStyle title;
        title.font = t.font_medium;
        title.size = 16;
        ui::text(push_strf(scratch.arena, "Orbit %s", g.mine), title);
        ui::Style said;
        said.dir = ui::Dir::Row;
        said.gap = 7;
        said.cross = ui::Align::Center;
        ui::begin(said, 0, "said");
        switch (n.state) {
        case app::UpdateState::Off: small("Non \xC3\xA8 installato: questa copia si aggiorna da chi la compila"); break;
        case app::UpdateState::Looking:
            working_sign(t.text);
            small("Cerco una versione nuova");
            break;
        case app::UpdateState::Downloading:
            working_sign(t.text);
            small(ui::frame_str(push_strf(scratch.arena, "Scarico la %s: %s di %s MB", n.version, ui::number(static_cast<f64>(n.done) / 1e6, 1), ui::number(static_cast<f64>(n.size) / 1e6, 1))));
            break;
        case app::UpdateState::Failed:
            ui::icon(ui::Icon::Error, removed_color(), 14);
            small(why_not(n.why));
            break;
        case app::UpdateState::Latest:
            ui::icon(ui::Icon::Check, added_color(), 14);
            small("\xC3\x88 l'ultima");
            break;
        default: small(*by_itself ? "Guarda da s\xC3\xA9, una volta al giorno" : "Guarda quando glielo chiedi"); break;
        }
        ui::end();
        ui::end();
        if (n.state == app::UpdateState::Failed && ui::button("Prova di nuovo")) app::updates_look();
        if ((n.state == app::UpdateState::Latest || n.state == app::UpdateState::Idle) && ui::button("Cerca adesso")) app::updates_look();
        ui::end();
        if (n.state == app::UpdateState::Downloading) {
            ui::Style rail;
            rail.w = ui::grow();
            rail.h = ui::px(3);
            rail.bg = t.control;
            ui::begin(rail, 0, "how_far");
            ui::Style done;
            done.h = ui::grow();
            done.w = ui::pct(n.size ? 100.0f * static_cast<f32>(static_cast<f64>(n.done) / static_cast<f64>(n.size)) : 0);
            done.bg = t.text_muted;
            ui::box(done);
            ui::end();
        }
    }
    ui::spacer();
    const bool changed = n.state != app::UpdateState::Off && tick("Cerca e scarica da s\xC3\xA9", by_itself);
    if (changed) app::updates_by_itself(*by_itself);
    ui::end();
    return changed;
}

void updating_invent(const app::Updates& now, const char* mine, UpdateWhen when) {
    app::updates_pretend(now);
    g.mine = mine;
    g.when = when;
    g.started = true; // (nothing went wrong at an update that never was)
}

} // namespace orbit
