#pragma once
// What talk.cpp and story.cpp do to a line of a conversation, and to the words in it.

#include "celere/core/base.h"

#include <cstring>

namespace orbit {
using namespace celere;

inline bool contains(Str text, Str what) {
    if (what.len > text.len) return false;
    const char* at = text.ptr;
    const char* const last = text.ptr + (text.len - what.len);
    while (at <= last) {
        at = static_cast<const char*>(std::memchr(at, what.ptr[0], static_cast<usize>(last - at) + 1));
        if (!at) return false;
        if (std::memcmp(at, what.ptr, what.len) == 0) return true;
        ++at;
    }
    return false;
}

inline bool begins(Str text, Str with) { return text.len >= with.len && std::memcmp(text.ptr, with.ptr, with.len) == 0; }
inline bool blank(char c) { return static_cast<u8>(c) <= ' '; }
inline Str trimmed(Str text) {
    while (text.len && blank(text.ptr[text.len - 1])) --text.len;
    while (text.len && blank(text.ptr[0])) text = Str(text.ptr + 1, text.len - 1);
    return text;
}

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
        const usize wide = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (length + wide + (space ? 1 : 0) >= capacity || i + wide > text.len) break;
        if (space) out[length++] = ' ';
        space = false;
        for (usize b = 0; b < wide; ++b) out[length++] = text.ptr[i + b];
        i += wide - 1;
    }
    out[length] = 0;
}

} // namespace orbit
