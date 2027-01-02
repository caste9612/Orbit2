#include "from_orbit.h"

#include "celere/core/json.h"
#include "celere/core/text.h"
#include "open_ones.h"
#include "patient.h"

namespace orbit {
namespace {

constexpr u32 k_most_windows = 16;
constexpr const char* k_scratchpad = ".orbit/scratch.txt"; // in the repository

struct Taking {
    char folder[700] = "";
    bool known = false, there = false;
    char sessions[700] = "", config[600] = "", notes_in[700] = ""; // the job's
    JobHandle job;
    bool going = false, ready = false, opens = false, invented = false;
    FirstOrbit all;       // the job's, while it is going
    OpenOne open[k_most_open];
    u32 open_count = 0;
    bool left[k_most_first_repos] = {}; // the user does not want it
    bool unread = false; // not all of it could be read
};
Taking g;

// Whether there is a conversation to go back to: one that was opened and never used has none.
bool talked(const FirstRepo& r, const SavedChat& chat) {
    char name[256], path[1200];
    if (!claude_folder_name(chat.folder[0] ? chat.folder : r.folder, name, sizeof(name))) return true;
    format(path, sizeof(path), "%s/projects/%s/%s.jsonl", g.config, name, chat.session);
    return os::path_kind(path) == os::PathKind::File;
}

bool reads(const char* path, Arena* arena, Str* text) {
    const os::FileRead read = os::file_read_patiently(path, arena, text);
    g.unread = g.unread || read == os::FileRead::Held;
    return read == os::FileRead::Whole;
}

bool scratchpad_of(const char* repository, Arena* arena, Str* text) {
    char path[700];
    format(path, sizeof(path), "%s/%s", repository, k_scratchpad);
    return os::file_read_patiently(path, arena, text) == os::FileRead::Whole;
}

void read_all(void*) {
    Scratch scratch;
    g.unread = false;
    char path[1000], name[32];
    FirstWindow* const windows = push_array<FirstWindow>(scratch.arena, k_most_windows);
    u32 count = 0;
    const auto add = [&](Str json) {
        if (count == k_most_windows || !first_window(json, windows + count)) return;
        for (u32 i = 0; i < count; ++i)
            if (str_eq(windows[i].key, windows[count].key)) return;
        ++count;
    };
    format(path, sizeof(path), "%s/windows", g.folder);
    const os::DirList list = os::dir_list(path, scratch.arena);
    for (u32 i = 0; i < list.count; ++i) { // those that are open now
        if (list.entries[i].is_dir || !str_ends(list.entries[i].name, ".json")) continue;
        format(path, sizeof(path), "%s/windows/%s", g.folder, list.entries[i].name);
        if (Str text; reads(path, scratch.arena, &text)) add(text);
    }
    format(path, sizeof(path), "%s/windows-restore.json", g.folder); // those it would open again. (Of one window that is closed they are the same)
    if (Str text, one; !count && reads(path, scratch.arena, &text))
        while (json_next(&text, &one)) add(one);

    FirstOrbit* const all = new (&g.all) FirstOrbit();
    for (u32 i = 0; i < count; ++i) {
        first_file(windows[i].key, windows[i].folder, name);
        format(path, sizeof(path), "%s/sessions/%s", g.folder, name);
        if (Str text; reads(path, scratch.arena, &text)) first_repos(text, all);
        first_file(windows[i].key, "#terminals", name);
        format(path, sizeof(path), "%s/sessions/%s", g.folder, name);
        if (Str text; reads(path, scratch.arena, &text)) first_terminals(text, all);
    }
    u32 kept = 0;
    for (u32 r = 0; r < all->count; ++r) {
        FirstRepo& repo = all->repos[r];
        if (os::path_kind(repo.folder) != os::PathKind::Folder) continue;
        u32 chats = 0;
        for (u32 c = 0; c < repo.count; ++c)
            if (talked(repo, repo.chats[c])) repo.chats[chats++] = repo.chats[c];
        repo.count = chats;
        Scratch texts;
        Str theirs, ours;
        if (scratchpad_of(repo.folder, texts.arena, &theirs)) {
            sheets_notes_path(g.notes_in, repo.folder, path);
            if (path[0]) os::file_read_patiently(path, texts.arena, &ours);
            repo.notes = first_notes(ours, theirs, texts.arena).len != 0;
        }
        if (kept != r) all->repos[kept] = repo;
        ++kept;
    }
    all->count = kept;
    g.open_count = open_ones(g.sessions, g.open);
    app::request_frame();
}

bool is_here(const Model& m, const char* session) {
    for (const Chat& chat : m.chats)
        if (chat.used && str_eq(chat.session, session)) return true;
    return false;
}

i32 repo_here(const Model& m, const char* folder) {
    for (u32 i = 0; i < m.count; ++i)
        if (path_same(m.repos[i].folder, folder)) return static_cast<i32>(i);
    return -1;
}

// What is there and not here; `names`: of those chats.
struct News {
    bool any = false;
    u32 chats = 0, open = 0;
    char names[400] = "";
};
News news_of(const Model& m, const FirstRepo& r) {
    News n;
    usize at = 0;
    for (u32 c = 0; c < r.count; ++c) {
        const SavedChat& chat = r.chats[c];
        if (is_here(m, chat.session)) continue;
        ++n.chats;
        n.open += open_one(g.open, g.open_count, chat.session) ? 1 : 0;
        const Str name = chat.own[0] ? chat.own : chat.name;
        if (name.len && at + name.len + 8 < sizeof(n.names)) at += format(n.names + at, sizeof(n.names) - at, "%s%s", at ? " \xC2\xB7 " : "", name);
    }
    n.any = n.chats || r.notes || repo_here(m, r.folder) < 0;
    return n;
}

void one_repo(const FirstRepo& r, const News& n, bool* left) {
    const ui::Theme& t = ui::theme();
    ui::Style row;
    row.w = ui::grow();
    row.pad = ui::pad(12, 8);
    row.gap = 3;
    ui::begin(row, 0, "first_repo");
    ui::Style line;
    line.dir = ui::Dir::Row;
    line.w = ui::grow();
    line.gap = 12;
    line.cross = ui::Align::Center;
    ui::begin(line, 0, "line");
    bool wanted = !*left;
    const Str name = path_name(r.folder);
    if (ui::checkbox(name.len ? name : Str(r.folder), &wanted)) *left = !wanted;
    ui::tooltip(r.folder);
    ui::spacer();
    char what[60] = "";
    if (n.chats) format(what, sizeof(what), "%u chat%s", n.chats, r.notes ? " \xC2\xB7 Scratchpad" : "");
    else if (r.notes) format(what, sizeof(what), "Scratchpad");
    ui::text(ui::frame_str(what), ui::status_style());
    ui::end();
    if (n.names[0]) {
        ui::Style under;
        under.w = ui::grow();
        under.pad = ui::Edges{21, 0, 0, 0}; // under the name, and not under its box
        ui::begin(under, 0, "chats");
        ui::TextStyle small = ui::status_style();
        small.ellipsis = true;
        if (*left) small.color = gfx::mix(t.text_muted, t.well, 0.4f);
        ui::text(ui::frame_str(n.names), small);
        ui::end();
    }
    ui::end();
}

// They come asleep: each goes on when it is looked at. The first of them, or -1.
i32 take(Model* m) {
    i32 first = -1;
    u32 repos = 0, chats = 0, no_room = 0;
    bool notes_left = false;
    for (u32 i = 0; i < g.all.count; ++i) {
        const FirstRepo& from = g.all.repos[i];
        if (g.left[i] || !news_of(*m, from).any) continue;
        const i32 at = repo_open(m, from.folder);
        if (at < 0) {
            ++no_room;
            continue;
        }
        ++repos;
        if (first < 0) first = at;
        for (u32 c = 0; c < from.count; ++c) {
            if (is_here(*m, from.chats[c].session)) continue;
            if (chat_keep(m, static_cast<u32>(at), from.chats[c])) ++chats;
            else ++no_room;
        }
        Scratch scratch;
        if (Str text; from.notes && (!scratchpad_of(from.folder, scratch.arena, &text) || !sheets_take_notes(repo_sheets(m, &m->repos[at]), text))) notes_left = true;
    }
    if (no_room && m->repo_held) ui::toast("Qualcosa non si legge adesso: il resto \xC3\xA8 ancora in Orbit 1", ui::TagKind::Warn);
    else if (no_room) ui::toast("Non c'\xC3\xA8 posto per tutto: il resto \xC3\xA8 ancora in Orbit 1", ui::TagKind::Warn);
    else if (notes_left) ui::toast("Uno Scratchpad non si legge: \xC3\xA8 ancora in Orbit 1", ui::TagKind::Warn);
    else if (chats) {
        char words[120];
        format(words, sizeof(words), "%u repository, %u chat: riprendono quando le guardi", repos, chats);
        ui::toast(words);
    }
    return first;
}

} // namespace

void from_orbit_init(const char* folder) {
    if (folder) format(g.folder, sizeof(g.folder), "%s", folder);
}

bool from_orbit_there() {
    if (!g.known) {
        char path[760];
        format(path, sizeof(path), "%s/sessions", g.folder);
        g.there = g.invented || (g.folder[0] && os::path_kind(path) == os::PathKind::Folder);
        g.known = true;
    }
    return g.there;
}

void from_orbit_ask(const Model& m) {
    g.opens = true;
    app::request_frame();
    if (g.invented || g.going) return;
    for (bool& left : g.left) left = false;
    g.ready = false;
    format(g.sessions, sizeof(g.sessions), "%s/sessions", m.config);
    format(g.config, sizeof(g.config), "%s", m.config);
    format(g.notes_in, sizeof(g.notes_in), "%s", m.notes_in);
    g.going = true;
    g.job = job_start(read_all, nullptr);
}

i32 from_orbit_dialog(Model* m, f32 height) {
    if (g.going && job_done(g.job)) {
        g.going = false;
        g.ready = true;
    }
    if (g.opens) ui::open_dialog("first_orbit");
    g.opens = false;
    if (!ui::begin_dialog("first_orbit", "Da Orbit 1", {.width = 560, .can_leave = true})) return -1;
    const ui::Theme& t = ui::theme();
    i32 first = -1;
    u32 shown = 0, chosen = 0, open = 0;
    ui::Style place;
    place.w = ui::grow();
    place.max_h = max_of(120.0f, height - 210);
    place.bg = t.well;
    ui::begin_scroll("first_repos", place);
    for (u32 i = 0; g.ready && i < g.all.count; ++i) {
        const News n = news_of(*m, g.all.repos[i]);
        if (!n.any) continue;
        if (shown++) ui::separator();
        ui::push_id(i + 1);
        one_repo(g.all.repos[i], n, &g.left[i]);
        ui::pop_id();
        if (g.left[i]) continue;
        ++chosen;
        open += n.open;
    }
    if (!shown) {
        ui::Style none;
        none.pad = ui::pad(12, 14);
        ui::begin(none, 0, "none");
        ui::TextStyle words;
        words.color = t.text_muted;
        if (g.ready) ui::text(g.all.count ? "\xC3\x88 gi\xC3\xA0 tutto qui" : "In Orbit 1 non c'\xC3\xA8 niente di aperto", words);
        ui::end();
    }
    ui::end_scroll();
    ui::Style foot;
    foot.dir = ui::Dir::Row;
    foot.w = ui::grow();
    foot.gap = 8;
    foot.cross = ui::Align::Center;
    ui::begin(foot, 0, "foot");
    ui::TextStyle small = ui::status_style();
    small.ellipsis = true;
    if (g.ready && g.unread) ui::text("Qualcosa di Orbit 1 non si legge adesso: chiudi e riprova", small);
    else if (open == 1) ui::text("Una \xC3\xA8 aperta l\xC3\xAC: riprende qui quando la chiudi", small);
    else if (open) ui::textf(small, "%u sono aperte l\xC3\xAC: riprendono qui quando le chiudi", open);
    else if (shown) ui::text("In Orbit 1 non cambia niente", small);
    ui::spacer();
    if (ui::button(shown ? "Annulla" : "Chiudi", ui::ButtonKind::Ghost)) ui::close_dialog();
    if (shown && (ui::button("Porta qui", ui::ButtonKind::Primary, chosen > 0) || (chosen && ui::dialog_key(Key::Enter)))) {
        first = take(m);
        ui::close_dialog();
    }
    ui::end();
    ui::end_dialog();
    return first;
}

void from_orbit_close() {
    if (g.going) job_wait(g.job);
    g.going = false;
}

void from_orbit_invent(const FirstOrbit& all, u32 open_there) {
    g.all = all;
    g.ready = g.invented = g.opens = true; // (it is on the screen at once)
    for (u32 r = 0; r < all.count; ++r)
        for (u32 c = 0; c < all.repos[r].count && g.open_count < open_there; ++c) format(g.open[g.open_count++].session, sizeof(OpenOne::session), "%s", all.repos[r].chats[c].session);
}

} // namespace orbit
