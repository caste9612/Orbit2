#include "running.h"

#include "claude_files.h"
#include "clock.h"
#include "patient.h"

#include "celere/core/text.h"

#include <cstring>

namespace orbit {

struct RunWork {
    char path[700] = "";
    // The file, read; what was found; the file, written.
    JobHandle reading, finding, writing;
    bool reads = false, finds = false, writes = false;
    bool read_again = false, find_again = false;
    RunList read, found, write;
    bool has_file = false, written = false, told = false;
    bool held = false; // it is there, and cannot be read now
    f64 again_at = 0, again_in = 0.5; // the disk may not be there today: each time it waits twice as long
    bool invented = false; // there is nothing on the disk to be looked at
};

namespace {

void read_job(void* user) {
    RunWork* w = static_cast<RunWork*>(user);
    Scratch scratch;
    Str text;
    const os::FileRead read = os::file_read_patiently(w->path, scratch.arena, &text);
    w->has_file = read == os::FileRead::Whole;
    w->held = read == os::FileRead::Held;
    if (w->has_file) runs_read(text, &w->read);
}

void find_job(void* user) {
    const Runs* r = static_cast<const Runs*>(user);
    runs_find(r->folder, &r->work->found);
}

void write_job(void* user) {
    RunWork* w = static_cast<RunWork*>(user);
    Scratch scratch;
    Str before;
    w->written = false;
    if (os::file_read_patiently(w->path, scratch.arena, &before) == os::FileRead::Held) return; // it is not covered
    RunList* const was = push_new<RunList>(scratch.arena);
    if (before.len) runs_read(before, was);
    if (was->broken) return; // what is in it is of the user, and it would go
    const Str text = runs_write(w->write, before, scratch.arena);
    os::dir_create(push_strf(scratch.arena, "%s", path_folder(w->path)).ptr);
    w->written = os::file_write_atomic(w->path, text.ptr, text.len);
}

// One argument of a command line, whatever is in it.
Str quoted(Str text, Arena* arena) {
    char* const out = static_cast<char*>(arena_push(arena, text.len * 2 + 3, 1));
    usize at = 0, bars = 0;
    out[at++] = '"';
    for (usize i = 0; i < text.len; ++i) {
        const char c = text.ptr[i];
        if (c == '"') // the bars before it are doubled, and it has one of its own
            for (usize b = 0; b <= bars; ++b) out[at++] = '\\';
        bars = c == '\\' ? bars + 1 : 0;
        out[at++] = c;
    }
    for (usize b = 0; b < bars; ++b) out[at++] = '\\';
    out[at++] = '"';
    out[at] = 0;
    return Str(out, at);
}

void run_free(Run* run) {
    if (run->terminal) term::terminal_destroy(run->terminal);
    *run = Run{};
}

} // namespace

Runs* runs_open(const char* repository) {
    Runs* r = arena_new_root<Runs>(CELERE_MB(2));
    format(r->folder, sizeof(r->folder), "%s", repository);
    r->work = push_new<RunWork>(&r->arena);
    format(r->work->path, sizeof(r->work->path), "%s/.orbit/run.json", repository);
    r->work->read_again = true;
    return r;
}

void runs_close(Runs* r) {
    if (!r) return;
    job_wait(r->work->reading);
    job_wait(r->work->finding);
    job_wait(r->work->writing);
    for (u32 i = 0; i < r->count; ++i) run_free(&r->live[i]);
    arena_delete_root(r);
}

void runs_update(Runs* r, const FilesTold* told) {
    RunWork* w = r->work;
    if (told) {
        w->read_again = w->read_again || told->lost;
        for (u32 i = 0; i < told->count; ++i) w->read_again = w->read_again || path_same(told->paths[i], ".orbit/run.json") || path_same(told->paths[i], ".orbit");
    }
    if (w->reads && job_done(w->reading)) {
        w->reads = false;
        r->list.held = w->held;
        if (!w->held) w->again_in = 0.5;
        if (w->held) { // (one that is changed now would lose what is in there)
            r->list.broken = true;
            w->again_at = ui::now() + w->again_in;
            w->again_in = min_of(w->again_in * 2, 60.0);
        } else if (!w->has_file) r->list.count = 0, r->list.there = r->list.broken = false;
        else if (w->read.broken) r->list.broken = true; // what there was stays: better than nothing
        else r->list = w->read;
    }
    if (w->again_at > 0) {
        if (const f64 wait = w->again_at - ui::now(); wait > 0) ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
        else w->read_again = true, w->again_at = 0;
    }
    if (w->read_again && !w->reads && !w->writes) {
        w->read_again = false;
        w->reads = true;
        w->reading = job_start(read_job, w);
    }
    if (w->finds && job_done(w->finding)) {
        w->finds = false;
        r->found = w->found;
        r->found_ready = true;
    }
    if (w->find_again && !w->finds) {
        w->find_again = false;
        w->finds = true;
        w->finding = job_start(find_job, r);
    }
    if (w->writes && job_done(w->writing)) {
        w->writes = false;
        w->told = w->read_again = true;
    }
    for (u32 i = 0; i < r->count; ++i) {
        Run& run = r->live[i];
        if (!run_goes(run)) continue;
        if (term::terminal_ended(run.terminal, &run.code)) {
            run.ended = true;
            run.end_at = 0;
            run.lasted = max_of<i64>(time_now() - run.started, 0);
            run.stopped = run.stopped || ui::now() - run.interrupted_at < 5;
            if (run_failed(run) && !r->shown) { // it is what one was waiting for
                r->shown = true;
                r->current = i;
            }
            app::request_frame();
            continue;
        }
        if (run.end_at > 0) {
            if (const f64 left = run.end_at - ui::now(); left > 0) {
                ui::request_frame_in(static_cast<f32>(left) + 0.01f);
            } else {
                run.end_at = 0; // in a moment it has ended, and what it wrote stays
                term::terminal_stop(run.terminal);
            }
        }
        if (told && r->shown && r->current == i) continue; // it is drawn
        // One that nobody looks at tells of its first news only, and its end would come after that: a few times a second it is heard.
        constexpr f64 k_often = 0.3;
        if (const f64 left = run.looked_at + k_often - ui::now(); left > 0 && run.looked_at > 0) {
            ui::request_frame_in(static_cast<f32>(left) + 0.01f);
        } else {
            run.looked_at = ui::now();
            term::terminal_seen(run.terminal);
        }
    }
}

void runs_look(Runs* r) { r->work->find_again = !r->work->invented; }

void runs_save(Runs* r, const RunList& list) {
    RunWork* w = r->work;
    r->list = list;
    r->list.there = true;
    r->list.broken = false;
    if (w->invented) return;
    job_wait(w->writing);
    w->write = list;
    w->writes = true;
    w->writing = job_start(write_job, w);
}

const char* runs_saved(Runs* r) {
    if (!r->work->told) return nullptr;
    r->work->told = false;
    return r->work->written ? "" : "Il file dei comandi non si scrive";
}

const RunEntry* run_first(const Runs& r) {
    if (r.chosen.command[0]) return &r.chosen;
    return r.list.count ? &r.list.items[0] : nullptr;
}

i32 run_place(const Runs& r, const RunEntry& e) {
    for (u32 i = 0; i < r.count; ++i)
        if (run_same(r.live[i].entry, e)) return static_cast<i32>(i);
    return -1;
}

void run_leave(Runs* r, u32 which) {
    run_free(&r->live[which]);
    for (u32 i = which; i + 1 < r->count; ++i) r->live[i] = r->live[i + 1];
    r->live[--r->count] = Run{};
    if (r->current > which || r->current >= r->count) r->current = r->current ? r->current - 1 : 0;
    r->shown = r->shown && r->count;
}

void runs_tidy(Runs* r) {
    for (u32 i = r->count; i-- > 0;)
        if (!run_goes(r->live[i])) run_leave(r, i);
}

bool run_start(Runs* r, const RunEntry& asked) {
    const RunEntry e = asked; // (it may be of what moves here)
    i32 at = run_place(*r, e);
    if (at < 0 && r->count == k_most_live)
        for (u32 i = 0; i < r->count && at < 0; ++i)
            if (!run_goes(r->live[i])) at = static_cast<i32>(i);
    if (at < 0 && r->count == k_most_live) return false;
    if (at < 0) at = static_cast<i32>(r->count++);
    Run& run = r->live[at];
    run_free(&run);
    run.entry = e;
    if (!run_same(r->chosen, e) || !str_eq(r->chosen.name, e.name)) r->changed = true;
    r->chosen = e;
    r->current = static_cast<u32>(at);
    r->shown = true;
    run.started = time_now();
    app::request_frame();

    Scratch scratch;
    const Str folder = e.folder[0] ? push_strf(scratch.arena, "%s/%s", r->folder, e.folder) : Str(r->folder);
    if (r->work->invented) { // in a picture nothing is started
        run.problem = "Non si avvia";
        return true;
    }
    if (!run_folder_inside(e.folder) || os::path_kind(folder.ptr) != os::PathKind::Folder) {
        run.problem = "La cartella non c'\xC3\xA8";
        return true;
    }
    // By the shell of the user, that knows their tools; and it ends as its command does, or as badly as it can say.
    const Str script = push_strf(scratch.arena, "$global:LASTEXITCODE = 0\n%s\nif (-not $? -and -not $LASTEXITCODE) { exit 1 }\nexit $LASTEXITCODE", e.command);
    term::TerminalDesc desc;
    desc.folder = folder.ptr;
    desc.environment = k_not_of_a_chat;
    desc.wake = [](void*) { app::request_repaint(); };
    constexpr const char* k_shells[] = {"pwsh.exe", "powershell.exe"};
    for (const char* const shell : k_shells) {
        if (run.terminal || !os::command_found(shell)) continue;
        desc.command = push_strf(scratch.arena, "%s -NoLogo -Command %s", shell, quoted(script, scratch.arena)).ptr;
        run.terminal = term::terminal_create(desc);
    }
    if (!run.terminal) run.problem = "Non si avvia";
    return true;
}

void run_stop(Runs* r, u32 which) {
    Run& run = r->live[which];
    if (!run_goes(run)) return;
    run.stopped = true;
    if (run.end_at > 0) run.end_at = ui::now(); // asked twice: at once
    else {
        term::terminal_send(run.terminal, "\x03");
        run.end_at = ui::now() + 3;
    }
    app::request_frame();
}

u32 runs_going(const Runs& r) {
    u32 going = 0;
    for (u32 i = 0; i < r.count; ++i) going += run_goes(r.live[i]) ? 1 : 0;
    return going;
}

Str run_last_lines(const Run& run, u32 most, usize bytes, Arena* arena) {
    if (!run.terminal) return {};
    const term::Screen* const screen = term::terminal_lock(run.terminal);
    const term::ScreenState& s = term::screen_state(screen);
    const u64 end = s.first + s.history + s.rows;
    Str text = str_trim(term::screen_text(screen, arena, {end - min_of<u64>(end - s.first, most), 0}, {end, 0}));
    term::terminal_unlock(run.terminal);
    if (text.len > bytes) { // from the beginning of a line
        text = str_part(text, text.len - bytes);
        text = str_part(text, min_of(str_find(text, "\n") + 1, text.len));
    }
    return text;
}

void runs_invent(Runs* r, const RunList& list, const RunList& found) {
    r->list = list;
    r->found = found;
    r->found_ready = true;
    r->work->read_again = false;
    r->work->invented = true;
}

Run* run_invent(Runs* r, const RunEntry& e, Str screen, i64 since, i32 code) {
    Run* run = &r->live[r->count];
    r->current = r->count++;
    r->chosen = e;
    r->shown = true;
    run->entry = e;
    run->terminal = term::terminal_create();
    term::terminal_feed(run->terminal, "\x1b[?25l");
    term::terminal_feed(run->terminal, screen);
    run->started = time_now() - since;
    run->lasted = since;
    run->ended = run->told = code >= 0;
    run->code = max_of(code, 0);
    return run;
}

} // namespace orbit
