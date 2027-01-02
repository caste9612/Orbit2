#include "claude_files.h"

#include "celere/core/arena.h"
#include "celere/core/json.h"
#include "celere/core/utf8.h"

namespace orbit {
namespace {

bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool is_blank(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

// From the quote at `at` to the one that ends the text; the end of `json` if there is none.
usize text_end(Str json, usize at) {
    for (++at; at < json.len && json.ptr[at] != '"'; ++at)
        if (json.ptr[at] == '\\') ++at;
    return min_of(at, json.len);
}

} // namespace

bool json_text(Str json, Str name, Str* value) {
    i32 depth = 0;
    for (usize at = 0; at < json.len; ++at) {
        const char c = json.ptr[at];
        if (c == '{' || c == '[') ++depth;
        else if (c == '}' || c == ']') --depth;
        else if (c == '"') {
            const usize end = text_end(json, at);
            if (end >= json.len) return false;
            const Str found(json.ptr + at + 1, end - at - 1);
            at = end;
            if (depth != 1 || !str_eq(found, name)) continue;
            usize next = end + 1;
            while (next < json.len && is_blank(json.ptr[next])) ++next;
            if (next >= json.len || json.ptr[next] != ':') continue; // a value that happens to be that word
            for (++next; next < json.len && is_blank(json.ptr[next]);) ++next;
            if (next >= json.len || json.ptr[next] != '"') return false;
            const usize close = text_end(json, next);
            if (close >= json.len) return false;
            *value = Str(json.ptr + next + 1, close - next - 1);
            return true;
        }
    }
    return false;
}

bool is_session_id(Str text) {
    if (text.len != 36) return false;
    for (usize i = 0; i < text.len; ++i) {
        const char c = text.ptr[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-') return false;
        } else if (!is_digit(c) && !(c >= 'a' && c <= 'f') && !(c >= 'A' && c <= 'F')) {
            return false;
        }
    }
    return true;
}

bool claude_note_read(Str json, ClaudeNote* out) {
    Str session, status;
    if (!json_text(json, "sessionId", &session) || !is_session_id(session)) return false;
    *out = ClaudeNote{};
    format(out->session, sizeof(out->session), "%s", session);
    out->started = static_cast<i64>(json_number(json, "startedAt") / 1000);
    if (Str folder; json_text(json, "cwd", &folder)) {
        Scratch scratch;
        folder = json_unescaped(folder, scratch.arena);
        if (folder.len < sizeof(out->folder)) format(out->folder, sizeof(out->folder), "%s", folder);
    }
    if (!json_text(json, "status", &status) || !status.len) return true;
    // "shell": its turn is over and a command it has started goes on; when that ends, so does the rest.
    if (str_eq(status, "busy") || str_eq(status, "shell")) out->doing = Doing::Working;
    else if (str_eq(status, "idle")) out->doing = Doing::Resting;
    else out->doing = Doing::Asking; // whatever else it stops for, it is for the user to look
    return true;
}

bool note_is_of(const ClaudeNote& note, i64 began) {
    constexpr i64 k_to_begin = 5; // seconds: it writes when it began by its own clock, a moment after; both are cut to the second
    return !note.started || !began || began <= note.started + k_to_begin;
}

bool claude_folder_name(Str repository, char* out, usize capacity) {
    usize length = 0;
    for (usize i = 0; i < repository.len; ++i) {
        const char c = repository.ptr[i];
        if (utf8_inside(c)) continue;
        // It counts the units of UTF-16: a letter with its accent is one, what is written with four bytes is two.
        for (u32 units = static_cast<u8>(c) >= 0xF0 ? 2 : 1; units--;) {
            if (length == 200 || length + 1 >= capacity) return false;
            out[length++] = is_letter(c) || is_digit(c) ? c : '-';
        }
    }
    if (!length) return false;
    out[length] = 0;
    return true;
}

Str title_name(Str title) {
    // The sign is one character that is no letter of any language (a star, dots that turn) and a space.
    usize at = 0;
    while (at < title.len && title.ptr[at] == ' ') ++at;
    if (at < title.len && (static_cast<u8>(title.ptr[at]) == 0xE2 || static_cast<u8>(title.ptr[at]) == 0xC2)) { // U+2000 to U+2FFF, and the dot in the middle
        usize next = at + 1;
        while (next < title.len && utf8_inside(title.ptr[next])) ++next;
        if (next < title.len && title.ptr[next] == ' ') at = next;
    }
    while (at < title.len && title.ptr[at] == ' ') ++at;
    Str name(title.ptr + at, title.len - at);
    while (name.len && name.ptr[name.len - 1] == ' ') --name.len;
    if (str_eq(name, "Claude Code") || str_eq(name, "claude") || str_eq(name, "Claude")) return {};
    if (name.len > 4 && str_eq(Str(name.ptr + name.len - 4, 4), ".exe")) return {}; // the path of the program, before it has said anything
    return name;
}

} // namespace orbit
