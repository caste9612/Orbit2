#include "shelf.h"

#include "celere/core/arena.h"
#include "celere/core/json.h"
#include "celere/core/text.h"
#include "git_news.h"

#include <algorithm>
#include <initializer_list>

namespace orbit {
namespace {

// A name with * and ? in it, as Windows has them: capitals are nothing.
bool matches(Str pattern, Str name) {
    usize p = 0, n = 0, star = pattern.len, from = 0; // `star`: the last one that was met, and what it has taken so far
    while (n < name.len) {
        if (p < pattern.len && pattern.ptr[p] == '*') {
            star = p++;
            from = n;
        } else if (p < pattern.len && (pattern.ptr[p] == '?' || str_same(Str(pattern.ptr + p, 1), Str(name.ptr + n, 1)))) {
            ++p, ++n;
        } else if (star < pattern.len) {
            p = star + 1;
            n = ++from;
        } else {
            return false;
        }
    }
    while (p < pattern.len && pattern.ptr[p] == '*') ++p;
    return p == pattern.len;
}
bool is_pattern(Str s) { return str_find(s, "*") < s.len || str_find(s, "?") < s.len; }
bool is_named(const ShelfRule& r, Str name, Str key) { return str_same(r.what, key) || (is_pattern(r.what) ? matches(r.what, name) : str_same(r.what, name)); }

bool is_under(Str path, Str folder) { return path.len > folder.len && path.ptr[folder.len] == '/' && str_same(str_part(path, 0, folder.len), folder); }

bool all_in_tree(const ShelfRules& rules, Str key) {
    for (u32 i = 0; i < rules.in_tree_count; ++i)
        if (str_begins(rules.in_tree[i], "*/") && str_same(str_part(rules.in_tree[i], 2), key)) return true;
    return false;
}
bool one_in_tree(const ShelfRules& rules, Str path) {
    for (u32 i = 0; i < rules.in_tree_count; ++i)
        if (str_same(rules.in_tree[i], path)) return true;
    return false;
}

ShelfRule* rule_of(ShelfRules* rules, Str what, bool by_name, bool of_files) {
    for (u32 i = 0; i < rules->count; ++i) {
        ShelfRule& r = rules->rules[i];
        if (r.by_name == by_name && (!by_name || r.of_files == of_files) && str_same(r.what, what)) return &r;
    }
    return nullptr;
}
void rule_gone(ShelfRules* rules, const ShelfRule* r) {
    if (!r) return;
    for (u32 i = static_cast<u32>(r - rules->rules); i + 1 < rules->count; ++i) rules->rules[i] = rules->rules[i + 1];
    --rules->count;
}
void not_in_tree(ShelfRules* rules, Str what) {
    u32 kept = 0;
    for (u32 i = 0; i < rules->in_tree_count; ++i)
        if (!str_same(rules->in_tree[i], what)) rules->in_tree[kept++] = rules->in_tree[i];
    rules->in_tree_count = kept;
}

void read_rules(Str object, bool by_name, bool of_files, ShelfRules* out, Arena* arena) {
    if (json_kind(object) != JsonKind::Object) return;
    Str name, value;
    while (json_next_member(&object, &name, &value)) {
        Str group;
        if (json_kind(value) == JsonKind::Array) {
            Str rest = value;
            json_next(&rest, &group); // the others are of the Orbit of before, that shows it in each
        } else if (json_kind(value) == JsonKind::Text) {
            group = value;
        }
        group = str_trim(json_unescaped(group, arena));
        const Str what = json_unescaped(name, arena);
        if (!what.len || !group.len || rule_of(out, what, by_name, of_files)) continue;
        push_grow(arena, &out->rules, &out->count, &out->room, ShelfRule{.what = what, .group = group, .raw = json_kind(value) == JsonKind::Array ? value : Str(), .by_name = by_name, .of_files = of_files});
    }
}

} // namespace

void shelf_read(Str text, ShelfRules* out, Arena* arena) {
    *out = {};
    text = str_trim(text);
    if (str_begins(text, "\xEF\xBB\xBF")) text = str_trim(str_part(text, 3));
    if (!text.len) return;
    if (text.ptr[0] != '{' || text.ptr[text.len - 1] != '}') {
        out->broken = true;
        return;
    }
    Str rest = text, name, value;
    usize read = 1; // up to where it was understood
    while (json_next_member(&rest, &name, &value)) {
        read = static_cast<usize>(rest.ptr - text.ptr);
        if (str_eq(name, "shelved")) {
            read_rules(value, false, false, out, arena);
        } else if (str_eq(name, "byName")) {
            read_rules(value, true, false, out, arena);
        } else if (str_eq(name, "files")) {
            read_rules(value, true, true, out, arena);
        } else if (str_eq(name, "inTree")) {
            for (Str one; json_next(&value, &one);)
                if (json_kind(one) == JsonKind::Text) push_grow(arena, &out->in_tree, &out->in_tree_count, &out->in_tree_room, json_unescaped(one, arena));
        } else if (str_eq(name, "groups") && json_kind(value) == JsonKind::Object) {
            if (const Str s = str_trim(json_string(value, "Config", arena)); s.len) out->dots = s;
            if (const Str s = str_trim(json_string(value, "Generated", arena)); s.len) out->ignored = s;
        }
    }
    if (!str_eq(str_trim(str_part(text, read)), "}")) *out = {.broken = true}; // something in the middle is not as it should
}

Str shelf_write(const ShelfRules& rules, Str before, Arena* arena) {
    usize room = CELERE_KB(1) + before.len * 2 + (rules.dots.len + rules.ignored.len) * 6;
    for (u32 i = 0; i < rules.count; ++i) room += (rules.rules[i].what.len + rules.rules[i].group.len) * 6 + rules.rules[i].raw.len + 32;
    for (u32 i = 0; i < rules.in_tree_count; ++i) room += rules.in_tree[i].len * 6 + 16;
    Json j = json_begin(arena, room);
    const auto put = [&](Str s) { json_raw(&j, s); };
    const auto as_it_is = [&](Str s) { // no comma before it: json_raw thinks that it is a value
        j.comma = false;
        put(s);
        j.comma = false;
    };
    bool first = true;
    const auto member = [&](Str name, bool raw_name) {
        as_it_is(first ? "\n  " : ",\n  ");
        first = false;
        if (raw_name) {
            as_it_is("\"");
            as_it_is(name);
            as_it_is("\"");
        } else {
            json_string(&j, name);
        }
        as_it_is(": ");
    };
    const auto of_rules = [&](Str name, bool by_name, bool of_files, bool always) {
        u32 count = 0;
        for (u32 i = 0; i < rules.count; ++i) {
            const ShelfRule& r = rules.rules[i];
            if (r.by_name != by_name || (by_name && r.of_files != of_files)) continue;
            if (!count++) {
                member(name, true);
                as_it_is("{");
            }
            as_it_is(count == 1 ? "\n    " : ",\n    ");
            json_string(&j, r.what);
            as_it_is(": ");
            if (r.raw.len) {
                as_it_is(r.raw);
            } else {
                as_it_is("[");
                json_string(&j, r.group);
                as_it_is("]");
            }
        }
        if (count) {
            as_it_is("\n  }");
        } else if (always) { // the Orbit of before wants to find it
            member(name, true);
            as_it_is("{}");
        }
    };
    as_it_is("{");
    of_rules("shelved", false, false, true);
    of_rules("byName", true, false, true);
    of_rules("files", true, true, false);
    if (rules.in_tree_count) {
        member("inTree", true);
        as_it_is("[");
        for (u32 i = 0; i < rules.in_tree_count; ++i) {
            if (i) as_it_is(", ");
            json_string(&j, rules.in_tree[i]);
        }
        as_it_is("]");
    }
    const bool dots = !str_eq(rules.dots, "Config"), ignored = !str_eq(rules.ignored, "Generated");
    if (dots || ignored) {
        member("groups", true);
        as_it_is("{ ");
        if (dots) {
            as_it_is("\"Config\": ");
            json_string(&j, rules.dots);
        }
        if (dots && ignored) as_it_is(", ");
        if (ignored) {
            as_it_is("\"Generated\": ");
            json_string(&j, rules.ignored);
        }
        as_it_is(" }");
    }
    before = str_trim(before);
    if (str_begins(before, "\xEF\xBB\xBF")) before = str_part(before, 3);
    for (Str rest = before, name, value; json_next_member(&rest, &name, &value);) {
        bool known = false;
        for (const char* const one : {"shelved", "byName", "files", "inTree", "groups"}) known = known || str_eq(name, one);
        if (known) continue;
        member(name, true);
        const bool is_text = value.ptr > before.ptr && value.ptr[-1] == '"'; // (it comes without its quotes)
        if (is_text) as_it_is("\"");
        as_it_is(value);
        if (is_text) as_it_is("\"");
    }
    as_it_is("\n}\n");
    return json_text(j);
}

Str shelf_key(Str path, bool folder, Arena* arena) {
    const Str name = path_name(path), extension = folder ? Str() : path_extension(name);
    return extension.len ? push_strf(arena, "*%s", extension) : name;
}

Str shelf_group(const ShelfRules& rules, Str path, bool folder, bool ignored) {
    for (u32 i = 0; i < rules.count; ++i)
        if (!rules.rules[i].by_name && str_same(rules.rules[i].what, path)) return rules.rules[i].group;
    Scratch scratch;
    const Str name = path_name(path), key = shelf_key(path, folder, scratch.arena);
    if (one_in_tree(rules, path) || all_in_tree(rules, key)) return {};
    for (u32 i = 0; i < rules.count; ++i) {
        const ShelfRule& r = rules.rules[i];
        if (r.by_name && r.of_files != folder && is_named(r, name, key)) return r.group;
    }
    if (folder && str_begins(path, ".") && name.len == path.len) return rules.dots;
    return ignored ? rules.ignored : Str();
}

void shelf_change(ShelfRules* rules, const ShelfChange& change, Arena* arena) {
    const Str what = push_str_copy(arena, change.what), group = str_trim(push_str_copy(arena, change.group));
    if (!what.len) return;
    switch (change.act) {
    case ShelfAct::Put: {
        rule_gone(rules, rule_of(rules, what, false, false));
        not_in_tree(rules, what);
        const Str by_itself = shelf_group(*rules, what, change.folder, change.ignored);
        if (by_itself.len && (!group.len || str_eq(by_itself, group))) break;
        push_grow(arena, &rules->rules, &rules->count, &rules->room, ShelfRule{.what = what, .group = group.len ? group : Str(k_by_hand), .kind = change.folder ? ShelfKind::Folder : ShelfKind::File});
        break;
    }
    case ShelfAct::PutAll: {
        rule_gone(rules, rule_of(rules, what, true, !change.folder));
        not_in_tree(rules, push_strf(arena, "*/%s", what));
        if (change.ignored && (!group.len || str_eq(rules->ignored, group))) break;
        push_grow(arena, &rules->rules, &rules->count, &rules->room, ShelfRule{.what = what, .group = group.len ? group : Str(k_by_hand), .by_name = true, .of_files = !change.folder});
        break;
    }
    case ShelfAct::Back:
        rule_gone(rules, rule_of(rules, what, false, false));
        if (shelf_group(*rules, what, change.folder, change.ignored).len) push_grow(arena, &rules->in_tree, &rules->in_tree_count, &rules->in_tree_room, what);
        break;
    case ShelfAct::BackAll:
        rule_gone(rules, rule_of(rules, what, true, !change.folder));
        if (!all_in_tree(*rules, what)) push_grow(arena, &rules->in_tree, &rules->in_tree_count, &rules->in_tree_room, push_strf(arena, "*/%s", what));
        break;
    case ShelfAct::Rename:
        if (!group.len || str_eq(what, group)) break;
        if (str_eq(rules->dots, what)) rules->dots = group;
        if (str_eq(rules->ignored, what)) rules->ignored = group;
        for (u32 i = 0; i < rules->count; ++i)
            if (str_eq(rules->rules[i].group, what)) {
                rules->rules[i].group = group;
                rules->rules[i].raw = {};
            }
        break;
    case ShelfAct::Moved: {
        const auto moved = [&](Str* path) {
            if (str_same(*path, what)) *path = group;
            else if (is_under(*path, what)) *path = push_strf(arena, "%s%s", group, str_part(*path, what.len));
        };
        for (u32 i = 0; i < rules->count; ++i)
            if (!rules->rules[i].by_name) moved(&rules->rules[i].what);
        for (u32 i = 0; i < rules->in_tree_count; ++i)
            if (!str_begins(rules->in_tree[i], "*/")) moved(&rules->in_tree[i]);
        break;
    }
    }
}

const ShelfEntry* shelf_find(const Shelf& shelf, Str path) {
    if (!shelf.count) return nullptr;
    for (usize length = 1; length <= path.len; ++length) {
        if (length < path.len && path.ptr[length] != '/') continue;
        const Str part(path.ptr, length);
        const ShelfEntry* const at = std::lower_bound(shelf.items, shelf.items + shelf.count, part, [](const ShelfEntry& e, Str p) { return path_order(e.path, p) < 0; });
        if (at < shelf.items + shelf.count && str_eq(at->path, part)) return at;
    }
    return nullptr;
}

void shelf_fill(Shelf* out, const ShelfRules& rules, ShelfThing* things, u32 count, Arena* arena) {
    *out = {};
    std::sort(things, things + count, [](const ShelfThing& a, const ShelfThing& b) { // what it is in comes before
        const i32 order = path_order(a.path, b.path);
        return order ? order < 0 : a.ignored > b.ignored;
    });
    out->items = push_array<ShelfEntry>(arena, max_of(count, 1u));
    for (u32 i = 0; i < count; ++i) {
        const ShelfThing& t = things[i];
        if (!t.path.len || (i && str_eq(things[i - 1].path, t.path)) || shelf_find(*out, t.path)) continue;
        bool by_itself = true; // of what was put back in the tree also what is in it stays there
        for (u32 k = 0; k < rules.in_tree_count && by_itself; ++k) by_itself = !is_under(t.path, rules.in_tree[k]);
        if (!by_itself) {
            bool by_hand = false;
            for (u32 k = 0; k < rules.count; ++k) by_hand = by_hand || (!rules.rules[k].by_name && str_same(rules.rules[k].what, t.path));
            if (!by_hand) continue;
        }
        const Str group = shelf_group(rules, t.path, t.folder, t.ignored);
        if (group.len) out->items[out->count++] = {t.path, group, shelf_key(t.path, t.folder, arena), t.folder, t.ignored};
    }
    out->shown = push_array<u32>(arena, max_of(out->count, 1u));
    for (u32 i = 0; i < out->count; ++i) out->shown[i] = i;
    const auto place = [&rules](Str group) { return str_eq(group, rules.dots) ? 0 : str_eq(group, rules.ignored) ? 1 : 2; };
    std::sort(out->shown, out->shown + out->count, [&](u32 a, u32 b) {
        const ShelfEntry &x = out->items[a], &y = out->items[b];
        if (const i32 p = place(x.group) - place(y.group)) return p < 0;
        if (const i32 p = str_order(x.group, y.group)) return p < 0;
        if (x.folder != y.folder) return x.folder;
        if (const i32 p = str_order(x.key, y.key)) return p < 0;
        return str_order(x.path, y.path) < 0;
    });
}

} // namespace orbit
