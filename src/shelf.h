#pragma once
// The shelf: what stays at the foot of the files, so that the tree has only what one works at. The folders of the repository that
// begin with a dot and what git ignores go there by themselves; the user puts there what else he likes, takes out what he wants
// to see, and gives the groups their names. No window here, and no disk.
//
// It is kept in a text, the one that the Orbit of before writes in a repository, with something more:
//
//     { "shelved": { "esempi": ["Other"] },          a file or a folder, from the repository
//       "byName":  { "bin": ["Build"] },             the folders with that name, wherever they are; * and ? stand for others
//       "files":   { "*.log": ["Build"] },           the files
//       "inTree":  [".github", "*/obj"],             what would go there by itself, and is not to: one, or all those with that name
//       "groups":  { "Config": "Setup" } }           the two that are ready, if they have another name

#include "celere/core/base.h"

namespace celere {
struct Arena;
}

namespace orbit {
using namespace celere;

enum class ShelfKind : u8 { Unknown, Nothing, Folder, File };
struct ShelfRule {
    Str what, group;
    Str raw; // its groups as they are written, as long as nobody changes them: there may be more than one
    bool by_name = false, of_files = false; // `of_files`: of a name
    ShelfKind kind = ShelfKind::Unknown;    // of a path: who has the disk says so
};
struct ShelfRules {
    ShelfRule* rules = nullptr;
    u32 count = 0, room = 0;
    Str* in_tree = nullptr;
    u32 in_tree_count = 0, in_tree_room = 0;
    Str dots = "Config", ignored = "Generated"; // the names of the two groups that are ready
    bool broken = false;                        // the text is not JSON: it is not to be written over
};
// What is in them are pieces of `text`, or of the arena.
void shelf_read(Str text, ShelfRules* out, Arena* arena);
// `before`: the text as it is. What it says that is not known here stays there.
Str shelf_write(const ShelfRules& rules, Str before, Arena* arena);

// What the user does to it.
enum class ShelfAct : u8 {
    Put,     // `what`, a path, goes in `group`; without one: where it would go by itself, or in the group of what is put there by hand
    PutAll,  // `what`, a key: all those with that name
    Back,    // in the tree again
    BackAll, //
    Rename,  // the group `what` is called `group`; if there is one already they become one
    Moved,   // `what`, a path, has another one: `group`
};
struct ShelfChange {
    ShelfAct act = ShelfAct::Put;
    char what[520] = "";
    char group[520] = "";
    bool folder = false, ignored = false; // what it is
};
constexpr const char* k_by_hand = "Other"; // the group of what is dropped there
void shelf_change(ShelfRules* rules, const ShelfChange& change, Arena* arena);

// Where something goes, of itself: a folder that it is in is not looked at. Empty: in the tree.
Str shelf_group(const ShelfRules& rules, Str path, bool folder, bool ignored);
// What those that are alike are called by: the name, of a folder; "*.log", of a file that has an extension.
Str shelf_key(Str path, bool folder, Arena* arena);

struct ShelfThing { // something there is in the repository
    Str path;
    bool folder = false, ignored = false;
};
struct ShelfEntry { // that is on the shelf
    Str path, group, key;
    bool folder = false, ignored = false;
};
struct Shelf {
    ShelfEntry* items = nullptr; // in the order of their paths
    u32 count = 0;
    u32* shown = nullptr; // and as they are shown: a group after the other, and in each those with the same key together
};
// `things` may be there more than once, and be in one another: they are put in order here.
void shelf_fill(Shelf* out, const ShelfRules& rules, ShelfThing* things, u32 count, Arena* arena);
const ShelfEntry* shelf_find(const Shelf& shelf, Str path); // the one it is, or is in; null: it is in the tree

} // namespace orbit
