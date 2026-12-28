#include "html.h"

#include "celere/core/json.h"
#include "celere/web/web.h"
#include "files.h"
#include "html_hands.h"
#include "html_place.h"
#include "site_address.h"

namespace orbit {

namespace {

constexpr f64 k_kept = 30;     // seconds a page that is no longer on the screen keeps its browser: one goes away, and comes back
constexpr f64 k_settled = 0.2; // after the last of the files that changed: who writes them writes more than one

struct Read { // where a page had been left
    u64 page = 0;
    f64 at = 0;
};

struct {
    char data[700] = "";
    const char* invented = "";
    web::View* view = nullptr;
    u64 id = 0;              // of its box
    f32 px = 0;              // and how wide it is
    char repository[600] = "";
    char file[1200] = "";    // the page, on the disk; or the address of a site
    bool site = false;
    char went[520] = "";     // of a site: where it is now, when it went there by itself
    u32 loads = 0;           // how many pages the view has read: at another one what was put in it is no longer there
    u32 tries = 0;           // a site that does not answer may be about to
    char page[520] = "";     // from the repository
    os::FileStamp stamp;     // as it was when it was read
    bool declared = false;   // in this frame
    bool told = false;       // that it is ready: what follows is done once for each time it is read
    f64 last = 0;            // when it was on the screen
    f64 again = 0;           // when it is to be read again; 0: it is not
    char link[1400] = "";
    char parts[24 << 10] = ""; // the other files it is made of, one for each line, from the repository
    char heard[40 << 10] = ""; // from the page, for html_hear
    char note[1024] = "";
    bool pointing = false, pointing_told = false; // the next click points at something; and the page knows
    bool point_there = false;                     // to be told: what the right button was pressed on
    bool editing = false, edit = false;           // a text of it is being written; and it can begin, which is to be told
    u64 mine = 0;                                 // the revision of the text that came from the page, and one: it is as it is there already
    char looked[256] = "";   // for this, in the page
    bool looked_case = false;
    f64 zoom = 1;            // so that it is all there from side to side...
    f64 natural = 0;         // ...a page made for a wider place: this wide. 0: it takes the room there is
    f64 room = 0, room_px = 0; // how wide the place was for it, at its natural size, and in pixels
    Read read[16];
    u32 next_read = 0;
} g;

// Goes back to where it had been left, says where it is scrolled to, how wide it would be, and which files it is made of.
constexpr char k_script[] =
    "(()=>{const y=%.0f;if(y>0&&!location.hash)scrollTo(0,y);let t=0;"
    "addEventListener('scroll',()=>{clearTimeout(t);t=setTimeout(()=>chrome.webview.postMessage({at:Math.round(scrollY)}),120)},{passive:true});"
    "const u=new Set();for(const e of document.querySelectorAll('link[href],script[src],img[src],source[src],iframe[src],video[src]'))u.add(e.href||e.src);"
    "for(const e of performance.getEntriesByType('resource'))u.add(e.name);"
    "return{wide:document.documentElement.scrollWidth,room:innerWidth,files:[...u].filter(x=>x.startsWith('file:')).join('\\n')}})()";

Read* read_of(u64 page, bool make) {
    for (Read& r : g.read)
        if (r.page == page) return &r;
    if (!make) return nullptr;
    Read& r = g.read[g.next_read++ % CELERE_ARRAY_COUNT(g.read)];
    r = Read{page, 0};
    return &r;
}

char low(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

u64 key() { return hash_str(g.file, k_hash_seed); }

void fit() { // a little smaller, rather than cut: down to half
    const f64 px = static_cast<f64>(g.px);
    const f64 zoom = g.natural > 0 && g.room_px > 0 && px > 0 ? clamp(g.room * px / g.room_px / g.natural, 0.5, 1.0) : 1.0;
    if (zoom - g.zoom < 0.005 && g.zoom - zoom < 0.005) return;
    g.zoom = zoom;
    web::view_zoom(g.view, zoom);
}

void parts_are(void*, Str json) {
    Scratch scratch;
    const f64 wide = json_number(json, "wide"), room = json_number(json, "room");
    if (room > 0 && wide > room * 1.03 && wide < 1e6) {
        g.natural = wide;
        g.room = room * g.zoom;
        g.room_px = static_cast<f64>(g.px);
        app::request_frame();
    }
    const Str files = json_string(json, "files", scratch.arena);
    usize n = 0;
    for (usize i = 0; i < files.len;) {
        usize end = i;
        while (end < files.len && files.ptr[end] != '\n') ++end;
        web::FilePlace place;
        char inside[600];
        if (web::address_file(scratch.arena, Str(files.ptr + i, end - i), &place) && path_inside(g.repository, place.path, inside, sizeof(inside)) &&
            n + std::strlen(inside) + 2 < sizeof(g.parts))
            n += format(g.parts + n, sizeof(g.parts) - n, "%s\n", inside);
        i = end + 1;
    }
    g.parts[n] = 0;
}

bool is_part(Str path) { // the page itself is followed by its text
    for (const char* at = g.parts; *at;) {
        const char* end = at;
        while (*end && *end != '\n') ++end;
        usize same = 0;
        while (same < path.len && at + same < end && low(at[same]) == low(path.ptr[same])) ++same;
        if (same == path.len && at + same == end) return true;
        at = *end ? end + 1 : end;
    }
    return false;
}

void heard(void*, Str json) { // from the script above; or from the page, that may say anything
    const f64 at = json_number(json, "at", -1);
    if (at >= 0 && at < 1e9 && g.told) read_of(key(), true)->at = at;
    Str raw;
    if (json_member(json, "editing", &raw)) g.editing = str_eq(raw, "true");
    if (json_member(json, "aimed", &raw)) g.pointing = g.pointing_told = false;
    const bool write = json_member(json, "write", &raw);
    if (json_member(json, "pick", &raw)) {
        if (!g.pointing && !g.point_there) return; // nobody asked
        g.pointing = g.pointing_told = g.point_there = false;
    } else if (!write && !json_member(json, "may", &raw) && !json_member(json, "step", &raw)) {
        return;
    }
    if ((g.heard[0] && !write) || json.len >= sizeof(g.heard)) return;
    format(g.heard, sizeof(g.heard), "%s", json);
    app::request_frame();
}

HtmlElement element_of(Str json, Arena* arena) {
    HtmlElement e;
    e.name = json_string(json, "name", arena);
    e.id = json_string(json, "id", arena);
    e.classes = json_string(json, "classes", arena);
    e.words = json_string(json, "words", arena);
    e.nth = static_cast<u32>(clamp(json_number(json, "nth"), 0.0, 1e6));
    e.of = static_cast<u32>(clamp(json_number(json, "of"), 0.0, 1e6));
    return e;
}

// "docs/temi.html:31 «Tema scuro»": the line where that piece is written, or what it is in when a script has made it.
void note_of(Sheet* sheet, Str elements) {
    Scratch scratch;
    const Str source = edit::buffer_text(&sheet->text.buffer);
    HtmlElement first;
    HtmlPlace place;
    bool found = false, one = false;
    for (Str json; !found && json_next(&elements, &json); one = true) {
        const HtmlElement e = element_of(json, scratch.arena);
        if (!one) first = e;
        found = !g.site && html_place(source, e, &place);
    }
    usize n = format(g.note, sizeof(g.note), "%s", sheet->path);
    if (found) n += format(g.note + n, sizeof(g.note) - n, ":%u", place.line + 1);
    n += format(g.note + n, sizeof(g.note) - n, " ");
    if (first.words.len) {
        constexpr usize k_most = 60;
        usize len = min_of(first.words.len, k_most);
        while (len < first.words.len && len && (static_cast<u8>(first.words.ptr[len]) & 0xC0) == 0x80) --len;
        n += format(g.note + n, sizeof(g.note) - n, "\xC2\xAB%s%s\xC2\xBB ", Str(first.words.ptr, len), len < first.words.len ? "\xE2\x80\xA6" : "");
    }
    if (first.name.len && (g.site || !first.words.len)) { // (where a site is written, the chat looks for)
        n += format(g.note + n, sizeof(g.note) - n, "<%s", first.name);
        if (first.classes.len) n += format(g.note + n, sizeof(g.note) - n, " class=\"%s\"", first.classes);
        n += format(g.note + n, sizeof(g.note) - n, "> ");
    }
}

// A link was followed. Its file opens as any other, in a tab; an address, in the browser of the user.
bool leaves(void*, const web::Leaving& to) {
    Scratch scratch;
    web::FilePlace place;
    char inside[600];
    if (g.site && !to.new_window && site_here(to.address, inside, sizeof(inside))) return true; // in a site one goes around
    if (!to.by_user) return false;
    if (!web::address_file(scratch.arena, to.address, &place)) {
        format(g.link, sizeof(g.link), "%s", to.address);
    } else if (!path_inside(g.repository, place.path, inside, sizeof(inside))) {
        format(g.link, sizeof(g.link), "/..");
    } else {
        usize n = format(g.link, sizeof(g.link), "/");
        for (const char* c = inside; *c && n + 4 < sizeof(g.link); ++c) {
            if (*c == '%' || *c == '#' || *c == '?') n += format(g.link + n, sizeof(g.link) - n, "%%%02X", static_cast<u32>(*c));
            else g.link[n++] = *c;
        }
        g.link[n] = 0;
        if (place.heading.len) format(g.link + n, sizeof(g.link) - n, "#%s", place.heading);
    }
    app::request_frame();
    return false;
}

void close_view() {
    web::view_destroy(g.view);
    g.view = nullptr;
    g.file[0] = 0;
}

void begins() { // it is read, or it is read again: what was being done in it is over
    g.told = g.pointing_told = g.point_there = g.editing = g.edit = false;
}

const char* where_is(const Sheet& sheet) { return is_site(sheet) ? sheet.path : sheet.text.path; }

void go(const Sheet& sheet, const char* repository) {
    g.site = is_site(sheet);
    g.went[0] = 0;
    g.natural = 0;
    g.pointing = false;
    g.mine = 0;
    begins();
    g.looked[0] = 0;
    Scratch scratch;
    format(g.repository, sizeof(g.repository), "%s", repository);
    format(g.file, sizeof(g.file), "%s", where_is(sheet));
    format(g.page, sizeof(g.page), "%s", sheet.path);
    g.stamp = sheet.text.stamp;
    g.again = 0;
    g.parts[0] = 0;
    Str address = g.site ? Str(g.file) : web::file_address(scratch.arena, g.file);
    if (sheet.page_heading[0]) address = push_strf(scratch.arena, "%.*s#%s", static_cast<int>(address.len), address.ptr, sheet.page_heading);
    if (g.view) return web::view_go(g.view, address.ptr);
    web::ViewDesc desc;
    desc.address = address.ptr;
    desc.data_folder = g.data[0] ? g.data : nullptr;
    desc.dark = true;
    desc.leave = leaves;
    desc.message = heard;
    desc.changed = [](void*) { app::request_frame(); };
    g.view = web::view_create(app::window(), desc);
}

bool has(Str text, Str word) { // in any case; the word is in lower case
    for (usize i = 0; i + word.len <= text.len; ++i) {
        usize same = 0;
        while (same < word.len && low(text.ptr[i + same]) == word.ptr[same]) ++same;
        if (same == word.len) return true;
    }
    return false;
}

} // namespace

void html_invent(const char* picture) { g.invented = picture; }
void html_init(const char* data_folder) { format(g.data, sizeof(g.data), "%s", data_folder); }

bool html_is(Str path) {
    constexpr const char* k_ends[] = {".html", ".htm", ".xhtml"};
    for (const Str end : k_ends)
        if (path.len > end.len && has(Str(path.ptr + path.len - end.len, end.len), end)) return true;
    return false;
}

bool html_whole(const edit::Document& d) {
    Scratch scratch;
    const Str start = edit::buffer_range(d.buffer, 0, min_of(static_cast<u32>(edit::buffer_len(d.buffer)), 16u << 10), scratch.arena);
    if (!has(start, "<html") && !has(start, "<!doctype html")) return false;
    return !has(start, "<app-root") && !has(start, "src=\"/src/");
}

HtmlSignal html_show(Sheet* sheet, const char* repository, ui::Color color, bool take_focus) {
    HtmlSignal out;
    const u64 id = g.id = ui::make_id("html");
    ui::Style page;
    page.w = page.h = ui::grow();
    page.bg = ui::theme().well;
    page.main = page.cross = ui::Align::Center;
    g.declared = true;
    g.last = ui::now();
    if (app::capturing()) { // the browser draws only in a window that is there: for a picture of an invented state, what it drew once
        static const app::PictureId once = app::picture_load(g.invented);
        const app::Picture drawn = sheet->invented ? app::picture(once) : app::Picture{};
        const f32 w = gfx::rect_w(ui::last_rect(id));
        page.clip = true;
        ui::begin(page, id, "html");
        ui::Style all; // as long as it is: the rest is under the edge
        all.floating = true;
        ui::begin(all);
        if (drawn.ready) ui::image(drawn.texture, w, w * static_cast<f32>(drawn.height) / static_cast<f32>(drawn.width));
        ui::end();
        ui::end();
        return out;
    }
    if (g.view && !g.site && web::view_state(g.view) == web::State::Failed && g.told) { // it died, or the file is not there: again when it changes
        if (!(g.stamp == sheet->text.stamp)) close_view();
    }
    if (!g.view || !str_eq(g.file, where_is(*sheet)) || sheet->page_heading[0]) {
        g.tries = 0;
        go(*sheet, repository);
    } else if (!g.site && !(g.stamp == sheet->text.stamp)) { // written here, or by somebody else
        g.stamp = sheet->text.stamp;
        if (g.mine != sheet->text.buffer.revision + 1) g.again = ui::now();
    }
    sheet->page_heading[0] = 0;
    const web::State state = web::view_state(g.view);
    if (state == web::State::Ready) g.tries = 0;
    if (g.loads != web::view_loads(g.view)) {
        g.loads = web::view_loads(g.view);
        begins();
    }
    if (g.site && state == web::State::Ready) { // one goes around in it: the tab goes too
        Scratch scratch;
        const Str now = web::view_address(g.view, scratch.arena);
        if (now.len && now.len < sizeof(g.went) && str_eq(site_origin(now), site_origin(g.file)) && !str_eq(now, g.file)) {
            format(g.went, sizeof(g.went), "%s", now);
            app::request_frame(); // html_hear has already been
        }
    }
    if (state == web::State::Ready && !g.told) {
        const Read* before = read_of(key(), false);
        char script[sizeof(k_hands) + sizeof(k_script) + 120], rgb[40];
        format(rgb, sizeof(rgb), "%u,%u,%u", static_cast<u32>(color.r), static_cast<u32>(color.g), static_cast<u32>(color.b));
        const usize n = format(script, sizeof(script), k_hands, rgb);
        format(script + n, sizeof(script) - n, k_script, before ? before->at : 0.0);
        g.told = web::view_run(g.view, script, parts_are);
    }
    if (g.pointing && ui::key_struck(Key::Escape)) g.pointing = false;
    if (g.told && state == web::State::Ready) {
        if (g.pointing != g.pointing_told && web::view_run(g.view, g.pointing ? "__orbit2.point(true)" : "__orbit2.point(false)")) g.pointing_told = g.pointing;
        if (g.point_there) web::view_run(g.view, "__orbit2.menu()");
        if (g.edit && web::view_run(g.view, "__orbit2.edit()")) g.edit = false;
    }
    if (g.again > 0 && state != web::State::Starting && !g.editing && !(g.site && state == web::State::Failed)) {
        if (const f64 left = g.again - ui::now(); left > 0) {
            ui::request_frame_in(static_cast<f32>(left));
        } else {
            g.again = 0;
            begins();
            g.looked[0] = 0;
            web::view_reload(g.view);
        }
    }
    if (g.site && (state == web::State::Failed || g.tries)) { // its server is not there yet, or is starting again
        constexpr f32 k_wait = 1.5f;
        constexpr u32 k_most_tries = 200;
        page.gap = 14;
        ui::begin(page, id, "html");
        ui::TextStyle words;
        words.color = ui::theme().text_muted;
        ui::textf(words, "%s non risponde", site_name(g.file));
        const bool now = ui::button(ui::Icon::Refresh, "Riprova");
        ui::end();
        web::view_hide(g.view);
        if (state != web::State::Failed) return out;
        if (g.again <= 0) g.again = ui::now() + static_cast<f64>(k_wait);
        if (now || (g.again <= ui::now() && g.tries < k_most_tries)) {
            const u32 tries = now ? 1 : g.tries + 1;
            go(*sheet, repository);
            g.tries = tries;
        } else if (g.tries < k_most_tries) {
            ui::request_frame_in(static_cast<f32>(g.again - ui::now()));
        }
        return out;
    }
    if (state == web::State::Failed) {
        page.gap = 14;
        ui::begin(page, id, "html");
        ui::TextStyle words;
        words.color = ui::theme().text_muted;
        ui::text("La pagina non si apre", words);
        ui::text(web::view_error(g.view), ui::status_style());
        ui::end();
        web::view_hide(g.view);
        g.told = true;
        return out;
    }
    ui::interact(id);
    web::view_box(g.view, page, id);
    g.px = gfx::rect_w(ui::last_rect(id));
    fit();
    if (take_focus) web::view_focus(g.view);
    out.focused = web::view_has_keyboard(g.view);
    if (g.link[0]) {
        out.link = ui::frame_str(g.link);
        g.link[0] = 0;
    }
    if (g.note[0]) {
        out.note = ui::frame_str(g.note);
        g.note[0] = 0;
    }
    return out;
}

bool html_pointing() { return g.pointing; }
void html_point(bool on) {
    g.pointing = on;
    if (on && g.view) web::view_focus(g.view); // Esc is said there
    app::request_frame();
}
void html_point_there() {
    g.point_there = true;
    app::request_frame();
}

void html_hear(Sheets* s) {
    if (g.went[0] && str_eq(s->repository, g.repository)) { // the tab is where one has gone in it, also the next time
        for (u32 i = 1; i < s->count; ++i) {
            Sheet* sheet = s->items[i];
            if (!is_site(*sheet) || !str_eq(sheet->path, g.file)) continue;
            format(sheet->path, sizeof(sheet->path), "%s", g.went);
            format(g.file, sizeof(g.file), "%s", g.went);
            format(g.page, sizeof(g.page), "%s", g.went);
            s->changed = true;
        }
        g.went[0] = 0;
    }
    if (!g.heard[0]) return;
    Scratch scratch;
    const Str json = push_str_copy(scratch.arena, g.heard);
    g.heard[0] = 0;
    web::FilePlace file;
    char inside[600];
    if (g.site && str_eq(s->repository, g.repository)) {
        Str elements;
        if (!json_member(json, "pick", &elements)) return;
        for (u32 i = 1; i < s->count; ++i)
            if (is_site(*s->items[i]) && s->items[i]->there && str_eq(s->items[i]->path, g.file)) return note_of(s->items[i], elements);
        return;
    }
    if (!str_eq(s->repository, g.repository) || !web::address_file(scratch.arena, json_string(json, "page", scratch.arena), &file) ||
        !path_inside(g.repository, file.path, inside, sizeof(inside)))
        return;
    Sheet* sheet = nullptr;
    for (u32 i = 1; i < s->count; ++i)
        if (str_eq(s->items[i]->path, inside) && html_is(inside)) sheet = s->items[i];
    if (!sheet || !sheet->there || sheet->text.loading || sheet->text.state != edit::DocState::Ready) return;
    edit::Document* d = &sheet->text;
    Str elements;
    if (json_member(json, "pick", &elements)) return note_of(sheet, elements);
    if (json_member(json, "step", &elements)) { // Ctrl Z, after a text that was changed there
        edit::Caret caret = d->caret;
        if (g.mine != d->buffer.revision + 1 || !(json_number(json, "step") < 0 ? edit::buffer_undo(&d->buffer, &caret) : edit::buffer_redo(&d->buffer, &caret))) return;
        d->caret = caret;
        sheet_rewritten(s, sheet);
        g.mine = d->buffer.revision + 1;
        g.again = ui::now() + k_settled; // here the page does not have it yet
        return;
    }
    const bool write = json_member(json, "write", &elements);
    if (!write && !json_member(json, "may", &elements)) return;
    Str element;
    HtmlPlace place;
    HtmlChange change;
    const Str was = json_string(json, "was", scratch.arena), now = write ? json_string(json, "now", scratch.arena) : was;
    HtmlElement e;
    if (json_next(&elements, &element)) e = element_of(element, scratch.arena);
    const bool code = str_eq(e.name, "script") || str_eq(e.name, "style");
    const bool can = !code && html_place(edit::buffer_text(&d->buffer), e, &place) &&
                     html_change(edit::buffer_text(&d->buffer), place, static_cast<u32>(clamp(json_number(json, "nth"), 0.0, 1e6)), was, now, scratch.arena, &change);
    if (!can) {
        ui::toast("Questo testo lo scrive uno script: nel file non c'\xC3\xA8", ui::TagKind::Neutral);
        if (write) g.again = ui::now(); // it is seen as it is
        return;
    }
    if (!write) {
        g.edit = true;
        app::request_frame();
        return;
    }
    const u32 end = change.from + static_cast<u32>(change.with.len);
    edit::buffer_edit(&d->buffer, change.from, change.to, change.with, edit::EditKind::Other, d->caret, edit::Caret{end, end});
    d->caret = edit::Caret{end, end};
    d->reveal = true;
    g.mine = d->buffer.revision + 1;
    sheet_rewritten(s, sheet);
}

web::Pointed html_pointed() { return web::view_pointed(g.view); }
void html_again() {
    if (!g.view) return;
    g.again = ui::now();
    app::request_frame();
}
void html_back() { web::view_run(g.view, "history.back()"); }
void html_select_all() { web::view_run(g.view, "getSelection().selectAllChildren(document.body)"); }

void html_find(Str words, bool match_case) {
    if (!g.view || web::view_state(g.view) != web::State::Ready || (str_eq(words, g.looked) && match_case == g.looked_case)) return;
    format(g.looked, sizeof(g.looked), "%s", words);
    g.looked_case = match_case;
    web::view_find(g.view, words, match_case);
}
void html_find_step(i32 by) { web::view_find_step(g.view, by); }
web::Found html_found() { return web::view_found(g.view); }

void html_told(const char* repository, const FilesTold& told) {
    if (!g.view || g.site || !str_eq(repository, g.repository)) return; // (a site says by itself that it has changed)
    bool changed = told.lost;
    for (u32 i = 0; i < told.count && !changed; ++i) changed = is_part(told.paths[i]);
    if (changed) g.again = ui::now() + k_settled;
}

void html_frame_end() {
    if (!g.view) return;
    if (!g.declared) {
        web::view_hide(g.view);
        const f64 left = g.last + k_kept - ui::now();
        if (left <= 0) close_view();
        else ui::request_frame_in(static_cast<f32>(left) + 0.01f);
    }
    g.declared = false;
}

void html_close() {
    web::view_destroy(g.view, 1.0); // the program ends: the browser is given the time to do it too
    g.view = nullptr;
}

} // namespace orbit
