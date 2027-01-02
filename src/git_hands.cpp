#include "git_hands.h"

#include "commit.h"
#include "git_start.h"
#include "notifying.h"
#include "said.h"
#include "talk_line.h"

namespace orbit {
namespace {

constexpr u32 k_most_steps = 2;
constexpr usize k_step = 420;

struct Way { // commands of git, one after the other
    char repository[600] = "";
    char look[48] = "";  // what is asked before: rev-parse...
    char must[44] = "";  // ...and what the answer must be
    char steps[k_most_steps][k_step] = {};
    u32 count = 0;
    char done[220] = "";
    char mend[48] = "";  // if a step fails, it leaves things as they were
    char fails[200] = ""; // what is said if it does, in place of the words of git
};

enum class Phase : u8 { Look, Steps, Mend, After };

struct State {
    Hand what = Hand::None;
    Way way, back; // back.count: 0: there is none
    bool to_back = false; // `back` is of what is being done now
    Phase phase = Phase::Look;
    u32 step = 0;
    os::Command* command = nullptr;
    Said said;
    bool quiet = false; // the window is closing: nobody is there to be told
    char problem[300] = "";
    char message_in[800] = "";
    u64 notice = 0; // the one with "Annulla": see ui::toast_button
};
State g;

void close_notice() {
    if (g.notice) ui::toast_close(g.notice);
    g.notice = 0;
}

void tell(Str text, bool well, bool back) {
    if (g.quiet) return;
    if (back) g.notice = ui::toast_button(text, "Annulla", ui::TagKind::Ok, 9);
    else ui::toast(text, well ? ui::TagKind::Ok : ui::TagKind::Error, well ? 5.0f : 9.0f);
}

void start(Phase phase, const char* arguments) {
    g.phase = phase;
    g.said.clear();
    g.command = git_start(g.way.repository, arguments);
}

void ends(Model* m) {
    if (g.command) os::command_close(g.command);
    g.command = nullptr;
    if (g.message_in[0]) os::file_delete(g.message_in);
    g.message_in[0] = 0;
    g.what = Hand::None;
    for (u32 i = 0; m && i < m->count; ++i)
        if (m->repos[i].files && str_eq(m->repos[i].folder, g.way.repository)) files_ask_again(m->repos[i].files);
    app::request_frame();
}

Way* begin(Hand what, const char* repository) { // null: something else is being done
    if (!hands_free() || app::capturing()) return nullptr;
    close_notice(); // it can be done from there no more
    g.what = what;
    g.way = g.back = Way{};
    g.to_back = false;
    g.problem[0] = 0;
    format(g.way.repository, sizeof(g.way.repository), "%s", repository);
    format(g.back.repository, sizeof(g.back.repository), "%s", repository);
    return &g.way;
}

void go() {
    g.step = 0;
    if (g.way.look[0]) start(Phase::Look, g.way.look);
    else start(Phase::Steps, g.way.steps[0]);
    app::request_frame();
}

template <class... Args> void add(Way* w, const char* text, const Args&... args) { format(w->steps[w->count++], k_step, text, args...); }

void at_head(Way* w, Str hash) {
    format(w->look, sizeof(w->look), "rev-parse HEAD");
    format(w->must, sizeof(w->must), "%s", hash);
}

bool chats_busy(const Model& m, const Repo& r) { // what would change under the hands of one that is writing
    for (u32 i = 0; i < r.count; ++i)
        if (m.chats[r.chats[i]].claude && chat_works(m.chats[r.chats[i]])) { // (a program that serves a site works for ever)
            char text[260];
            format(text, sizeof(text), "\xC2\xAB%s\xC2\xBB sta lavorando: aspetta che finisca", chat_name(m.chats[r.chats[i]]));
            ui::toast(text, ui::TagKind::Neutral, 6);
            return true;
        }
    return false;
}

Str head_of(const Repo& r) { return files_news(r.files).last; }

// What git has said, in few words.
void why(char (&out)[300]) {
    const Str said = g.said.all();
    if (g.way.fails[0]) format(out, sizeof(out), "%s", g.way.fails);
    else if (g.what == Hand::Push && (str_has(said, "fetch first") || str_has(said, "non-fast-forward"))) format(out, sizeof(out), "Sul server ci sono commit che qui mancano: prima fai Pull");
    else if (str_has(said, "CONFLICT") || str_has(said, "after resolving the conflicts")) format(out, sizeof(out), "C'\xC3\xA8 un conflitto: \xC3\xA8 rimasto tutto com'era. Puoi chiedere il merge a una chat");
    else if (str_has(said, "would be overwritten")) format(out, sizeof(out), "Ci sono file modificati che andrebbero persi: prima fai Commit");
    else if (str_has(said, "not fully merged")) format(out, sizeof(out), "Ha commit che non sono in nessun altro branch: non l'ho eliminato");
    else if (str_has(said, "could not read Username") || str_has(said, "Permission denied") || str_has(said, "Authentication failed")) format(out, sizeof(out), "Il server non ti riconosce: accedi una volta da un terminal con git push");
    else if (str_has(said, "Could not resolve host") || str_has(said, "unable to access")) format(out, sizeof(out), "Il server non risponde");
    else {
        const Str line = commit_problem(said);
        format(out, sizeof(out), "%s", line.len ? line : Str("git non l'ha fatto"));
    }
}

void fails(Model* m) {
    g.back.count = 0;
    ends(m);
    tell(g.problem, false, false);
    if (!g.quiet) notifying_git(g.way.repository, g.problem);
}

void step_ended(Model* m, i32 code) {
    os::command_close(g.command);
    g.command = nullptr;
    const Str said = g.said.last();
    if (g.phase == Phase::Look) {
        if (code || !str_eq(said, g.way.must)) {
            format(g.problem, sizeof(g.problem), g.what == Hand::Back ? "Non si pu\xC3\xB2 pi\xC3\xB9 annullare: il repository \xC3\xA8 andato avanti" : "Il repository \xC3\xA8 cambiato intanto: guarda e riprova");
            return fails(m);
        }
        return start(Phase::Steps, g.way.steps[0]);
    }
    if (g.phase == Phase::Steps) {
        if (code) {
            why(g.problem);
            if (g.way.mend[0]) return start(Phase::Mend, g.way.mend);
            return fails(m);
        }
        if (g.what == Hand::Pull && str_has(said, "Already up to date")) {
            format(g.way.done, sizeof(g.way.done), "Niente di nuovo sul server");
            g.back.count = 0;
        }
        if (++g.step < g.way.count) return start(Phase::Steps, g.way.steps[g.step]);
        return start(Phase::After, g.what == Hand::Fetch ? "rev-list --count HEAD..@{upstream}" : "rev-parse HEAD");
    }
    if (g.phase == Phase::Mend) return fails(m);
    if (g.what == Hand::Fetch) {
        i64 many = 0;
        if (!code) parse_i64(said, &many);
        if (many == 1) format(g.way.done, sizeof(g.way.done), "Un commit nuovo sul server");
        else if (many > 1) format(g.way.done, sizeof(g.way.done), "%d commit nuovi sul server", many);
    } else if (g.back.count && g.back.must[0] == '?') at_head(&g.back, said); // where it has come to: from there one goes back
    const bool back = g.back.count > 0;
    ends(m);
    tell(g.way.done, true, back);
}

} // namespace

Hand hand_now(const Repo& r) { return g.what != Hand::None && str_eq(g.way.repository, r.folder) ? g.what : Hand::None; }
bool hands_free() { return g.what == Hand::None; }
bool hand_can_stop() { return (g.what == Hand::Fetch || g.what == Hand::Push) && g.phase == Phase::Steps; }

void hand_stop(Model* m) {
    if (!hand_can_stop()) return;
    const char* const said = g.what == Hand::Push ? "Push fermato" : "Fetch fermato";
    ends(m); // (git is asked again: the server may have taken it all the same)
    ui::toast(said);
}

void hand_fetch(const Repo& r) {
    const Way back = g.back;
    Way* w = begin(Hand::Fetch, r.folder);
    if (!w) return;
    g.back = back; // it changes nothing of what is here
    add(w, "fetch");
    format(w->done, sizeof(w->done), "Niente di nuovo sul server");
    go();
}

void hand_pull(const Model& m, const Repo& r) {
    if (chats_busy(m, r)) return;
    Way* w = begin(Hand::Pull, r.folder);
    if (!w) return;
    const GitNews& news = files_news(r.files);
    at_head(w, news.last);
    if (news.ahead) { // both have gone on
        add(w, "pull --no-rebase --no-edit");
        format(w->mend, sizeof(w->mend), "merge --abort");
    } else add(w, "pull --ff-only");
    if (news.behind > 1) format(w->done, sizeof(w->done), "Pull fatto: %u commit", news.behind);
    else format(w->done, sizeof(w->done), "Pull fatto");
    add(&g.back, "reset --keep %s", news.last);
    g.back.must[0] = '?';
    format(g.back.done, sizeof(g.back.done), "Pull annullato: sei dov'eri prima");
    go();
}

void hand_push(const Repo& r) {
    Way* w = begin(Hand::Push, r.folder);
    if (!w) return;
    const GitNews& news = files_news(r.files);
    if (news.follows) add(w, "push");
    else add(w, "push -u \"%s\" \"refs/heads/%s\"", past_remote(r.past), news.branch);
    const Str server = past_server(r.past);
    if (news.follows && news.ahead > 1) format(w->done, sizeof(w->done), "Push fatto: %u commit su %s", news.ahead, server);
    else if (news.follows) format(w->done, sizeof(w->done), "Push fatto su %s", server);
    else format(w->done, sizeof(w->done), "\xC2\xAB%s\xC2\xBB adesso \xC3\xA8 anche su %s", news.branch, server);
    go();
}

void hand_undo(const Repo& r, const GraphCommit& c) {
    if (!c.parent_count) return;
    Way* w = begin(Hand::Undo, r.folder);
    if (!w) return;
    at_head(w, c.hash);
    add(w, "reset --soft %s", c.parent_hashes[0]);
    format(w->done, sizeof(w->done), "Commit annullato: le sue modifiche sono ancora qui");
    add(&g.back, "reset --soft %s", c.hash);
    at_head(&g.back, c.parent_hashes[0]);
    format(g.back.done, sizeof(g.back.done), "Il commit \xC3\xA8 di nuovo al suo posto");
    go();
}

void hand_revert(const Model& m, const Repo& r, const GraphCommit& c) {
    if (chats_busy(m, r)) return;
    Way* w = begin(Hand::Revert, r.folder);
    if (!w) return;
    at_head(w, head_of(r));
    add(w, c.parent_count > 1 ? "revert --no-edit -m 1 %s" : "revert --no-edit %s", c.hash);
    format(w->mend, sizeof(w->mend), "revert --abort");
    format(w->done, sizeof(w->done), "Revert fatto, in un commit nuovo");
    add(&g.back, "reset --keep %s", head_of(r));
    g.back.must[0] = '?';
    format(g.back.done, sizeof(g.back.done), "Revert annullato");
    go();
}

void hand_reword(const Model& m, const Repo& r, const GraphCommit& c, Str message) {
    if (!m.notes_in[0] || !message.len) return;
    Way* w = begin(Hand::Reword, r.folder);
    if (!w) return;
    // In the folder of what Orbit keeps, and not in the repository.
    Str folder = m.notes_in;
    while (folder.len && folder.ptr[folder.len - 1] != '/' && folder.ptr[folder.len - 1] != '\\') --folder.len;
    format(g.message_in, sizeof(g.message_in), "%samend-%u.txt", folder, os::process_id());
    char made[800];
    format(made, sizeof(made), "%s", Str(folder.ptr, folder.len ? folder.len - 1 : 0));
    os::dir_create(made);
    if (!os::file_write(g.message_in, message.ptr, message.len)) {
        format(g.problem, sizeof(g.problem), "Non si riesce a scrivere su disco");
        return fails(nullptr);
    }
    at_head(w, c.hash);
    add(w, "commit --amend --only --file=\"%s\"", g.message_in); // only the words: what was put in the index stays there
    format(w->done, sizeof(w->done), "Messaggio cambiato");
    add(&g.back, "reset --soft %s", c.hash);
    g.back.must[0] = '?';
    format(g.back.done, sizeof(g.back.done), "Il messaggio \xC3\xA8 quello di prima");
    go();
}

void hand_switch(const Model& m, const Repo& r, Str branch) {
    if (!branch_name_ok(branch) || chats_busy(m, r)) return;
    Way* w = begin(Hand::Switch, r.folder);
    if (!w) return;
    const Str was = files_news(r.files).branch;
    add(w, "switch \"%s\"", branch); // one that is only on the server is made here too, and goes with that one
    format(w->done, sizeof(w->done), "Adesso sei su \xC2\xAB%s\xC2\xBB", branch);
    if (branch_name_ok(was)) {
        add(&g.back, "switch \"%s\"", was);
        g.back.must[0] = '?';
        format(g.back.done, sizeof(g.back.done), "Sei di nuovo su \xC2\xAB%s\xC2\xBB", was);
    }
    go();
}

void hand_merge(const Model& m, const Repo& r, Str branch, bool server) {
    if (!branch_name_ok(branch) || chats_busy(m, r)) return;
    Way* w = begin(Hand::Merge, r.folder);
    if (!w) return;
    at_head(w, head_of(r));
    if (server) add(w, "merge --no-edit \"refs/remotes/%s/%s\"", past_remote(r.past), branch);
    else add(w, "merge --no-edit \"%s\"", branch);
    format(w->mend, sizeof(w->mend), "merge --abort");
    format(w->done, sizeof(w->done), "Merge di \xC2\xAB%s\xC2\xBB fatto", branch);
    add(&g.back, "reset --keep %s", head_of(r));
    g.back.must[0] = '?';
    format(g.back.done, sizeof(g.back.done), "Merge annullato");
    go();
}

void hand_branch(const Repo& r, Str name, Str hash) {
    if (!branch_name_ok(name)) return;
    Way* w = begin(Hand::Branch, r.folder);
    if (!w) return;
    add(w, "branch --no-track \"%s\" %s", name, hash);
    format(w->done, sizeof(w->done), "Branch \xC2\xAB%s\xC2\xBB creato", name);
    add(&g.back, "update-ref -d \"refs/heads/%s\" %s", name, hash); // only if it is still there
    format(g.back.done, sizeof(g.back.done), "Branch \xC2\xAB%s\xC2\xBB tolto", name);
    go();
}

void hand_delete(const Repo& r, Str branch, Str tip) {
    if (!branch_name_ok(branch)) return;
    Way* w = begin(Hand::Delete, r.folder);
    if (!w) return;
    add(w, "branch -d \"%s\"", branch); // never by force: what it has must be in another one too
    format(w->done, sizeof(w->done), "Branch \xC2\xAB%s\xC2\xBB eliminato", branch);
    add(&g.back, "branch --no-track \"%s\" %s", branch, tip);
    format(g.back.done, sizeof(g.back.done), "Branch \xC2\xAB%s\xC2\xBB di nuovo al suo posto", branch);
    go();
}

bool hand_can_go_back(const Repo& r) { return hands_free() && g.back.count && str_eq(g.back.repository, r.folder); }

void hand_go_back(const Model& m) {
    if (!hands_free() || !g.back.count) return;
    const bool files = str_begins(g.back.steps[0], "reset --keep") || str_begins(g.back.steps[0], "switch"); // they would change under who is writing them
    for (u32 i = 0; i < m.count && files; ++i)
        if (str_eq(m.repos[i].folder, g.back.repository) && chats_busy(m, m.repos[i])) return;
    const Way way = g.back;
    if (!begin(Hand::Back, way.repository)) return;
    g.way = way;
    go();
}

void hand_committed(const char* repository, Str before, u32 files) {
    char text[80];
    if (files == 1) format(text, sizeof(text), "Commit fatto: un file");
    else format(text, sizeof(text), "Commit fatto: %u file", files);
    if (!hands_free()) return tell(text, true, false); // (what goes back is of the other thing, that is being done)
    close_notice();
    g.back = Way{};
    if (before.len == 40) {
        format(g.back.repository, sizeof(g.back.repository), "%s", repository);
        format(g.back.look, sizeof(g.back.look), "rev-parse HEAD~1");
        format(g.back.must, sizeof(g.back.must), "%s", before);
        add(&g.back, "reset --soft %s", before);
        format(g.back.done, sizeof(g.back.done), "Commit annullato: le sue modifiche sono ancora qui");
    }
    tell(text, true, g.back.count > 0);
}

void hands_update(Model* m) {
    if (m && g.notice && ui::toast_pressed(g.notice)) hand_go_back(*m);
    if (g.what == Hand::None) return;
    if (!g.command) {
        format(g.problem, sizeof(g.problem), "git non parte");
        return fails(m);
    }
    Scratch scratch;
    Str* lines = nullptr;
    const u32 count = os::command_lines(g.command, scratch.arena, &lines);
    for (u32 i = 0; i < count; ++i) g.said.add(lines[i]);
    i32 code = 0;
    if (os::command_ended(g.command, &code)) step_ended(m, code);
}

void hands_close() {
    // To stop it half way would leave the repository locked, or in the middle of a merge: what was asked is done to its end, or taken back.
    g.quiet = true;
    for (const f64 until = os::time_seconds() + 10; g.what != Hand::None && os::time_seconds() < until;) {
        hands_update(nullptr);
        if (g.what != Hand::None) os::sleep_ms(10);
    }
    if (g.what != Hand::None) ends(nullptr);
    g = State{};
}

} // namespace orbit
