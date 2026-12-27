#include "notes.h"

namespace orbit {
namespace {

using namespace edit;

bool is_blank(const Document& d, u32 line) {
    for (u32 i = buffer_line_start(d.buffer, line), end = buffer_line_end(d.buffer, line); i < end; ++i) {
        const char c = buffer_byte(d.buffer, i);
        if (c != ' ' && c != '\t') return false;
    }
    return true;
}

bool in_code(const Document& d, u32 line) { return line_state(d, line) == Line_In_Fence; } // between two lines of ```

bool is_title(const Document& d, u32 line) { // one to six '#', and a space
    if (in_code(d, line)) return false;
    const u32 start = buffer_line_start(d.buffer, line), end = buffer_line_end(d.buffer, line);
    u32 at = start;
    while (at < end && at - start < 7 && buffer_byte(d.buffer, at) == '#') ++at;
    return at > start && at - start < 7 && at < end && buffer_byte(d.buffer, at) == ' ';
}

bool divides(const Document& d, u32 line) { return (is_blank(d, line) && !in_code(d, line)) || is_title(d, line); }

} // namespace

Piece piece_at(Document* d, u32 line) {
    const u32 count = d->buffer.line_count;
    document_states(d, count - 1);
    line = min_of(line, count - 1);
    Piece piece;
    u32 title = line + 1; // one more than its line; 0: there is none above
    while (title && !is_title(*d, title - 1)) --title;
    if (title) {
        piece.from = title - 1;
        piece.body = piece.to = title;
        while (piece.to < count && !is_title(*d, piece.to)) ++piece.to;
        while (piece.to > piece.body && is_blank(*d, piece.to - 1)) --piece.to;
        return piece;
    }
    if (divides(*d, line)) { // just under what has been written: it is still that
        if (!line || divides(*d, line - 1)) return piece;
        --line;
    }
    piece.from = line;
    piece.to = line + 1;
    while (piece.from && !divides(*d, piece.from - 1)) --piece.from;
    while (piece.to < count && !divides(*d, piece.to)) ++piece.to;
    piece.body = piece.from;
    return piece;
}

Str piece_text(const Document& d, const Piece& piece, Arena* arena) {
    u32 from = piece.body, to = piece.to;
    while (from < to && is_blank(d, from)) ++from;
    while (to > from && is_blank(d, to - 1)) --to;
    return from < to ? buffer_range(d.buffer, buffer_line_start(d.buffer, from), buffer_line_end(d.buffer, to - 1), arena) : Str();
}

} // namespace orbit
