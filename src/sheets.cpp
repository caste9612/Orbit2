#include "sheets.h"

#include "first_orbit.h"
#include "patient.h"

#include "celere/core/parse.h"
#include "disk.h"
#include "git_start.h"
#include "html.h"
#include "page.h"
#include "site_address.h"

namespace orbit {
namespace {

using namespace edit;

constexpr f64 k_notes_rest = 1.5; // seconds after the last letter: notes are saved while one writes them...
constexpr f64 k_file_rest = 15;   // ...and a file, which others read, when one stops for a while or goes elsewhere

void whole_path(const Sheets& s, const Sheet& sheet, char (&out)[1200]) { format(out, sizeof(out), "%s/%s", s.repository, sheet.path); }

// Where a text is until it is saved: also when it cannot be, since its file has been written by others or is gone. Opened again, it is there.
bool draft_path(const Sheets& s, const Document& d, char (&out)[900]) {
    if (!s.kept_in[0] || !d.path[0]) return false;
    const u64 key = key_of_path(d.path);
    format(out, sizeof(out), "%s/unsaved-%08x%08x.txt", s.kept_in, static_cast<u32>(key >> 32), static_cast<u32>(key));
    return true;
}

// While one writes: if Orbit falls, or somebody ends it, what was written is there. True: it is to be looked at again.
bool keep_draft(const Sheets& s, Document* d) {
    char draft[900];
    if (!draft_path(s, *d, draft)) return false;
    const f64 wait = document_keep_draft(d, draft, 0, false, ui::now()); // (and when it is saved, it goes)
    if (wait > 0) ui::request_frame_in(static_cast<f32>(wait));
    return wait > 0 || d->keeping;
}

bool ready(const Sheet& sheet) { return sheet.there && !sheet.text.loading && sheet.text.state == DocState::Ready; }

void watch(Sheet* sheet) { document_watch(&sheet->text, app::window()); }

void picture_watch(Sheet* sheet) {
    sheet->text.stamp = os::file_stamp(sheet->text.path);
    watch(sheet);
}

// Its text is asked for.
void wake(Sheets* s, Sheet* sheet) {
    if (sheet->there) return;
    if (const f64 wait = sheet->draft_at - ui::now(); wait > 0) return ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
    sheet->draft_at = 0;
    sheet->there = true;
    sheet->writing = s->as_text && !gfx::image_is_drawing(sheet->path);
    Document* d = &sheet->text;
    document_init(d);
    if (is_site(*sheet)) {
        sheet->writing = false;
        const Str name = site_name(sheet->path);
        char its[200];
        format(its, sizeof(its), "%s", name);
        document_new(d, its);
        d->path[0] = 0;
        return;
    }
    char path[1200], draft[900];
    if (sheet->path[0]) {
        whole_path(*s, *sheet, path);
    } else {
        char notes[1000];
        sheets_notes_path(s->kept_in, s->repository, notes);
        document_new(d, "Appunti.md");
        if (!notes[0]) return;
        format(path, sizeof(path), "%s", notes);
        document_set_path(d, path);
    }
    format(d->path, sizeof(d->path), "%s", path);
    if (is_picture(sheet->path)) {
        sheet->picture = true;
        d->state = DocState::Failed;
        d->failure = "Non si riesce a leggere";
        picture_watch(sheet);
        return;
    }
    if (draft_path(*s, *d, draft) && os::path_kind(draft) == os::PathKind::File) {
        Scratch scratch;
        Str bytes;
        Draft head;
        const bool read = os::file_read(draft, scratch.arena, &bytes);
        if (read && draft_from_bytes(bytes, &head)) {
            document_load_draft(d, draft, head);
            return;
        }
        if (read ? !put_aside(draft) : os::path_kind(draft) == os::PathKind::File) { // the text of the disk in its place would be written over it
            document_destroy(d);
            sheet->there = false;
            sheet->draft_at = ui::now() + 0.25;
            return ui::request_frame_in(0.26f);
        }
    }
    if (sheet->path[0] || os::path_kind(path) == os::PathKind::File) document_load(d, path);
}

void save(Sheet* sheet, bool careful) {
    Document* d = &sheet->text;
    if (d->saving || !d->path[0] || sheet->held) return;
    sheet->problem = nullptr;
    sheet->tried = d->buffer.revision;
    document_save(d, careful);
}

// What has ended meanwhile, and what others have written in it.
void hear_disk(Sheet* sheet) {
    Document* d = &sheet->text;
    const DocumentNews news = document_update(d, app::window());
    if (news.loaded) sheet->seen = d->buffer.revision;
    if (news.not_saved && !d->save_crossed) sheet->problem = "Non si riesce a salvare";
}

// Saved, if it can be, before what comes next. What cannot is put aside.
void settle(Sheets* s, Sheet* sheet) {
    Document* d = &sheet->text;
    if (!sheet->there) return;
    document_settle(d);
    if (d->state != DocState::Ready) return;
    if (!buffer_modified(d->buffer)) return document_drop_draft(d); // as it was again, a moment ago
    if (d->on_disk == OnDisk::Same && d->path[0]) {
        document_save(d, true);
        document_settle(d);
    }
    char draft[900];
    if (buffer_modified(d->buffer) && draft_path(*s, *d, draft)) document_write_draft(d, draft, 0, false);
}

// The last piece put back as it was, for as long as its notice is there. One for the whole window, as the notice.
struct Reverted {
    u64 notice = 0; // 0: there is none
    Sheets* of = nullptr;
    Sheet* sheet = nullptr;
    u64 revision = 0; // of the text, just after
};
Reverted g_reverted;

void forget_reverted() {
    if (g_reverted.notice) ui::toast_close(g_reverted.notice);
    g_reverted = {};
}

void let_go(Sheet* sheet) {
    if (g_reverted.sheet == sheet) forget_reverted();
    if (sheet->diff) os::command_close(sheet->diff);
    if (sheet->lines_arena.base) arena_destroy(&sheet->lines_arena);
    app::picture_view_close(&sheet->look);
    if (sheet->paged) ui::reader_destroy(&sheet->page);
    app::page_pictures_close(&sheet->pictures);
    if (sheet->there) document_destroy(&sheet->text);
    *sheet = Sheet{};
}

void take_away(Sheets* s, u32 which) {
    Sheet* const gone = s->items[which];
    let_go(gone);
    for (u32 i = which; i + 1 < s->count; ++i) s->items[i] = s->items[i + 1];
    s->items[--s->count] = gone; // its memory is for the next one
    if (s->current > which || s->current == s->count) --s->current;
    s->changed = true;
}

// ---- the lines that are not as in the last commit ----

void ask_git(Sheets* s, Sheet* sheet, const Files* files) {
    const Document& d = sheet->text;
    if (sheet->diff || sheet->invented || !sheet->path[0] || is_site(*sheet) || !files || !files_in_git(files) || d.saving || d.refreshing || d.on_disk != OnDisk::Same || buffer_modified(d.buffer)) return;
    const FileChange* change = files_change(files, sheet->path);
    const Str since = files_since(files); // the last commit, or the one a day began from
    sheet->new_file = change && change->change == Change::New;
    const u32 what[3] = {change ? static_cast<u32>(change->change) + 1 : 0, change ? change->added : 0, change ? change->removed : 0};
    const u64 key = hash_bytes(since.ptr, since.len, hash_bytes(what, sizeof(what), hash_mix(d.bytes_key))) | 1;
    if (key == sheet->diff_of) return;
    if (const f64 wait = sheet->diff_due - ui::now(); wait > 0) return ui::request_frame_in(static_cast<f32>(wait) + 0.01f);
    sheet->diff_of = key;
    sheet->lines = {};
    if (!change || sheet->new_file) {
        document_clear_marks(&sheet->text);
        document_set_gone(&sheet->text, nullptr, 0);
        return;
    }
    char arguments[900];
    format(arguments, sizeof(arguments), "--literal-pathspecs diff -U0 --no-color --no-ext-diff --no-renames --ignore-cr-at-eol --relative %s -- \"%s\"", since, sheet->path);
    sheet->diff = git_start(s->repository, arguments);
    if (!sheet->lines_arena.base) sheet->lines_arena = arena_create(CELERE_MB(16));
    arena_reset(&sheet->lines_arena);
}

void mark(Sheet* sheet) {
    Document* d = &sheet->text;
    document_clear_marks(d);
    for (u32 i = 0; i < sheet->lines.count; ++i) {
        const LineHunk& h = sheet->lines.hunks[i];
        for (u32 k = 0; k < h.added && h.line + k < d->buffer.line_count; ++k) document_mark(d, h.line + k, Info_Marked);
        if (!h.added) document_mark(d, min_of(h.line, d->buffer.line_count - 1), Info_Cut);
    }
}

// Between the lines of the text those that are no longer there. They move with it: given again only when git has told others.
void give_gone(Sheet* sheet) { // also where they are not to be seen: a piece is put back as it was with these
    const FileDiff& diff = sheet->lines;
    if (!file_diff_has_gone(diff)) return document_set_gone(&sheet->text, nullptr, 0);
    Scratch scratch;
    const Str* lines = diff.gone; // as the bytes of the file are
    if (sheet->text.encoding == Encoding::Windows1252) {
        Str* const read = push_array<Str>(scratch.arena, diff.gone_count);
        for (u32 i = 0; i < diff.gone_count; ++i) read[i] = from_1252(diff.gone[i], scratch.arena);
        lines = read;
    }
    GoneLines* gone = push_array<GoneLines>(scratch.arena, diff.count);
    u32 count = 0, at = 0;
    for (u32 i = 0; i < diff.count; ++i) {
        const LineHunk& h = diff.hunks[i];
        if (h.removed) gone[count++] = {min_of(h.line, sheet->text.buffer.line_count), lines + at, h.removed};
        at += h.removed;
    }
    document_set_gone(&sheet->text, gone, count);
}

void hear_git(Sheet* sheet) {
    if (!sheet->diff) return;
    Scratch scratch;
    Str* lines = nullptr;
    const u32 count = os::command_lines(sheet->diff, scratch.arena, &lines);
    for (u32 i = 0; i < count; ++i) file_diff_line(&sheet->lines, &sheet->lines_arena, lines[i]);
    i32 code = 0;
    if (!os::command_ended(sheet->diff, &code)) return;
    os::command_close(sheet->diff);
    sheet->diff = nullptr;
    if (buffer_modified(sheet->text.buffer)) sheet->diff_of = 0; // the lines are others by now: asked again when it is saved
    else if (code == 0) mark(sheet), give_gone(sheet);
    if (code == 0) sheet->diff_failed = 0;
    else if (sheet->diff_failed < k_git_tries) {
        sheet->diff_due = ui::now() + git_wait_after(&sheet->diff_failed);
        sheet->diff_of = 0;
        app::request_frame();
    }
}

// Where one was the last time.
void go_back(Sheet* sheet) {
    Document* d = &sheet->text;
    const u32 end = d->buffer.line_count - 1, top = min_of(sheet->last.top, end);
    d->caret.at = d->caret.anchor = buffer_line_start(d->buffer, min_of(sheet->last.caret, end));
    if (page_shown(*sheet)) sheet->page_line = static_cast<i32>(top);
    else ui::editor_show_line(d, top);
    sheet->goes_back = false;
    app::request_frame();
}

void update(Sheets* s, Sheet* sheet, const Files* files) {
    Document* d = &sheet->text;
    if (ready(*sheet) && !d->watch && d->path[0] && !d->saving && !sheet->held) watch(sheet); // it had been left, or moved
    hear_disk(sheet);
    if (sheet->picture && !sheet->invented) {
        os::FileStamp now;
        if (!d->watch && !sheet->held) picture_watch(sheet);
        else if (os::watch_changed(d->watch, &now) && !(now == d->stamp)) { // drawn again by somebody: read again
            d->stamp = now;
            app::picture_view_close(&sheet->look);
        }
    }
    if (!ready(*sheet)) return;
    keep_draft(*s, d);
    if (sheet->go_to >= 0 || sheet->go_change || sheet->page_heading[0]) sheet->goes_back = false; // one goes elsewhere in it
    if (sheet->goes_back) go_back(sheet);
    if (sheet->go_to >= 0) {
        ui::editor_go_to_line(d, static_cast<u32>(sheet->go_to));
        if (sheet->go_piece.to > sheet->go_piece.from) { // (the line may be another by now)
            const u32 end = buffer_line_end(d->buffer, buffer_line_of(d->buffer, d->caret.at)), start = d->caret.at;
            ui::editor_select(d, min_of(start + sheet->go_piece.from, end), min_of(start + sheet->go_piece.to, end));
        }
        // The words that were looked for are seen in the text; and so is a line of what is drawn, which has none.
        if (sheet->go_piece.to > sheet->go_piece.from || gfx::image_is_drawing(sheet->path) || (html_is(sheet->path) && !sheet->go_change)) sheet->writing = true;
        sheet->page_line = sheet->go_to;
        sheet->go_to = -1;
        sheet->go_change = false;
    }
    if (html_is(sheet->path) && sheet->whole_of != d->buffer.revision + 1) {
        sheet->whole_of = d->buffer.revision + 1;
        sheet->whole = html_whole(*d);
    }
    if (d->buffer.revision != sheet->seen) {
        sheet->seen = d->buffer.revision;
        sheet->edited = ui::now();
        if (buffer_modified(d->buffer)) sheet->writing = true; // it was empty, and so not a page: it does not become one at the first letter
        if (!buffer_modified(d->buffer)) sheet->diff_of = 0; // taken back: the lines are there again, and git says again which
        if (buffer_modified(d->buffer) && sheet->passing) {
            sheet->passing = false;
            s->changed = true;
        }
    }
    if (buffer_modified(d->buffer) && d->on_disk == OnDisk::Same && !d->saving && !d->refreshing && !sheet->held && sheet->tried != d->buffer.revision) {
        // (Left while an earlier save was still going on: what came after it does not wait.)
        const f64 rest = !sheet->here ? 0 : sheet->path[0] ? k_file_rest : k_notes_rest, left = sheet->edited + rest - ui::now();
        if (left <= 0) save(sheet, true);
        else ui::request_frame_in(static_cast<f32>(left) + 0.01f);
    }
    hear_git(sheet);
    if (!sheet->held) ask_git(s, sheet, files);
    if (sheet->go_change && !sheet->diff && sheet->diff_of) { // git has said which lines (or that the file is as it was)
        sheet->go_change = false;
        u32 line = 0;
        if (d->caret.at == 0 && d->caret.anchor == 0 && edit::document_next_mark(*d, d->buffer.line_count - 1, true, &line)) {
            ui::editor_go_to_line(d, line);
            sheet->page_line = static_cast<i32>(line);
        }
    }
}

Sheet* add(Sheets* s) {
    if (!s->items[s->count]) s->items[s->count] = push_new<Sheet>(&s->arena);
    return s->items[s->count++];
}

void open_wanted(Sheets* s) {
    const Str path = s->wanted;
    u32 at = 1;
    const bool site = site_is(path);
    const auto same = [&](const Sheet& sheet) { return site && is_site(sheet) ? str_eq(site_origin(sheet.path), site_origin(path)) : str_eq(sheet.path, path); };
    while (at < s->count && !same(*s->items[at])) ++at;
    if (at == s->count) {
        // In the place of the one opened to have a look; or, when there are too many, of the one that has been there longest.
        u32 out = 0;
        const auto idle = [&](u32 i) { return !s->items[i]->there || (!sheet_unsaved(*s->items[i]) && !s->items[i]->text.saving && !s->items[i]->text.loading); };
        for (u32 i = 1; i < s->count && !out; ++i)
            if (s->items[i]->passing && idle(i)) out = i;
        for (u32 i = 1; i < s->count && !out && s->count == k_most_sheets; ++i)
            if (idle(i)) out = i;
        if (out) take_away(s, out);
        if (s->count == k_most_sheets) return; // every one is being saved: at the next frame
        at = s->count;
        Sheet* sheet = add(s);
        format(sheet->path, sizeof(sheet->path), "%s", path);
        sheet->passing = true;
    }
    Sheet* sheet = s->items[at];
    sheet->closing = false;
    if (site && path.len > site_origin(path).len + 1) format(sheet->path, sizeof(sheet->path), "%s", path); // else it is that server, wherever one is in it
    if (s->wanted_stays) sheet->passing = false;
    if (s->wanted_line >= 0) sheet->go_to = s->wanted_line;
    sheet->go_piece = s->wanted_piece;
    sheet->go_change = s->wanted_change;
    format(sheet->page_heading, sizeof(sheet->page_heading), "%s", s->wanted_heading);
    s->wanted[0] = 0;
    s->changed = true;
    sheet_show(s, at);
    if (sheet->page_heading[0]) sheet->writing = false;
}

} // namespace

bool is_picture(Str path) {
    constexpr const char* k_ends[] = {".png", ".jpg", ".jpeg", ".gif", ".bmp", ".ico", ".webp", ".tif", ".tiff"};
    for (const Str end : k_ends)
        if (str_ends(path, end, Case::Any)) return true;
    return false;
}

bool is_site(const Sheet& sheet) { return site_is(sheet.path); }

Sheets* sheets_make(const char* repository, const char* kept_in) {
    Sheets* s = arena_new_root<Sheets>(CELERE_MB(4));
    format(s->repository, sizeof(s->repository), "%s", repository);
    format(s->kept_in, sizeof(s->kept_in), "%s", kept_in);
    add(s); // the notes
    return s;
}

void sheets_restore(Sheets* s, const SavedRepo& from) {
    for (u32 i = 0; i < from.file_count && s->count < k_most_sheets; ++i) format(add(s)->path, sizeof(Sheet::path), "%s", from.files[i]);
    s->current = from.sheet < s->count ? from.sheet : 0;
    for (u32 i = 0; i < s->count; ++i) {
        Sheet& sheet = *s->items[i];
        sheet.last = i ? from.at[i - 1] : from.notes;
        sheet.goes_back = sheet.last.top || sheet.last.caret;
    }
}

LinePlace sheet_place(const Sheet& sheet) {
    const Document& d = sheet.text;
    if (!ready(sheet) || sheet.goes_back || sheet.picture || is_site(sheet) || html_shown(sheet)) return sheet.last; // (not looked at, or it has no lines)
    LinePlace at;
    at.caret = buffer_line_of(d.buffer, d.caret.at);
    if (page_shown(sheet)) at.top = sheet.paged ? ui::reader_line(sheet.page) : sheet.last.top;
    else at.top = ui::editor_line(d);
    return at;
}

void sheets_notes_path(const char* kept_in, const char* repository, char (&out)[1000]) {
    out[0] = 0;
    if (!kept_in[0]) return;
    usize from = std::strlen(repository);
    while (from && repository[from - 1] != '/' && repository[from - 1] != '\\') --from;
    const char* const name = repository[from] ? repository + from : "disco"; // ("C:\")
    format(out, sizeof(out), "%s/%s-%08x.md", kept_in, name, static_cast<u32>(key_of_path(repository)));
}

bool sheets_take_notes(Sheets* s, Str theirs) {
    Scratch scratch;
    Sheet* const notes = s->items[0];
    if (notes->there) {
        Document* const d = &notes->text;
        if (!ready(*notes)) return false;
        const Str all = first_notes(buffer_text(&d->buffer), theirs, scratch.arena);
        if (all.len) buffer_edit(&d->buffer, 0, buffer_len(d->buffer), all, edit::EditKind::Other, d->caret, d->caret); // (what was there is at the same place)
        return true;
    }
    char path[1000];
    Str ours;
    sheets_notes_path(s->kept_in, s->repository, path);
    if (!path[0] || os::file_read_patiently(path, scratch.arena, &ours) == os::FileRead::Held) return false;
    const Str all = first_notes(ours, theirs, scratch.arena);
    return !all.len || os::file_write_atomic(path, all.ptr, all.len);
}

void sheets_free(Sheets* s) {
    for (u32 i = 0; i < s->count; ++i) {
        settle(s, s->items[i]);
        let_go(s->items[i]);
    }
    Arena own = s->arena; // it is in there itself
    arena_destroy(&own);
}

// The pages that are open have pictures from other files: those that somebody has drawn again.
void tell_pictures(Sheets* s, const FilesTold& told) {
    if (!told.count && !told.lost) return;
    const auto tell = [&](const char* path) {
        for (u32 i = 0; i < s->count; ++i)
            if (s->items[i]->paged) app::page_picture_changed(&s->items[i]->pictures, path);
    };
    if (told.lost) return tell(nullptr);
    for (u32 i = 0; i < told.count; ++i) {
        if (!is_picture(told.paths[i]) && !gfx::image_is_drawing(told.paths[i])) continue;
        char path[1200];
        format(path, sizeof(path), "%s/%s", s->repository, told.paths[i]);
        tell(path);
    }
}

void sheets_update(Sheets* s, const Files* files, bool shown) {
    s->in_view = true;
    tell_pictures(s, files_told(files));
    html_told(s->repository, files_told(files));
    html_hear(s);
    if (s->wanted[0]) open_wanted(s);
    if (shown) wake(s, sheet_now(s));
    for (u32 i = 0; i < s->count; ++i)
        if (s->items[i]->there) update(s, s->items[i], files);
    for (u32 i = s->count; i-- > 1;) {
        Sheet* sheet = s->items[i];
        if (!sheet->closing || sheet->text.saving || sheet->text.loading) continue;
        settle(s, sheet); // (it has been saved, unless it could not be)
        take_away(s, i);
    }
}

bool sheet_unsaved(const Sheet& sheet) { return ready(sheet) && buffer_modified(sheet.text.buffer); }

void sheet_rewritten(Sheets* s, Sheet* sheet) {
    sheet->seen = sheet->text.buffer.revision;
    sheet->edited = ui::now() - k_file_rest;
    if (sheet->passing) s->changed = true;
    sheet->passing = false;
    if (sheet_unsaved(*sheet) && sheet->text.on_disk == OnDisk::Same) save(sheet, true);
    app::request_frame();
}

void sheet_revert(Sheets* s, Sheet* sheet, const edit::Hunk& piece) {
    document_put_back(&sheet->text, piece);
    if (sheet_unsaved(*sheet) && sheet->text.on_disk == OnDisk::Same) save(sheet, true); // it is a gesture of its own, not letters among others
    forget_reverted();
    g_reverted = {ui::toast_button("Rimesso com'era", "Annulla", ui::TagKind::Ok), s, sheet, sheet->text.buffer.revision};
}

void sheets_notice() {
    if (!g_reverted.notice) return;
    Document* d = &g_reverted.sheet->text;
    const bool pressed = ui::toast_pressed(g_reverted.notice);
    if (d->buffer.revision != g_reverted.revision) return forget_reverted(); // the last step is another by now
    if (!pressed) return;
    edit::Caret caret = d->caret;
    if (buffer_undo(&d->buffer, &caret)) {
        d->caret = caret;
        if (!buffer_modified(d->buffer)) document_clear_changed(d);
        if (sheet_unsaved(*g_reverted.sheet) && d->on_disk == OnDisk::Same && !d->saving) save(g_reverted.sheet, true);
        g_reverted.of->in_view = true; // looked at once more, also if its repository is not the one in front: for the end of the save
    }
    g_reverted = {};
    app::request_frame();
}

void sheet_left(Sheets*, Sheet* sheet) {
    sheet->here = false;
    if (sheet_unsaved(*sheet) && sheet->text.on_disk == OnDisk::Same) save(sheet, true);
}

void sheets_leave(Sheets* s) {
    if (!s->in_view) return;
    bool busy = false;
    for (u32 i = 0; i < s->count; ++i) {
        Sheet* sheet = s->items[i];
        if (!sheet->there) continue;
        Document* d = &sheet->text;
        hear_disk(sheet);
        if (sheet_unsaved(*sheet) && sheet->tried != d->buffer.revision) sheet_left(s, sheet);
        if (sheet->diff) {
            os::command_close(sheet->diff);
            sheet->diff = nullptr;
            sheet->diff_of = 0;
        }
        busy = keep_draft(*s, d) || busy || d->saving || d->loading; // (a finished job gives a frame)
        if (d->saving || d->loading) continue;
        os::watch_end(d->watch); // looked at again when it is back: document_watch says if it is another by then
        d->watch = 0;
    }
    s->in_view = busy;
}

void sheets_save_now(Sheets* s) {
    for (u32 i = 0; i < s->count; ++i) settle(s, s->items[i]);
}

void sheet_show(Sheets* s, u32 which) {
    if (which >= s->count) return;
    if (which != s->current) {
        if (sheet_now(s)->there) sheet_left(s, sheet_now(s));
        s->current = which;
        s->changed = true;
    }
    wake(s, sheet_now(s));
    app::request_frame();
}

void sheet_open(Sheets* s, Str path, i32 line, bool stays, Stretch piece) {
    if (!path.len || path.len >= sizeof(s->wanted)) return;
    format(s->wanted, sizeof(s->wanted), "%s", path);
    s->wanted_line = line;
    s->wanted_stays = stays;
    s->wanted_piece = piece;
    s->wanted_change = false;
    s->wanted_heading[0] = 0;
    app::request_frame();
}

void sheet_open_site(Sheets* s, Str address) { sheet_open(s, address, -1, true); }

void sheet_open_heading(Sheets* s, Str path, i32 line, Str heading) {
    sheet_open(s, path, line, true);
    format(s->wanted_heading, sizeof(s->wanted_heading), "%s", heading);
    s->take_focus = true;
}

void sheet_open_change(Sheets* s, Str path) {
    sheet_open(s, path, -1, false);
    s->wanted_change = true;
}

bool sheet_next_change(Sheet* sheet, bool forward) {
    if (!ready(*sheet)) return false;
    Document* d = &sheet->text;
    u32 line = 0;
    if (!edit::document_next_mark(*d, buffer_line_of(d->buffer, d->caret.at), forward, &line)) return false;
    ui::editor_go_to_line(d, line);
    sheet->page_line = static_cast<i32>(line);
    app::request_frame();
    return true;
}

void sheet_close(Sheets* s, u32 which) {
    if (!which || which >= s->count) return;
    Sheet* sheet = s->items[which];
    if (which == s->current) sheet_show(s, which + 1 < s->count ? which + 1 : which - 1);
    else if (sheet->there) sheet_left(s, sheet);
    sheet->closing = true;
    s->changed = true;
    app::request_frame();
}

void sheet_save(Sheets*, Sheet* sheet) {
    if (ready(*sheet) && (edit::document_modified(sheet->text) || sheet->problem)) save(sheet, false);
}

namespace {
bool is_at(const Sheet& sheet, Str path) { // that file, or one in that folder
    const Str own = sheet.path;
    return path.len && own.len >= path.len && std::memcmp(own.ptr, path.ptr, path.len) == 0 && (own.len == path.len || own.ptr[path.len] == '/');
}
} // namespace

Hold sheets_saved(Sheets* s, Str path) {
    Hold answer = Hold::Yes;
    for (u32 i = 1; i < s->count; ++i) {
        Sheet* sheet = s->items[i];
        if (!sheet->there || !is_at(*sheet, path)) continue;
        Document* d = &sheet->text;
        if (sheet_unsaved(*sheet) && !d->saving && !d->refreshing) {
            if (d->on_disk != OnDisk::Same || sheet->problem) return Hold::No;
            save(sheet, true);
        }
        if (d->saving || d->loading || d->refreshing) answer = Hold::Waits;
    }
    return answer;
}

Hold sheets_hold(Sheets* s, Str path) {
    const Hold answer = sheets_saved(s, path);
    if (answer != Hold::Yes) return answer;
    for (u32 i = 1; i < s->count; ++i) {
        Sheet* sheet = s->items[i];
        if (!is_at(*sheet, path)) continue;
        sheet->held = true;
        if (!sheet->there) continue;
        os::watch_end(sheet->text.watch); // a folder that is looked at does not move
        sheet->text.watch = 0;
    }
    return Hold::Yes;
}

void sheets_moved(Sheets* s, Str from, Str to) {
    for (u32 i = 1; i < s->count; ++i) {
        Sheet* sheet = s->items[i];
        if (!sheet->held || !is_at(*sheet, from)) continue;
        char path[520], whole[1200];
        format(path, sizeof(path), "%s%s", to, sheet->path + from.len);
        format(sheet->path, sizeof(sheet->path), "%s", path);
        if (!sheet->there) continue;
        if (is_picture(sheet->path) != sheet->picture && !sheet_unsaved(*sheet)) { // it is looked at another way: from the beginning
            let_go(sheet);
            format(sheet->path, sizeof(sheet->path), "%s", path);
            continue;
        }
        whole_path(*s, *sheet, whole);
        document_set_path(&sheet->text, whole);
        sheet->diff_of = 0; // asked again to git, under this name
    }
    s->changed = true;
    sheets_release(s);
}

void sheets_gone(Sheets* s, Str path) {
    for (u32 i = s->count; i-- > 1;) {
        Sheet* sheet = s->items[i];
        if (!sheet->held || !is_at(*sheet, path)) continue;
        if (sheet->there && buffer_modified(sheet->text.buffer)) continue; // written in the moment it took: it stays, and says that the file is gone
        take_away(s, i);
    }
    sheets_release(s);
}

void sheets_release(Sheets* s) {
    for (u32 i = 1; i < s->count; ++i) s->items[i]->held = false;
}

void sheets_invent(Sheets* s, Str notes, Str path, Str text, Str hunks) {
    Sheet* sheet = sheet_now(s);
    wake(s, sheet);
    document_set_text(&sheet->text, notes);
    if (!path.len) return;
    sheet = add(s);
    format(sheet->path, sizeof(sheet->path), "%s", path);
    sheet->there = true;
    document_init(&sheet->text);
    document_new(&sheet->text, sheet->path + (path.len - path_name(path).len));
    document_set_text(&sheet->text, text);
    sheet->lines_arena = arena_create(CELERE_KB(64));
    for (Str line; next_line(&hunks, &line);) file_diff_line(&sheet->lines, &sheet->lines_arena, line);
    mark(sheet);
    give_gone(sheet);
    sheet->invented = true;
}

void sheets_invent_picture(Sheets* s, Str path) {
    Sheet* sheet = add(s);
    format(sheet->path, sizeof(sheet->path), "%s", path);
    sheet->there = sheet->picture = sheet->invented = true;
    document_init(&sheet->text);
    format(sheet->text.path, sizeof(sheet->text.path), "%s", path);
    sheet->text.state = DocState::Failed;
}

} // namespace orbit
