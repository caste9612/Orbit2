// The starting point of an application built on Celere.
//
// What identifies the application (name, title, version, icon, source files) is in app.cmake;
// this file declares its interface. examples/banco is a complete application to learn from:
// panels, parameters, a chart, heavy work in the background.

#include "celere/celere.h"

using namespace celere;

namespace {

// Everything the interface shows lives in the application, not in the widgets.
struct State {
    bool ready = true;
};
State g_state;

void top_bar() {
    const ui::Theme& t = ui::theme();
    ui::Style bar;
    bar.dir = ui::Dir::Row;
    bar.w = ui::grow();
    bar.h = ui::px(32);
    bar.pad = ui::Edges{10, 0, 10, 0};
    bar.gap = 10;
    bar.cross = ui::Align::Center;
    bar.bg = t.surface;
    ui::begin(bar, 0, "top_bar");
    ui::mark(14, t.accent);
    ui::TextStyle title;
    title.font = t.font_medium;
    ui::text(CELERE_APP_TITLE, title);
    ui::end();
    ui::separator();
}

void status_bar(const State& state) {
    ui::begin_status_bar();
    if (state.ready) {
        ui::status_dot(ui::TagKind::Ok);
        ui::text("Pronto", ui::status_style());
    }
    ui::spacer();
    ui::text("versione " CELERE_APP_VERSION, ui::status_style());
    ui::end_status_bar();
}

// Once, when the window and the renderer exist.
void init(void*) {
    // F12 shows how long the frames take and how much memory is in use, on top of the interface.
    // Without this line the overlay is not in the executable either.
    app::diagnostics_enable();
}

// Called only when a frame is needed: declare the whole interface from the state.
void frame(void*) {
    ui::Style root;
    root.w = ui::grow();
    root.h = ui::grow();
    ui::begin(root, 0, "root");
    top_bar();
    ui::empty_state("La tua applicazione comincia in main.cpp");
    status_bar(g_state);
    ui::end();
}

} // namespace

int main() {
    AppDesc desc;
    desc.title = CELERE_APP_TITLE;
    desc.width = 960;
    desc.height = 600;
    desc.min_width = 480;
    desc.min_height = 320;
    desc.init = init;
    desc.frame = frame;
    return run(desc);
}
