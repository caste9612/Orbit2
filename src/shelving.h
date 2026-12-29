#pragma once
// The shelf of a repository as it is kept on the disk (shelf.h says what it is). If the Orbit of before has left one in the
// repository, .orbit/shelf.json, it is that one, and the two of them see the same; else it is among the things of this program,
// and the repository knows nothing of it. Jobs read it and write it. For the interface thread.

#include "celere/celere.h"
#include "shelf.h"

namespace orbit {

struct FilesTold;
struct Shelving;

// `kept_in`: the folder of the program, with its slash; empty: what is not in the repository is not kept.
Shelving* shelving_open(const char* repository, const char* kept_in);
void shelving_close(Shelving* s);
void shelving_update(Shelving* s, const FilesTold& told); // every frame
const ShelfRules& shelving_rules(const Shelving* s);
u32 shelving_turned(const Shelving* s); // another number when they are others
bool shelving_ready(const Shelving* s); // it has been read
void shelving_change(Shelving* s, const ShelfChange& change); // seen at once, and written
void shelving_invent(Shelving* s, Str text);                  // for a picture: nothing is read, and nothing is written

} // namespace orbit
