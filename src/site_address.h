#pragma once
#include "celere/core/base.h"

namespace orbit {
using namespace celere;

// The address of a site, and whether it is of this computer: one that is being made, which is seen beside the chats. The others
// are for the browser of the user.
bool site_is(Str address);                               // "http://..." or "https://...", and not a file
bool site_here(Str address, char* out, usize capacity);  // of this computer: written as one goes there ("http://0.0.0.0:8000" is where it listens)
Str site_origin(Str address);                            // "http://localhost:4200": up to where a page of it is named
Str site_name(Str address);                              // "localhost:4200"

} // namespace orbit
