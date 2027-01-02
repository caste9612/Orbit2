#include "shelving.h"

#include "disk.h"
#include "files.h"
#include "patient.h"
#include "session.h"

namespace orbit {

namespace {
constexpr u32 k_most_changes = 16; // waiting to be written
constexpr const char* k_in_repository = ".orbit/shelf.json";
} // namespace

struct Shelving {
    Arena arena;
    char repository[600] = "", mine[900] = ""; // the file that is not in the repository
    Arena now, next;
    ShelfRules rules;
    u32 turned = 0;
    bool ready = false, invented = false;
    ShelfChange waiting[k_most_changes];
    u32 waiting_count = 0;
    bool old = true; // to be read (again)

    // of the job
    JobHandle job;
    bool works = false;
    ShelfChange doing[k_most_changes];
    u32 doing_count = 0;
    ShelfRules read;
    bool unwritten = false;
    bool held = false; // its file is there and cannot be read now
    u32 held_times = 0;
    f64 again_at = 0;
};

namespace {

void work(void* user) {
    Shelving* s = static_cast<Shelving*>(user);
    if (!s->next.base) s->next = arena_create(CELERE_MB(64));
    arena_reset(&s->next);
    char path[1000];
    format(path, sizeof(path), "%s/%s", s->repository, k_in_repository);
    const bool in_repository = os::path_kind(path) == os::PathKind::File;
    if (!in_repository) format(path, sizeof(path), "%s", s->mine);
    Str text;
    const bool there = path[0] && os::path_kind(path) == os::PathKind::File;
    s->held = there && read_patiently(path, &s->next, &text) == Read::Held;
    const bool is_read = !s->held;
    shelf_read(text, &s->read, &s->next);
    s->read.broken = s->read.broken || !is_read;
    s->unwritten = false;
    if (s->doing_count) {
        s->unwritten = s->read.broken || !path[0];
        if (!s->unwritten) {
            for (u32 i = 0; i < s->doing_count; ++i) shelf_change(&s->read, s->doing[i], &s->next);
            const Str after = shelf_write(s->read, text, &s->next);
            Scratch scratch;
            if (!in_repository) os::dir_create(push_strf(scratch.arena, "%s", path_folder(path)).ptr);
            s->unwritten = !after.len || !os::file_write_atomic(path, after.ptr, after.len);
        }
    }
    for (u32 i = 0; i < s->read.count; ++i) {
        ShelfRule& r = s->read.rules[i];
        if (r.by_name) continue;
        format(path, sizeof(path), "%s/%s", s->repository, r.what);
        const os::PathKind kind = os::path_kind(path);
        r.kind = kind == os::PathKind::Folder ? ShelfKind::Folder : kind == os::PathKind::File ? ShelfKind::File : ShelfKind::Nothing;
    }
}

} // namespace

Shelving* shelving_open(const char* repository, const char* kept_in) {
    Shelving* s = arena_new_root<Shelving>(CELERE_MB(1));
    format(s->repository, sizeof(s->repository), "%s", repository);
    const Str name = path_name(repository);
    if (kept_in[0]) format(s->mine, sizeof(s->mine), "%sshelf/%s-%08x.json", kept_in, name.len ? name : Str("disco"), static_cast<u32>(key_of_path(repository)));
    return s;
}

void shelving_close(Shelving* s) {
    for (u32 i = 0; i < 8 && (s->works || (s->waiting_count && !s->invented)); ++i) { // what has just been done is not lost
        s->again_at = 0;
        job_wait(s->job);
        s->works = false;
        if (s->waiting_count) shelving_update(s, {});
    }
    if (s->now.base) arena_destroy(&s->now);
    if (s->next.base) arena_destroy(&s->next);
    Arena own = s->arena; // it is in there itself
    arena_destroy(&own);
}

void shelving_update(Shelving* s, const FilesTold& told) {
    if (s->invented) return;
    s->old = s->old || told.lost;
    for (u32 i = 0; i < told.count && !s->old; ++i) {
        s->old = str_eq(told.paths[i], k_in_repository) || str_eq(told.paths[i], ".orbit");
        for (u32 k = 0; k < s->rules.count && !s->old; ++k) { // something that is there, or a folder it is in, may have come or gone
            const ShelfRule& r = s->rules.rules[k];
            s->old = !r.by_name && str_begins(r.what, told.paths[i], Case::Any) && (r.what.len == told.paths[i].len || r.what.ptr[told.paths[i].len] == '/');
        }
    }
    if (s->works && job_done(s->job)) {
        s->works = false;
        if (s->held && ++s->held_times < 8) { // what was known stays, what was asked waits
            for (u32 i = 0; i < s->waiting_count && s->doing_count < k_most_changes; ++i) s->doing[s->doing_count++] = s->waiting[i];
            for (u32 i = 0; i < s->doing_count; ++i) s->waiting[i] = s->doing[i];
            s->waiting_count = s->doing_count;
            s->again_at = ui::now() + 0.5;
            s->old = true;
            return ui::request_frame_in(0.51f);
        }
        if (!s->held) s->held_times = 0;
        const Arena was = s->now;
        s->now = s->next;
        s->next = was;
        s->rules = s->read;
        for (u32 i = 0; i < s->waiting_count; ++i) shelf_change(&s->rules, s->waiting[i], &s->now); // they are seen already
        s->ready = true;
        ++s->turned;
        if (s->unwritten) ui::toast(s->rules.broken ? "Lo Shelf non si legge: c'\xC3\xA8 un errore nel suo file" : "Lo Shelf non si salva", ui::TagKind::Error);
    }
    if (s->works || (!s->old && !s->waiting_count)) return;
    if (const f64 wait = s->again_at - ui::now(); wait > 0) return ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
    s->old = false;
    s->works = true;
    s->doing_count = s->waiting_count;
    for (u32 i = 0; i < s->waiting_count; ++i) s->doing[i] = s->waiting[i];
    s->waiting_count = 0;
    s->job = job_start(work, s);
}

const ShelfRules& shelving_rules(const Shelving* s) { return s->rules; }
u32 shelving_turned(const Shelving* s) { return s->turned; }
bool shelving_ready(const Shelving* s) { return s->ready; }

void shelving_change(Shelving* s, const ShelfChange& change) {
    if (!s->now.base) s->now = arena_create(CELERE_MB(64));
    if (!s->invented) {
        if (s->waiting_count == k_most_changes) return; // (the disk is stuck)
        s->waiting[s->waiting_count++] = change;
    }
    shelf_change(&s->rules, change, &s->now);
    ++s->turned;
    app::request_frame();
}

void shelving_invent(Shelving* s, Str text) {
    s->invented = s->ready = true;
    if (!s->now.base) s->now = arena_create(CELERE_MB(1));
    arena_reset(&s->now);
    shelf_read(push_str_copy(&s->now, text), &s->rules, &s->now);
    for (u32 i = 0; i < s->rules.count; ++i) s->rules.rules[i].kind = ShelfKind::Folder;
    ++s->turned;
}

} // namespace orbit
