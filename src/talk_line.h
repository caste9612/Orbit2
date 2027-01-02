#pragma once
// What talk.cpp and story.cpp do to a line of a conversation, and to the words in it.

#include "celere/core/json.h"
#include "celere/core/text.h"
#include "celere/core/utf8.h"

#include <cstring>

namespace orbit {
using namespace celere;

inline bool blank(char c) { return static_cast<u8>(c) <= ' '; }

// "No response requested.": Claude Code puts it there by itself, when it takes up a conversation that was cut in the middle of a turn.
inline bool not_by_claude(Str line, Str message) { return json_is(message, "model", "<synthetic>") && !json_bool(line, "isApiErrorMessage"); }

// Of a link of Markdown that begins there, "[words](where)", how long its words are; 0: it is not one.
inline usize link_words(Str text, usize at) {
    for (usize i = at + 1; i + 1 < text.len && text.ptr[i] != '\n' && text.ptr[i] != '['; ++i) {
        if (text.ptr[i] != ']') continue;
        if (text.ptr[i + 1] != '(' || i == at + 1) return 0;
        for (usize end = i + 2; end < text.len && !blank(text.ptr[end]); ++end)
            if (text.ptr[end] == ')') return i - at - 1;
        return 0;
    }
    return 0;
}

// On one line, with one space where there were more, and never cut in the middle of a letter. `plain`: without the signs of
// Markdown that say how a word looks, or where it leads.
inline void one_line(Str text, char* out, usize capacity, bool plain = false) {
    usize length = 0, leads_to = 0;
    bool space = false;
    for (usize i = 0; i < text.len; ++i) {
        const u8 c = static_cast<u8>(text.ptr[i]);
        if (c <= ' ') {
            space = length != 0;
            continue;
        }
        if (plain && (c == '`' || (c == '*' && i + 1 < text.len && text.ptr[i + 1] == '*'))) {
            i += c == '*' ? 1 : 0;
            continue;
        }
        if (plain && c == '*') { // of a single word: before its first letter or after its last, not between two of them
            const bool before = i == 0 || blank(text.ptr[i - 1]) || text.ptr[i - 1] == '(', after = i + 1 == text.len || blank(text.ptr[i + 1]);
            const bool ends = !before && (after || std::strchr(".,;:!?)", text.ptr[i + 1]) != nullptr);
            if ((before && !after && text.ptr[i + 1] != '.') || ends) continue;
        }
        if (plain && c == '[' && !leads_to) {
            if (const usize words = link_words(text, i)) {
                leads_to = i + words + 1;
                continue;
            }
        }
        if (leads_to && i == leads_to) { // where it leads is not said
            while (text.ptr[i] != ')') ++i;
            leads_to = 0;
            continue;
        }
        const usize wide = utf8_bytes(text.ptr[i]);
        if (length + wide + (space ? 1 : 0) >= capacity || i + wide > text.len) break;
        if (space) out[length++] = ' ';
        space = false;
        for (usize b = 0; b < wide; ++b) out[length++] = text.ptr[i + b];
        i += wide - 1;
    }
    out[length] = 0;
}

} // namespace orbit
