#include "talk.h"

#include "celere/core/arena.h"
#include "celere/core/json.h"

namespace orbit {
namespace {

bool contains(Str text, Str what) {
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

// On one line, with one space where there were more, and never cut in the middle of a letter.
void one_line(Str text, char* out, usize capacity) {
    usize length = 0;
    bool space = false;
    for (usize i = 0; i < text.len; ++i) {
        const u8 c = static_cast<u8>(text.ptr[i]);
        if (c <= ' ') {
            space = length != 0;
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

void asked(Talk* talk, Str text) {
    usize at = 0;
    while (at < text.len && static_cast<u8>(text.ptr[at]) <= ' ') ++at;
    if (at == text.len || text.ptr[at] == '<') return; // what Claude Code writes for itself: a command and its output
    *talk = Talk{};
    one_line(text, talk->asked, sizeof(talk->asked));
}

void forget(Talk* talk, u32 at) {
    for (u32 i = at; i + 1 < talk->count; ++i) talk->files[i] = talk->files[i + 1];
    --talk->count;
}

void touched(Talk* talk, Str path, Str call) {
    if (!path.len || path.len >= sizeof(Touched::path) || call.len >= sizeof(Touched::call)) return;
    for (u32 i = 0; i < talk->count; ++i)
        if (str_eq(talk->files[i].path, path)) {
            forget(talk, i);
            break;
        }
    if (talk->count == k_most_touched) {
        ++talk->others;
        --talk->count;
    }
    for (u32 i = talk->count; i; --i) talk->files[i] = talk->files[i - 1];
    ++talk->count;
    format(talk->files[0].path, sizeof(Touched::path), "%s", path);
    format(talk->files[0].call, sizeof(Touched::call), "%s", call);
}

void answered(Talk* talk, Str call, bool refused) {
    for (u32 i = 0; i < talk->count; ++i) {
        if (!str_eq(talk->files[i].call, call)) continue;
        talk->files[i].call[0] = 0;
        if (refused) forget(talk, i);
        return;
    }
}

} // namespace

void talk_line(Talk* talk, Str line) {
    // Most lines say nothing of this, and some are of megabytes: a look at them before they are read.
    const bool of_user = contains(line, "\"type\":\"user\"");
    if (!of_user && !contains(line, "\"tool_use\"")) return;
    if (json_bool(line, "isSidechain") || json_bool(line, "isMeta") || json_bool(line, "isCompactSummary")) return;
    Str message, content;
    if (!json_member(line, "message", &message) || !json_member(message, "content", &content)) return;
    Scratch scratch;
    if (content.ptr[-1] == '"') { // a text, and not a list of blocks
        Str origin;
        if (!of_user || (json_member(line, "origin", &origin) && !json_is(origin, "kind", "human"))) return; // a notice, or another agent
        asked(talk, json_string(message, "content", scratch.arena));
        return;
    }
    for (Str block; json_next(&content, &block);) {
        if (json_is(block, "type", "tool_use")) {
            Str input;
            const bool notebook = json_is(block, "name", "NotebookEdit");
            if (!notebook && !json_is(block, "name", "Write") && !json_is(block, "name", "Edit") && !json_is(block, "name", "MultiEdit")) continue;
            if (json_member(block, "input", &input)) touched(talk, json_string(input, notebook ? "notebook_path" : "file_path", scratch.arena), json_string(block, "id"));
        } else if (json_is(block, "type", "tool_result")) {
            answered(talk, json_string(block, "tool_use_id"), json_bool(block, "is_error"));
        } else if (of_user && json_is(block, "type", "text")) {
            asked(talk, json_string(block, "text", scratch.arena));
            return;
        }
    }
}

} // namespace orbit
