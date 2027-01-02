#include "notifying.h"

#include "away.h"
#include "clock.h"
#include "running.h"
#include "updating.h"

#include "celere/app/notices.h"
#include "celere/core/text.h"

namespace orbit {
namespace {

struct Told { // of one chat
    app::News rule;
    bool known = false; // it was there already the last frame
    bool out = false;   // Windows is showing it
    u64 toast = 0;
};
// The others. The number of a chat is its place, from 1; of these, from here on, going round. (They are good while the program is open: the
// framework takes away the notices that are left when it closes.)
constexpr u32 k_first_other = 1000, k_most_others = 8;
struct Other {
    u32 number = 0;
    NoticeTo to;
    char folder[600] = "";
    u64 toast = 0;
};
struct Notifying {
    Told chats[k_most_chats];
    Other others[k_most_others];
    u32 next = 0;
    bool version = false; // the one that is ready is told
    char git[600] = "", why[300] = ""; // what has just failed
};
Notifying g;

struct Words {
    Str title, text;
    const char* go; // the button
};
u32 number_of(Notice what) { return what == Notice::None ? 0 : static_cast<u32>(what) + 1; } // (0: there is nothing to tell)
bool user_here() { return ui::window_active() || away_has_keyboard(); } // in a window of Orbit

// Where it goes; true: Windows has it. (In front is the first window, that shows it: for who is in one of the others it is a notice of Windows.)
bool deliver(const Model& m, Notice what, u32 number, const Words& words, u64* toast, app::WindowId leads_to = {}) {
    const NoticeWays ways = notice_ways(m.notices, what, ui::window_active(), time_now());
    if (ways.here && toast) *toast = ui::toast_button(words.title, "Vai", what == Notice::Waits ? ui::TagKind::Warn : what == Notice::Done ? ui::TagKind::Ok : ui::TagKind::Error, 8);
    if (ways.windows) app::notice_show({.number = number, .title = words.title, .text = words.text, .first = words.go, .second = "Pi\xC3\xB9 tardi", .window = leads_to});
    if (ways.sound) app::notice_sound();
    return ways.windows;
}

void deliver_other(const Model& m, Notice what, NoticeTo::What to, const char* folder, const Words& words, bool here) {
    Other& o = g.others[g.next % k_most_others];
    if (o.number) app::notice_remove(o.number);
    o = {};
    o.number = k_first_other + g.next++;
    o.to.what = to;
    format(o.folder, sizeof(o.folder), "%s", folder);
    o.to.folder = o.folder;
    if (!deliver(m, what, o.number, words, here ? &o.toast : nullptr)) o.number = 0;
}

// The one at the window has it before their eyes.
bool in_sight(const Model& m, u32 repo, u32 place) {
    const Repo& r = m.repos[repo];
    if (m.chats[r.chats[place]].away.is) return user_here(); // over everything: it is in view as long as the user is in Orbit
    if (!ui::window_active()) return false;
    return m.all || (repo == m.current && (!r.one || r.current == place));
}

void tell_of_chat(Model* m, u32 repo, u32 place) {
    const Repo& r = m->repos[repo];
    const u32 slot = r.chats[place];
    const Chat& chat = m->chats[slot];
    Told& t = g.chats[slot];
    const Notice is = !chat_waits(chat) ? Notice::None : chat_question(chat).len || chat_cut(chat) || chat.doing == Doing::Asking ? Notice::Waits : Notice::Done;
    if (!t.known) {
        t = {};
        t.known = true;
        app::news_begins(&t.rule, number_of(is));
    }
    const bool seen = in_sight(*m, repo, place);
    if (t.out && (is == Notice::None || seen)) { // it is of no use any more, there
        app::notice_remove(slot + 1);
        t.out = false;
    }
    if (t.toast && is == Notice::None) {
        ui::toast_close(t.toast);
        t.toast = 0;
    }
    f64 again = 0;
    const bool told = app::news(&t.rule, number_of(is), seen, ui::now(), &again);
    if (again > 0) ui::request_frame_in(static_cast<f32>(again) + 0.01f);
    if (!told) return;
    Scratch scratch;
    const Str name = chat_name(chat), where = m->count > 1 ? push_strf(scratch.arena, "%s \xC2\xB7 ", r.name) : Str();
    const Talk* const talk = chat_talk(chat);
    Words words;
    const bool tells = chat_tells(chat);
    words.title = push_strf(scratch.arena, "%s%s %s", where, name, is == Notice::Waits ? "ti aspetta" : tells && chat.tells.is == Tells::Failed ? "si \xC3\xA8 fermato" : "ha finito");
    words.text = tells ? Str(chat.tells.words) : chat_cut(chat) ? Str(k_cut) : is == Notice::Waits ? chat_question(chat) : talk ? Str(talk->asked) : Str();
    words.go = "Vai alla chat";
    if (deliver(*m, is, slot + 1, words, &t.toast, away_window(slot))) t.out = true;
}

void tell_of_runs(const Model& m, u32 repo) {
    const Repo& r = m.repos[repo];
    if (!r.runs) return;
    for (u32 i = 0; i < r.runs->count; ++i) {
        Run& run = r.runs->live[i];
        if (run.told || !run_failed(run)) continue;
        run.told = true;
        if (ui::window_active() && !m.all && repo == m.current) continue; // it has opened by itself what it wrote
        Scratch scratch;
        const Words words = {push_strf(scratch.arena, "%s \xC2\xB7 \xC2\xAB%s\xC2\xBB non \xC3\xA8 riuscito", r.name, run.entry.name), run_last_lines(run, 2, 200, scratch.arena), "Vedi"};
        deliver_other(m, Notice::RunFailed, NoticeTo::Run, r.folder, words, true);
    }
}

} // namespace

void notifying_git(const char* repository, Str why) {
    format(g.git, sizeof(g.git), "%s", repository);
    format(g.why, sizeof(g.why), "%s", why);
}

void notifying_invent(u32 chat) { g.chats[chat].known = true; }

NoticeTo notifying_update(Model* m) {
    if (m->notices.quiet_until > 0 && time_now() >= m->notices.quiet_until) {
        m->notices.quiet_until = 0;
        m->changed = true;
    }
    bool there[k_most_chats] = {};
    for (u32 r = 0; r < m->count; ++r) {
        for (u32 c = 0; c < m->repos[r].count; ++c) {
            there[m->repos[r].chats[c]] = true;
            tell_of_chat(m, r, c);
        }
        tell_of_runs(*m, r);
    }
    for (u32 i = 0; i < k_most_chats; ++i) {
        Told& t = g.chats[i];
        if (there[i] || !t.known) continue;
        if (t.out) app::notice_remove(i + 1); // it was closed
        if (t.toast) ui::toast_close(t.toast);
        t = {};
    }
    if (g.git[0]) {
        const char* name = "";
        for (u32 r = 0; r < m->count; ++r)
            if (path_same(m->repos[r].folder, g.git)) name = m->repos[r].name;
        Scratch scratch;
        deliver_other(*m, Notice::GitFailed, NoticeTo::Git, g.git, {push_strf(scratch.arena, "%s \xC2\xB7 Git non ce l'ha fatta", name), g.why, "Vedi"}, false);
        g.git[0] = 0;
    }
    if (!updating_ready()) {
        g.version = false;
    } else if (!g.version) {
        g.version = true;
        Scratch scratch;
        deliver_other(*m, Notice::NewVersion, NoticeTo::Version, "", {push_strf(scratch.arena, "Orbit %s \xC3\xA8 pronto", app::updates().version), "Si installa quando vuoi", "Vedi"}, false);
    }

    NoticeTo to;
    for (u32 i = 0; i < k_most_chats; ++i)
        if (g.chats[i].toast && ui::toast_pressed(g.chats[i].toast)) to = {NoticeTo::Chat, i};
    for (const Other& o : g.others)
        if (o.toast && ui::toast_pressed(o.toast)) to = o.to;
    if (const app::NoticePress pressed = app::notice_pressed(); pressed.number && pressed.button != 2) { // (the window is in front already)
        if (pressed.number <= k_most_chats && g.chats[pressed.number - 1].known) to = {NoticeTo::Chat, pressed.number - 1};
        for (const Other& o : g.others)
            if (o.number == pressed.number) to = o.to;
    }
    return to;
}

} // namespace orbit
