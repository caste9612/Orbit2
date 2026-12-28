#include "html_place.h"

#include "celere/core/arena.h"

namespace orbit {

namespace {

bool space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }
char low(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
bool letter(char c) { return low(c) >= 'a' && low(c) <= 'z'; }

bool same(Str a, Str b) { // in any case
    if (a.len != b.len) return false;
    for (usize i = 0; i < a.len; ++i)
        if (low(a.ptr[i]) != low(b.ptr[i])) return false;
    return true;
}
bool one_of(Str name, Str list) { // "li p td"
    for (usize i = 0; i < list.len;) {
        usize to = i;
        while (to < list.len && list.ptr[to] != ' ') ++to;
        if (same(name, Str(list.ptr + i, to - i))) return true;
        i = to + 1;
    }
    return false;
}

enum class Kind : u8 { Text, Open, Close, Other, End }; // Other: a comment, a <!doctype>
struct Token {
    Kind kind = Kind::End;
    u32 at = 0, end = 0;
    Str name, inside; // of a tag; what is written after its name
    bool alone = false; // "<br>", "<path/>": nothing is inside it
};

// The piece at `at`, up to where another begins. What is in a script or a style is one text, whatever it has in it.
Token next(Str s, u32 at, Str within) {
    Token t;
    const u32 len = static_cast<u32>(s.len);
    t.at = t.end = at;
    if (at >= len) return t;
    const auto begins = [&](u32 i, Str word) { return i + word.len <= len && same(Str(s.ptr + i, word.len), word); };
    const bool raw = one_of(within, "script style textarea title");
    const auto tag_at = [&](u32 i) {
        if (s.ptr[i] != '<' || i + 1 >= len) return false;
        if (raw) return s.ptr[i + 1] == '/' && begins(i + 2, within);
        return letter(s.ptr[i + 1]) || s.ptr[i + 1] == '!' || s.ptr[i + 1] == '?' || (s.ptr[i + 1] == '/' && i + 2 < len && letter(s.ptr[i + 2]));
    };
    if (!tag_at(at)) {
        t.kind = Kind::Text;
        t.end = at + 1;
        while (t.end < len && !tag_at(t.end)) ++t.end;
        return t;
    }
    if (s.ptr[at + 1] == '!' || s.ptr[at + 1] == '?') {
        t.kind = Kind::Other;
        const bool comment = begins(at, "<!--");
        t.end = at + (comment ? 4 : 2);
        while (t.end < len && !(comment ? begins(t.end, "-->") : s.ptr[t.end] == '>')) ++t.end;
        t.end = min_of(t.end + (comment ? 3u : 1u), len);
        return t;
    }
    t.kind = s.ptr[at + 1] == '/' ? Kind::Close : Kind::Open;
    u32 i = at + (t.kind == Kind::Close ? 2 : 1);
    const u32 name = i;
    while (i < len && !space(s.ptr[i]) && s.ptr[i] != '>' && s.ptr[i] != '/') ++i;
    t.name = Str(s.ptr + name, i - name);
    const u32 inside = i;
    for (char quote = 0; i < len && (quote || s.ptr[i] != '>'); ++i) {
        if (quote) quote = s.ptr[i] == quote ? '\0' : quote;
        else if ((s.ptr[i] == '"' || s.ptr[i] == '\'') && s.ptr[i - 1] == '=') quote = s.ptr[i];
    }
    t.inside = Str(s.ptr + inside, i - inside);
    t.end = min_of(i + 1, len);
    t.alone = (t.inside.len && t.inside.ptr[t.inside.len - 1] == '/') || one_of(t.name, "area base br col embed hr img input link meta source track wbr");
    return t;
}

Str attribute(Str inside, Str name) {
    for (usize i = 0; i < inside.len;) {
        while (i < inside.len && (space(inside.ptr[i]) || inside.ptr[i] == '/')) ++i;
        const usize from = i;
        while (i < inside.len && !space(inside.ptr[i]) && inside.ptr[i] != '=' && inside.ptr[i] != '/') ++i;
        const Str key(inside.ptr + from, i - from);
        while (i < inside.len && space(inside.ptr[i])) ++i;
        Str value;
        if (i < inside.len && inside.ptr[i] == '=') {
            ++i;
            while (i < inside.len && space(inside.ptr[i])) ++i;
            const char quote = i < inside.len && (inside.ptr[i] == '"' || inside.ptr[i] == '\'') ? inside.ptr[i++] : '\0';
            const usize start = i;
            while (i < inside.len && (quote ? inside.ptr[i] != quote : !space(inside.ptr[i]))) ++i;
            value = Str(inside.ptr + start, i - start);
            if (quote && i < inside.len) ++i;
        } else if (!key.len) {
            ++i;
        }
        if (same(key, name)) return value;
    }
    return {};
}

// "&egrave;" at `at`: how long it is, and the character. 0: it is only an '&', or one that is not known here.
u32 entity(Str s, u32 at, u32* character) {
    struct Named {
        const char* name;
        u32 character;
    };
    constexpr Named k_named[] = {{"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"nbsp", 0xA0}, {"agrave", 0xE0}, {"egrave", 0xE8}, {"eacute", 0xE9}, {"igrave", 0xEC}, {"ograve", 0xF2}, {"ugrave", 0xF9},
                                 {"Agrave", 0xC0}, {"Egrave", 0xC8}, {"laquo", 0xAB}, {"raquo", 0xBB}, {"hellip", 0x2026}, {"ndash", 0x2013}, {"mdash", 0x2014}, {"rsquo", 0x2019}, {"lsquo", 0x2018}, {"ldquo", 0x201C},
                                 {"rdquo", 0x201D}, {"middot", 0xB7}, {"times", 0xD7}, {"copy", 0xA9}, {"reg", 0xAE}, {"trade", 0x2122}, {"euro", 0x20AC}, {"deg", 0xB0}, {"rarr", 0x2192}, {"larr", 0x2190}, {"bull", 0x2022}};
    u32 end = at + 1;
    while (end < s.len && end - at < 12 && s.ptr[end] != ';') ++end;
    if (end >= s.len || s.ptr[end] != ';') return 0;
    const Str word(s.ptr + at + 1, end - at - 1);
    if (word.len > 1 && word.ptr[0] == '#') {
        const bool hex = low(word.ptr[1]) == 'x';
        u32 value = 0;
        for (usize i = hex ? 2 : 1; i < word.len; ++i) {
            const char c = low(word.ptr[i]);
            const u32 digit = c >= '0' && c <= '9' ? static_cast<u32>(c - '0') : hex && c >= 'a' && c <= 'f' ? static_cast<u32>(c - 'a' + 10) : 99;
            if (digit == 99 || value > 0x10FFFF) return 0;
            value = value * (hex ? 16 : 10) + digit;
        }
        if (!value || value > 0x10FFFF || (value >= 0xD800 && value < 0xE000)) return 0;
        *character = value;
        return end + 1 - at;
    }
    for (const Named& n : k_named)
        if (str_eq(word, n.name)) return *character = n.character, end + 1 - at;
    return 0;
}

u32 utf8(u32 c, char* out) {
    if (c < 0x80) return out[0] = static_cast<char>(c), 1;
    const u32 n = c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    for (u32 i = n - 1; i; --i, c >>= 6) out[i] = static_cast<char>(0x80 | (c & 0x3F));
    out[0] = static_cast<char>((n == 2 ? 0xC0 : n == 3 ? 0xE0 : 0xF0) | c);
    return n;
}

// A text as the page has it, and for each of its bytes where in the source it is from.
struct Read {
    char* text = nullptr;
    u32* from = nullptr;
    u32 len = 0;
};
Read read(Str s, u32 at, u32 end, Arena* arena) {
    Read r;
    r.text = push_array<char>(arena, end - at + 4);
    r.from = push_array<u32>(arena, end - at + 5);
    while (at < end) {
        char bytes[4] = {s.ptr[at]};
        u32 n = 1, step = 1, c = 0;
        if (s.ptr[at] == '\r' && at + 1 < end && s.ptr[at + 1] == '\n') n = 0;
        else if (s.ptr[at] == '&' && (step = entity(s, at, &c)) != 0) n = utf8(c, bytes);
        step = max_of(step, 1u);
        for (u32 i = 0; i < n; ++i) {
            r.text[r.len] = bytes[i];
            r.from[r.len++] = at;
        }
        at += step;
    }
    r.from[r.len] = end;
    return r;
}

// Whether what is read from there on begins with those words.
bool reads(Str source, u32 at, Str name, Str words) {
    Str within = name;
    bool gap = false;
    usize n = 0;
    Scratch scratch;
    for (Token t = next(source, at, within); n < words.len; t = next(source, t.end, within)) {
        if (t.kind == Kind::End) return false;
        if (t.kind == Kind::Open && !t.alone) within = t.name;
        if (t.kind == Kind::Close) within = {};
        if (t.kind != Kind::Text) continue;
        const usize mark = arena_mark(scratch.arena);
        const Read r = read(source, t.at, min_of(t.end, t.at + 4096), scratch.arena);
        bool ok = true;
        for (u32 i = 0; i < r.len && n < words.len && ok; ++i) {
            if (space(r.text[i])) {
                gap = n > 0;
                continue;
            }
            if (gap) ok = words.ptr[n++] == ' ';
            gap = false;
            ok = ok && n < words.len && words.ptr[n] == r.text[i];
            ++n;
        }
        arena_rewind(scratch.arena, mark);
        if (!ok) return false;
    }
    return true;
}

// "<li>" ends the one before it, that nobody had closed.
bool ends(Str open, Str by) {
    if (same(open, "li")) return same(by, "li");
    if (same(open, "p")) return one_of(by, "p div ul ol dl table pre blockquote section article header footer main nav aside figure form hr h1 h2 h3 h4 h5 h6");
    if (one_of(open, "dt dd")) return one_of(by, "dt dd");
    if (one_of(open, "td th")) return one_of(by, "td th tr tbody tfoot");
    if (same(open, "tr")) return one_of(by, "tr tbody tfoot");
    return same(open, "option") && same(by, "option");
}

} // namespace

bool html_place(Str source, const HtmlElement& e, HtmlPlace* out) {
    *out = {};
    if (!e.name.len || source.len > 0x7FFFFFFF) return false;
    constexpr u32 k_most = 4096;
    Scratch scratch;
    HtmlPlace* all = push_array<HtmlPlace>(scratch.arena, k_most); // of that name; `line`: whether its id and classes are those too
    u32 count = 0, alike = 0;
    Str within;
    for (Token t = next(source, 0, {}); t.kind != Kind::End && count < k_most; t = next(source, t.end, within)) {
        within = t.kind == Kind::Open && !t.alone ? t.name : t.kind == Kind::Text ? within : Str();
        if (t.kind != Kind::Open || !same(t.name, e.name)) continue;
        const bool exact = str_eq(attribute(t.inside, "id"), e.id) && str_eq(attribute(t.inside, "class"), e.classes);
        alike += exact;
        all[count++] = {t.at, t.end, exact, false};
    }
    // As many as in the page: it is the one in that place. Otherwise the only one that has those words, or the only one there is.
    const auto pick = [&](const HtmlPlace& p, bool sure) {
        *out = {p.at, p.end, 0, sure};
        for (u32 i = 0; i < p.at; ++i) out->line += source.ptr[i] == '\n';
        return true;
    };
    if (alike == e.of) {
        for (u32 i = 0, n = 0; i < count; ++i)
            if (all[i].line && n++ == e.nth) return pick(all[i], !e.words.len || reads(source, all[i].end, e.name, e.words));
    }
    for (u32 pass = 0; pass < 2; ++pass) { // a class may have been added by a script
        const bool exact = pass == 0;
        const HtmlPlace* found = nullptr;
        u32 n = 0;
        for (u32 i = 0; i < count && e.words.len; ++i)
            if ((!exact || all[i].line) && reads(source, all[i].end, e.name, e.words)) found = &all[i], ++n;
        if (n == 1) return pick(*found, true);
        if (n > 1) return false;
    }
    if (alike == 1)
        for (u32 i = 0; i < count; ++i)
            if (all[i].line) return pick(all[i], false);
    return false;
}

bool html_change(Str source, const HtmlPlace& place, u32 nth, Str was, Str now, Arena* arena, HtmlChange* out) {
    const Token tag = next(source, place.at, {});
    if (tag.kind != Kind::Open || tag.alone || tag.end != place.end) return false;
    Str open[64];
    u32 depth = 0;
    Str within = tag.name;
    for (Token t = next(source, tag.end, within); t.kind != Kind::End; t = next(source, t.end, within)) {
        if (t.kind == Kind::Text) {
            if (depth) continue;
            const Read r = read(source, t.at, t.end, arena);
            bool blank = true;
            for (u32 i = 0; i < r.len && blank; ++i) blank = space(r.text[i]);
            if (blank || nth--) continue;
            if (!str_eq(Str(r.text, r.len), was)) return false;
            // Only what is different: the rest stays as it was written, with its "&egrave;".
            const auto inner = [](char c) { return (static_cast<u8>(c) & 0xC0) == 0x80; };
            usize head = 0, tail = 0;
            while (head < was.len && head < now.len && was.ptr[head] == now.ptr[head]) ++head;
            while (head && ((head < was.len && inner(was.ptr[head])) || (head < now.len && inner(now.ptr[head])))) --head;
            while (tail < was.len - head && tail < now.len - head && was.ptr[was.len - 1 - tail] == now.ptr[now.len - 1 - tail]) ++tail;
            while (tail && inner(was.ptr[was.len - tail])) --tail;
            out->from = r.from[head];
            out->to = r.from[was.len - tail];
            char* with = push_array<char>(arena, (now.len - head - tail) * 5 + 1);
            usize n = 0;
            for (usize i = head; i < now.len - tail; ++i) {
                const char c = now.ptr[i];
                if (c == '\xC2' && i + 1 < now.len - tail && now.ptr[i + 1] == '\xA0') { // what a browser puts for a space at the end of a line
                    with[n++] = ' ';
                    ++i;
                } else if (c == '&' || c == '<' || c == '>') {
                    n += format(with + n, 6, "%s", c == '&' ? "&amp;" : c == '<' ? "&lt;" : "&gt;");
                } else {
                    with[n++] = c;
                }
            }
            out->with = Str(with, n);
            return true;
        }
        if (t.kind == Kind::Close) {
            u32 to = depth;
            while (to && !same(open[to - 1], t.name)) --to;
            if (to) depth = to - 1;
            else if (same(t.name, tag.name)) return false; // its end
            within = {};
        } else if (t.kind == Kind::Open) {
            if (depth && ends(open[depth - 1], t.name)) --depth;
            else if (!depth && ends(tag.name, t.name)) return false;
            within = {};
            if (!t.alone) {
                if (depth == CELERE_ARRAY_COUNT(open)) return false;
                open[depth++] = within = t.name;
            }
        }
    }
    return false;
}

} // namespace orbit
