#pragma once
// The signs of a history: the color of each branch, who made a commit, the name of a branch as a plate. The same in the list
// of the commits, on the map and in the explorer.

#include "graph.h"
#include "signs.h"

namespace orbit {

// `repo`: which color the repository has, that is the one of the line one is on; `which`: GraphLine::color.
ui::Color branch_color(u32 repo, u32 which);

struct Who { // that made a commit
    bool claude = false;
    char initials[12] = "";
};
Who who_made(const GraphCommit& c);

// Inside a canvas, in physical pixels: around x, y. Full: the server has it; else only its edge.
void paint_who(gfx::DrawList* list, f32 x, f32 y, f32 radius, const Who& who, ui::Color color, ui::Color ground, bool full);
void who_sign(const GraphCommit& c, ui::Color color, bool full); // and among other things

void branch_plate(Str name, ui::Color color, bool server, f32 faint = 1); // `server`: it is there too, at this same commit
void tag_plate(Str name, f32 faint = 1);
void cloud_sign(ui::Color color, f32 size = 13);
void map_sign(ui::Color color); // of the map of the branches
void fold_sign(ui::Color color, f32 open); // an angle: to the right, and at 1 downwards
void change_bar(u32 added, u32 removed, f32 faint = 1); // how much was changed, at a glance: 46 pixels at most

} // namespace orbit
