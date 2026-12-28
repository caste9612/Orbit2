#pragma once
// The commits of a repository as a drawing: which line each is on, which of them came in with a merge and are one row until
// somebody opens it, what is already on the server, and where everything stands, row by row. Plain computations on the lines
// git writes; nothing here runs git, and nothing here draws.

#include "celere/core/arena.h"

namespace orbit {
using namespace celere;

constexpr u32 k_nowhere = ~0u;
constexpr u32 k_most_commits = 4000;  // commits that are asked for
constexpr u32 k_line_colors = 4;   // the first one is of the line one is on
constexpr u32 k_most_lanes = 9;    // that have a place of their own: past them they share the last

enum class RefKind : u8 { Local, Remote, Tag };
struct GraphRef {
    Str name;           // "main", "v0.7.0"; of one on the server without the name of the server
    RefKind kind = RefKind::Local;
    bool here = false;   // the branch one is on
    bool server = false; // it is on the server too, at this same commit; of a Remote always
};

struct GraphCommit {
    Str hash, subject, author, email;
    i64 when = 0;
    Str* parent_hashes = nullptr;
    u32* parents = nullptr; // where they are among these; k_nowhere: further back than what was asked for
    u32 parent_count = 0;
    GraphRef* refs = nullptr;
    u32 ref_count = 0;
    bool claude = false;   // it was made with Claude: it signs what it does
    bool sent = false;     // the server has it
    u32 line = 0;          // which of Graph::lines
    u32 inside = k_nowhere; // the merge it came with, if there is no other way to it: it is one row with that one
    u32 holds = 0;         // of a merge: how many are inside it, and inside those
    u32 files = 0, added = 0, removed = 0; // of a merge: of those inside it
    bool counted = false;
};

struct GraphLine { // from its last commit back to where it left another
    Str name;               // of its branch; empty: nobody has said it
    u32 tip = 0, first = 0; // commits: the last made and the first
    u32 count = 0;
    u32 from = k_nowhere;   // the commit it left; k_nowhere: none that is known
    u32 into = k_nowhere;   // the merge that brought it back
    u32 color = 0;          // which of k_line_colors
    bool alive = false;     // a branch of somebody is at its end
};

struct Graph {
    GraphCommit* commits = nullptr; // the last made first; a commit is always before its parents
    u32 count = 0, room = 0;
    GraphLine* lines = nullptr;     // the first is the one that is being worked on
    u32 line_count = 0;
    bool server = false;            // there is one: else to tell what was sent means nothing
    u32 counting = 0;               // the commit whose lines are being told: graph_size_line
};

// The arguments that make git write what is read here, before the names of where to begin from.
constexpr const char* k_graph = "log --date-order --decorate=full --max-count=4000 "
                                "--pretty=tformat:%x01%H%x09%P%x09%ct%x09%ae%x09%an%x09%D%x09%(trailers:key=Co-Authored-By,valueonly,separator=%x2C)%x09%s";
constexpr const char* k_graph_sizes = "log --date-order --max-count=4000 --ignore-cr-at-eol --shortstat --pretty=tformat:%x01%H";

void graph_line(Graph* g, Arena* arena, Str line);
void graph_end(Graph* g, Arena* arena);  // there are no others
void graph_size_line(Graph* g, Str line); // after graph_end, of the other command
void graph_sizes_end(Graph* g);           // those of a merge are those of what is inside it: also again, when more is known
u32 graph_carry(const Graph& before, Graph* g, Arena* scratch); // what was told of a commit is still true. How many are left to ask of
u32 graph_find(const Graph& g, Str hash); // or its first letters; k_nowhere

// The name of the branch in what git calls a merge: "Merge branch 'x'", "Merge pull request #3 from you/x". Empty: it is not said.
Str merged_name(Str subject);

// ---- the rows --------------------------------------------------------------------------------------------------

struct GraphWork { // of a chat, not committed yet
    u32 chat = 0;
    u32 files = 0, added = 0, removed = 0;
};

enum class RowKind : u8 { Commit, Work, Day };
struct GraphRow {
    RowKind kind = RowKind::Commit;
    u32 at = 0;      // the commit, or which of the works
    i32 date = 0;    // of a day
    u32 lane = 0;
    f32 top = 0;     // logical pixels from the beginning
};

struct GraphEdge { // from a commit to one it comes from: across to its lane, down, and across to the end
    u32 from = 0, to = 0; // rows; `to` k_nowhere: it goes on past the last
    u32 lane = 0;
    u32 line = 0;         // whose color it has
    bool work = false;    // from what is not committed yet: dashed
};

struct GraphRows {
    GraphRow* rows = nullptr;
    u32 count = 0;
    GraphEdge* edges = nullptr; // in the order of `from`
    u32 edge_count = 0;
    u32 lanes = 0;  // how many there are at most, side by side
    f32 height = 0;
};

constexpr f32 k_graph_row = 34, k_graph_day = 26;

struct GraphView {
    const GraphWork* works = nullptr;
    u32 work_count = 0;
    const u32* open = nullptr; // merges whose commits are seen
    u32 open_count = 0;
    i32 (*date_of)(i64 when) = nullptr;
};
void graph_rows(const Graph& g, const GraphView& view, Arena* arena, GraphRows* out);
bool graph_seen(const Graph& g, const GraphView& view, u32 commit); // it has a row of its own

// ---- how much, day by day --------------------------------------------------------------------------------------

struct DayPace {
    i32 date = 0;
    u32 commits = 0, added = 0, removed = 0;
};
// `days` have their dates already: what was done on each, on the line one is on and on the others.
void graph_pace(const Graph& g, i32 (*date_of)(i64 when), DayPace* days, u32 count);

// ---- the map of the branches -----------------------------------------------------------------------------------

struct MapLine {
    u32 line = 0;
    i32 level = 0;        // 0: the one in the middle; above it below zero
    f32 leaves = 0, back = 0; // where it goes away from the other and where it is back: `back` 0: it is not
    f32 first = 0, last = 0;  // its own commits
};
struct MapDay {
    i32 date = 0;
    f32 from = 0, to = 0;
};
struct GraphMap {
    f32* x = nullptr;     // of each commit; below 0: it is not on the map
    MapLine* lines = nullptr;
    u32 line_count = 0;
    MapDay* days = nullptr;
    u32 day_count = 0;
    i32 above = 0, below = 0; // levels
    f32 width = 0;            // logical pixels
};
constexpr f32 k_map_step = 46, k_map_edge = 34;
// From left to right in time: as far back as the `most` commits made last.
void graph_map(const Graph& g, u32 most, i32 (*date_of)(i64 when), Arena* arena, GraphMap* out);

} // namespace orbit
