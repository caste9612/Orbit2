#include "tree_work.h"

namespace orbit {
namespace {

struct Asked {
    DiskWork what = DiskWork::None;
    bool running = false;
    char repository[600] = "";
    char from[520] = "", to[520] = "";
    char whole_from[1200] = "", whole_to[1200] = "";
    const char* problem = nullptr;
    JobHandle job;
};
Asked g;

Repo* repo_of(Model* m) {
    for (u32 i = 0; i < m->count; ++i)
        if (str_eq(m->repos[i].folder, g.repository)) return &m->repos[i];
    return nullptr;
}

void end_of_it(Repo* r) {
    if (r && r->sheets) sheets_release(r->sheets);
    g.what = DiskWork::None;
    g.running = false;
    app::request_frame();
}

} // namespace

bool disk_ask(const Repo& r, DiskWork what, Str from, Str to) {
    if (g.what != DiskWork::None || app::capturing()) return false;
    if (from.len >= sizeof(g.from) || to.len >= sizeof(g.to)) return false;
    g.what = what;
    g.running = false;
    g.problem = nullptr;
    format(g.repository, sizeof(g.repository), "%s", r.folder);
    format(g.from, sizeof(g.from), "%s", from);
    format(g.to, sizeof(g.to), "%s", to);
    format(g.whole_from, sizeof(g.whole_from), "%s/%s", r.folder, from);
    format(g.whole_to, sizeof(g.whole_to), "%s/%s", r.folder, to);
    app::request_frame();
    return true;
}

void disk_update(Model* m) {
    if (g.what == DiskWork::None) return;
    Repo* r = repo_of(m);
    const bool moves = g.what == DiskWork::Rename || g.what == DiskWork::Trash;
    if (!g.running) {
        if (!r) return end_of_it(nullptr);
        if (moves && r->sheets) {
            const Hold held = sheets_hold(r->sheets, g.from);
            if (held == Hold::Waits) return; // (the end of a save gives a frame)
            if (held == Hold::No) {
                ui::toast("Ha modifiche che non sono salvate: prima scegli quali tenere", ui::TagKind::Warn);
                return end_of_it(r);
            }
        }
        g.running = true;
        g.job = job_start([](void*) { g.problem = disk_do(g.what, g.whole_from, g.whole_to); }, nullptr);
        return;
    }
    if (!job_done(g.job)) return;
    if (g.problem) {
        ui::toast(g.problem, ui::TagKind::Warn);
        return end_of_it(r);
    }
    if (r) {
        if (g.what == DiskWork::Rename) {
            if (r->sheets) sheets_moved(r->sheets, g.from, g.to);
            if (r->files) files_moved(r->files, g.from, g.to);
        } else if (g.what == DiskWork::Trash) {
            if (r->sheets) sheets_gone(r->sheets, g.from);
        } else if (r->files) {
            files_reveal(r->files, g.to);
            if (g.what == DiskWork::NewFile) { // one makes it to write in it
                repo_show_file(m, r, g.to, -1, true);
                r->sheets->take_focus = true;
            }
        }
    }
    end_of_it(r);
}

void disk_close() {
    if (g.running) job_wait(g.job);
}

} // namespace orbit
