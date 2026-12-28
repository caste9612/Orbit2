#pragma once
#include "celere/core/base.h"

namespace orbit {
using namespace celere;

// Where a link written in the file `of` leads, inside the repository: "../docs/uso.md#avvio" in "src/note.md" is "docs/uso.md" and
// "avvio". `line`, from 0: "main.cpp#L12" is 11; -1: it does not say. False: it is not a file, or it is out of the repository.
struct LinkPath {
    char path[520] = ""; // empty: the repository itself
    char heading[200] = "";
    i32 line = -1;
};
bool link_path(Str of, Str link, LinkPath* out);

} // namespace orbit
