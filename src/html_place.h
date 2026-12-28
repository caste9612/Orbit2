#pragma once
#include "celere/core/base.h"

namespace celere {
struct Arena;
}
namespace orbit {
using namespace celere;

// From an element of a page, as the browser has it, to where it is written in the file; and the words of it, changed there. The
// browser does not say where a thing comes from: it is found again by what it is, and a page made by its scripts has less of it
// in the file than on the screen.
struct HtmlElement {
    Str name;              // "figure"
    Str id, classes;       // as they are written
    u32 nth = 0, of = 1;   // among those of the page with the same name, id and classes, from 0; and how many they are
    Str words;             // what one reads in it, or its beginning, with one space for many
};
struct HtmlPlace {
    u32 at = 0, end = 0; // its tag, from the '<' to what comes after the '>'
    u32 line = 0;        // from 0
    bool sure = false;   // also its words are those
};
bool html_place(Str source, const HtmlElement& element, HtmlPlace* out);

// Of the texts that are the element's own (those of the elements inside it are not), without the empty ones, the `nth` was `was` in
// the page, and is `now`. What is to be written, and in place of what: no more than what is different. False: there it is not
// written so, and nothing is to be touched.
struct HtmlChange {
    u32 from = 0, to = 0;
    Str with;
};
bool html_change(Str source, const HtmlPlace& place, u32 nth, Str was, Str now, Arena* arena, HtmlChange* out);

} // namespace orbit
