#include "away.h"

#include "home.h"
#include "signs.h"

#include "celere/platform/os_system.h"

#include <cmath>
#include <cstdlib>

namespace orbit {
namespace {

constexpr i32 k_first_width = 620, k_first_height = 560; // logical pixels
constexpr u32 k_nobody = ~0u;

struct Window {
    u32 chat = k_nobody; // its place in Model::chats
    bool row = false;
    app::WindowId id = app::k_no_window;
    bool closed = false; // by who uses it
    char title[200] = "";
    // Of a row: it is moved by taking it anywhere, in pixels of the screens.
    i32 x = 0, y = 0;
    i32 took_x = 0, took_y = 0, from_x = 0, from_y = 0;
    bool moved = false, shown = false;
};
struct Windows {
    Window all[k_most_away];
    Model* m = nullptr;
    void (*page)(u32 repo, u32 place, f32 width, f32 height) = nullptr;
    u32 to_front = k_nobody;
};
Windows g;

bool find(u32 chat, u32* repo, u32* place) {
    for (u32 r = 0; r < g.m->count; ++r)
        for (u32 c = 0; c < g.m->repos[r].count; ++c)
            if (g.m->repos[r].chats[c] == chat) {
                *repo = r;
                *place = c;
                return true;
            }
    return false;
}

Window* window_of(u32 chat) {
    for (Window& w : g.all)
        if (w.chat == chat) return &w;
    return nullptr;
}

// The screen a point is on, or the nearest one: a monitor may have been taken away since.
os::Screen screen_at(i32 x, i32 y) {
    os::Screen screens[16];
    const u32 count = min_of(os::screen_list(screens, 16), 16u);
    os::Screen best;
    i64 nearest = -1;
    for (u32 i = 0; i < count; ++i) {
        const os::Screen& s = screens[i];
        const i64 dx = x < s.x ? s.x - x : x >= s.x + s.width ? x - s.x - s.width + 1 : 0, dy = y < s.y ? s.y - y : y >= s.y + s.height ? y - s.y - s.height + 1 : 0;
        if (const i64 far = dx * dx + dy * dy; nearest < 0 || far < nearest) {
            nearest = far;
            best = s;
        }
    }
    return best;
}

// ---- a row --------------------------------------------------------------------------------------------

// It is where the window was, by its corner on the right: the two are one thing, that is reduced and opened again.
void row_place(Window* w, const Away& away) {
    const os::Screen s = screen_at(away.x + away.width - 1, away.y);
    const f32 k = app::capturing() ? ui::scale() : s.scale; // (a picture has its own, whatever screens there are)
    const i32 width = static_cast<i32>(k_away_row_width * k), height = static_cast<i32>(k_away_row_height * k);
    w->x = clamp(away.x + away.width - width, s.work_x, max_of(s.work_x, s.work_x + s.work_width - width));
    w->y = clamp(away.y, s.work_y, max_of(s.work_y, s.work_y + s.work_height - height));
    app::window_place(w->id, w->x, w->y, width, height);
}

void row_moved(Window* w, Away* away) {
    const os::Screen s = screen_at(w->x, w->y);
    away->x = w->x + static_cast<i32>(k_away_row_width * s.scale) - away->width;
    away->y = w->y;
    g.m->changed = true;
}

void row_frame(void* user) {
    Window* const w = static_cast<Window*>(user);
    u32 repo = 0, place = 0;
    if (w->chat == k_nobody || !find(w->chat, &repo, &place)) return;
    const Repo& r = g.m->repos[repo];
    Chat& chat = g.m->chats[w->chat];
    const ui::Theme& t = ui::theme();
    const u64 id = ui::make_id("row");
    const ui::Signal s = ui::interact(id);
    ui::Style row;
    row.dir = ui::Dir::Row;
    row.w = row.h = ui::grow();
    row.cross = ui::Align::Center;
    row.bg = gfx::mix(t.well, t.control, ui::animate(id, 0, s.hovered ? 1.0f : 0.0f, 30.0f));
    row.border = 1;
    row.border_color = chat_waits(chat) ? t.accent : t.border;
    ui::begin(row, id, "away_row");
    const Str name = chat_name(chat), line = chat_line(r, chat);
    char said[700];
    format(said, sizeof(said), "%s, %s: %s", name, r.name, line);
    ui::access_describe(AccessRole::Button, ui::frame_str(said));
    ui::Style edge;
    edge.w = ui::px(3);
    edge.h = ui::grow();
    edge.bg = ui::group_color(r.color);
    ui::box(edge, 0, "edge");
    ui::Style words;
    words.w = ui::grow();
    words.gap = 3;
    words.pad = ui::pad(12, 0);
    words.clip = true;
    ui::begin(words, 0, "words");
    ui::TextStyle strong;
    strong.font = t.font_medium;
    strong.ellipsis = true;
    ui::text(name, strong);
    ui::TextStyle small = ui::status_style();
    small.ellipsis = true;
    small.color_emoji = true;
    ui::text(line.len ? line : Str(r.name), small);
    ui::end();
    const ui::Input& in = ui::input();
    ui::Style state;
    state.dir = ui::Dir::Row;
    state.gap = 6;
    state.cross = ui::Align::Center;
    const bool near = gfx::rect_contains(s.rect, in.mouse_x, in.mouse_y);
    state.pad = ui::Edges{0, 0, near ? 4.0f : 12.0f, 0};
    ui::begin(state, 0, "state");
    if (chat.ended) ui::text(chat.claude ? "finita" : "finito", ui::status_style());
    else if (chat_waits(chat)) waiting_plate(1);
    else if (chat_works(chat)) working_sign(ui::group_color(r.color));
    const bool back = near && ui::icon_button(ui::Icon::Dock, "dock");
    if (near) ui::tooltip("Riportala nella finestra di Orbit");
    ui::end();
    ui::end();
    if (back) return chat_come_back(g.m, repo, place);

    i32 x = 0, y = 0;
    const bool known = (s.pressed || s.held) && os::pointer_position(&x, &y);
    if (s.pressed && known) {
        w->took_x = x;
        w->took_y = y;
        w->from_x = w->x;
        w->from_y = w->y;
        w->moved = false;
    }
    if (s.held && known) {
        w->moved = w->moved || std::abs(x - w->took_x) + std::abs(y - w->took_y) > 6 * ui::scale();
        if (w->moved && (w->x != w->from_x + x - w->took_x || w->y != w->from_y + y - w->took_y)) {
            w->x = w->from_x + x - w->took_x;
            w->y = w->from_y + y - w->took_y;
            app::window_place(w->id, w->x, w->y, static_cast<i32>(k_away_row_width * ui::scale()), static_cast<i32>(k_away_row_height * ui::scale()));
        }
        ui::request_frame_in(0.01f); // it goes with the pointer, that for it stands still
    }
    if (s.clicked && !w->moved) {
        chat.away.row = false;
        g.to_front = w->chat;
        g.m->changed = true;
        app::request_frame();
    } else if (w->moved && !s.held) {
        w->moved = false;
        row_moved(w, &chat.away);
    }
}

// ---- a window -------------------------------------------------------------------------------------------

void whole_frame(void* user) {
    Window* const w = static_cast<Window*>(user);
    u32 repo = 0, place = 0;
    if (w->chat == k_nobody || !find(w->chat, &repo, &place)) return;
    Away& away = g.m->chats[w->chat].away;
    if (const os::WindowPlacement now = app::window_placement(w->id); now.width > 0 && (now.x != away.x || now.y != away.y || now.width != away.width || now.height != away.height)) {
        away.x = now.x;
        away.y = now.y;
        away.width = now.width;
        away.height = now.height;
        g.m->changed = true;
    }
    i32 width = 0, height = 0;
    if (os::Window* const its = app::window(w->id)) os::window_size(its, &width, &height);
    if (width <= 0) width = static_cast<i32>(k_first_width * ui::scale()), height = static_cast<i32>(k_first_height * ui::scale()); // in a photograph
    g.page(repo, place, static_cast<f32>(width) / ui::scale(), static_cast<f32>(height) / ui::scale());
}

// What Windows calls it, in its bar and in the list of windows. True: it has changed.
bool titled(Window* w, u32 repo) {
    char title[sizeof(w->title)];
    const Chat& c = g.m->chats[w->chat];
    format(title, sizeof(title), "%s%s - %s", chat_name(c), chat_waits(c) ? " ti aspetta" : "", g.m->repos[repo].name);
    if (str_eq(title, w->title)) return false;
    format(w->title, sizeof(w->title), "%s", title);
    return true;
}

void open(Window* w, u32 chat, u32 repo) {
    const Chat& c = g.m->chats[chat];
    *w = {};
    w->chat = chat;
    w->row = c.away.row;
    titled(w, repo);
    app::WindowDesc desc;
    desc.title = w->title;
    desc.user = w;
    if (w->row) {
        desc.panel = true;
        desc.width = static_cast<i32>(k_away_row_width);
        desc.height = static_cast<i32>(k_away_row_height);
        desc.frame = row_frame;
    } else {
        desc.width = k_first_width;
        desc.height = k_first_height;
        desc.min_width = 360;
        desc.min_height = 220;
        desc.own_title_bar = true;
        desc.accept_files = true;
        desc.on_top = c.away.above;
        if (c.away.width > 0) desc.placement = {.x = c.away.x, .y = c.away.y, .width = c.away.width, .height = c.away.height};
        desc.frame = whole_frame;
        desc.closed = [](void* user) { static_cast<Window*>(user)->closed = true; };
    }
    w->id = app::window_open(desc);
    if (w->id == app::k_no_window) { // there are none left: it goes back in its place
        *w = {};
        u32 place = 0;
        if (find(chat, &repo, &place)) chat_come_back(g.m, repo, place);
        return;
    }
    if (w->row) {
        row_place(w, c.away);
        app::window_show(w->id, true);
    }
}

} // namespace

void away_front(u32 chat) {
    if (g.m) g.m->chats[chat].away.row = false;
    g.to_front = chat;
    app::request_frame();
}

app::WindowId away_window(u32 chat) {
    for (const Window& w : g.all)
        if (w.chat == chat && !w.row) return w.id;
    return {};
}

bool away_has_keyboard() {
    for (const Window& w : g.all)
        if (w.chat != k_nobody && app::window_has_keyboard(w.id)) return true;
    return false;
}

Over away_over() {
    Over over;
    bool any = false;
    for (const Window& w : g.all) any = any || (w.chat != k_nobody && !w.row);
    if (!any) return over; // (to ask has a cost: a frame at each movement of a window)
    const app::DraggedWindow held = app::dragged_window();
    if (!held.here && !held.dropped) return over;
    for (const Window& w : g.all)
        if (w.chat != k_nobody && w.id == held.window) over = {static_cast<i32>(w.chat), held.x, held.y, held.dropped};
    return over;
}

bool away_opens_at_pointer(Model* m, u32 repo, u32 place) {
    if (!chat_go_away(m, repo, place)) return false;
    Away& away = m->chats[m->repos[repo].chats[place]].away;
    i32 x = 0, y = 0;
    if (!os::pointer_position(&x, &y)) return true;
    const os::Screen s = screen_at(x, y);
    if (away.width <= 0) {
        away.width = static_cast<i32>(k_first_width * s.scale);
        away.height = static_cast<i32>(k_first_height * s.scale);
    }
    away.x = x - away.width / 3; // by its head
    away.y = y - static_cast<i32>(16 * s.scale);
    return true;
}

void away_update(Model* m, void (*page)(u32 repo, u32 place, f32 width, f32 height)) {
    g.m = m;
    g.page = page;
    for (Window& w : g.all) {
        if (w.chat == k_nobody) continue;
        Chat& chat = m->chats[w.chat];
        u32 repo = 0, place = 0;
        const bool there = chat.used && find(w.chat, &repo, &place);
        if (w.closed) { // (the window has gone by itself)
            if (there && chat.away.is && !chat.away.row) chat_come_back(m, repo, place);
            w = {};
        } else if (!there || !chat.away.is || chat.away.row != w.row) {
            app::window_close(w.id);
            w = {};
        } else if (!w.row && titled(&w, repo)) {
            app::set_title(w.title, w.id);
        }
    }
    for (u32 r = 0; r < m->count; ++r)
        for (u32 c = 0; c < m->repos[r].count; ++c) {
            const u32 chat = m->repos[r].chats[c];
            if (!m->chats[chat].away.is || window_of(chat)) continue;
            if (Window* const free = window_of(k_nobody)) open(free, chat, r);
            else chat_come_back(m, r, c); // a repository that is opened again brought more of them than there can be
        }
    if (g.to_front != k_nobody) {
        if (const Window* const w = window_of(g.to_front); w && !w->row) app::window_to_front(w->id);
        g.to_front = k_nobody;
    }
}

} // namespace orbit
