#include "key_choices.h"

#include "celere/core/text.h"

namespace orbit {
namespace {

struct Named {
    Key key;
    const char* name;
};
constexpr Named k_named[] = {
    {Key::Left, "Left"}, {Key::Right, "Right"}, {Key::Up, "Up"}, {Key::Down, "Down"}, {Key::Home, "Home"}, {Key::End, "End"},
    {Key::PageUp, "PageUp"}, {Key::PageDown, "PageDown"}, {Key::Enter, "Enter"}, {Key::Backspace, "Backspace"}, {Key::Delete, "Delete"},
    {Key::Tab, "Tab"}, {Key::Space, "Space"}, {Key::Plus, "Plus"}, {Key::Minus, "Minus"}, {Key::Comma, "Comma"}, {Key::Period, "Period"},
    {Key::Slash, "Slash"}, {Key::Backslash, "Backslash"}, {Key::Insert, "Insert"},
};
constexpr i32 number(Key k) { return static_cast<i32>(k); }
constexpr bool between(Key k, Key from, Key to) { return number(k) >= number(from) && number(k) <= number(to); }

void key_name(Key k, char (&out)[12]) {
    out[0] = 0;
    if (between(k, Key::A, Key::Z)) format(out, sizeof(out), "%c", static_cast<char>('A' + number(k) - number(Key::A)));
    else if (between(k, Key::Num0, Key::Num9)) format(out, sizeof(out), "%d", number(k) - number(Key::Num0));
    else if (between(k, Key::F1, Key::F12)) format(out, sizeof(out), "F%d", number(k) - number(Key::F1) + 1);
    else
        for (const Named& n : k_named)
            if (n.key == k) format(out, sizeof(out), "%s", n.name);
}

Key key_named(Str name) {
    char one[12];
    for (i32 k = 1; k <= number(Key::F12); ++k) {
        key_name(static_cast<Key>(k), one);
        if (one[0] && str_eq(name, one)) return static_cast<Key>(k);
    }
    return Key::Unknown;
}

KeyChoice* choice_of(KeyChoices* c, Str word) {
    for (u32 i = 0; i < c->count; ++i)
        if (str_eq(c->of[i].word, word)) return &c->of[i];
    return nullptr;
}

void choose(KeyChoices* c, const KeyOwner& owner, ui::Keys keys) {
    *owner.now = keys;
    KeyChoice* there = choice_of(c, owner.word);
    if (same_keys(keys, owner.as_it_comes)) {
        if (there) *there = c->of[--c->count];
        return;
    }
    if (!there) {
        if (c->count == k_most_key_choices) return;
        there = &c->of[c->count++];
        format(there->word, sizeof(there->word), "%s", owner.word);
    }
    there->keys = keys;
}

} // namespace

const char* keys_refused(ui::Keys keys) {
    const Key k = keys.key;
    const bool ctrl = (keys.mods & Mod_Ctrl) != 0, alt = (keys.mods & Mod_Alt) != 0, shift = (keys.mods & Mod_Shift) != 0;
    char name[12];
    key_name(k, name);
    if (!name[0] || (keys.mods & Mod_Win)) return "Questo tasto non si pu\xC3\xB2 usare";
    if (ctrl && alt) return "Ctrl con Alt scrive dei segni, come \xE2\x82\xAC e @";
    if (between(k, Key::F1, Key::F12)) {
        if (k == Key::F3) return "F3 va a ci\xC3\xB2 che si cerca";
        if (k == Key::F4 && alt) return "Alt F4 \xC3\xA8 di Windows";
        if (k == Key::F10) return "F10 \xC3\xA8 di Windows";
        if (k == Key::F12) return "F12 \xC3\xA8 di chi sviluppa Orbit";
        return nullptr;
    }
    if (!ctrl && !alt) return "Serve anche Ctrl o Alt";
    if (alt) {
        if (k == Key::Tab || k == Key::Space || k == Key::Enter) return "Queste sono di Windows";
        return nullptr;
    }
    const bool moves = between(k, Key::Left, Key::PageDown) || k == Key::Backspace || k == Key::Delete || k == Key::Insert;
    if (moves) return "Queste muovono nel testo";
    if (!shift && (k == Key::A || k == Key::C || k == Key::V || k == Key::X || k == Key::Y || k == Key::Z)) return "Copia, incolla e annulla restano di chi scrive";
    if (shift && (k == Key::C || k == Key::Z)) return "Copia, incolla e annulla restano di chi scrive"; // copy, in a terminal; again, in a text
    if (between(k, Key::Num1, Key::Num9) && !shift) return "Ctrl con un numero va a un repository";
    if (k == Key::Plus || k == Key::Minus || (k == Key::Num0 && !shift)) return "Queste cambiano la misura del testo";
    return nullptr;
}

void keys_apply(const KeyChoices& c, const KeyOwner* owners, u32 count) {
    for (u32 i = 0; i < count; ++i) *owners[i].now = owners[i].as_it_comes;
    for (u32 n = 0; n < c.count; ++n)
        for (u32 i = 0; i < count; ++i)
            if (str_eq(owners[i].word, c.of[n].word)) *owners[i].now = c.of[n].keys;
    for (u32 i = 0; i < count; ++i) { // a new command may come with keys that were chosen for another: they stay of that one
        if (owners[i].now->key == Key::Unknown || !same_keys(*owners[i].now, owners[i].as_it_comes)) continue;
        for (u32 other = 0; other < count; ++other)
            if (other != i && same_keys(*owners[other].now, *owners[i].now) && !same_keys(*owners[other].now, owners[other].as_it_comes)) {
                *owners[i].now = {};
                break;
            }
    }
}

i32 keys_give(KeyChoices* c, const KeyOwner* owners, u32 count, u32 which, ui::Keys keys) {
    const ui::Keys before = *owners[which].now;
    i32 other = -1;
    for (u32 i = 0; i < count && keys.key != Key::Unknown; ++i)
        if (i != which && same_keys(*owners[i].now, keys)) other = static_cast<i32>(i);
    choose(c, owners[which], keys);
    if (other >= 0) choose(c, owners[other], before);
    return other;
}

usize keys_write(const KeyChoices& c, char* out, usize room) {
    usize at = 0;
    if (room) out[0] = 0;
    for (u32 i = 0; i < c.count; ++i) {
        const ui::Keys k = c.of[i].keys;
        char name[12];
        key_name(k.key, name);
        at += format(out + at, room - at, "keys %s %s%s%s%s\n", c.of[i].word, k.mods & Mod_Ctrl ? "Ctrl+" : "", k.mods & Mod_Alt ? "Alt+" : "", k.mods & Mod_Shift ? "Shift+" : "", name[0] ? name : "none");
    }
    return at;
}

bool keys_read(Str line, KeyChoices* c) {
    if (!str_begins(line, "keys ")) return false;
    Str word, rest;
    str_cut(str_part(line, 5), ' ', &word, &rest);
    if (!word.len || word.len >= sizeof(KeyChoice::word) || !rest.len || choice_of(c, word) || c->count == k_most_key_choices) return true;
    ui::Keys keys;
    if (!str_eq(rest, "none")) {
        constexpr Named k_mods[] = {{Key::Unknown, "Ctrl+"}, {Key::Unknown, "Alt+"}, {Key::Unknown, "Shift+"}};
        constexpr u8 k_flags[] = {Mod_Ctrl, Mod_Alt, Mod_Shift};
        for (u32 i = 0; i < CELERE_ARRAY_COUNT(k_mods); ++i)
            if (const Str mod = k_mods[i].name; str_begins(rest, mod)) {
                keys.mods = static_cast<u8>(keys.mods | k_flags[i]);
                rest = str_part(rest, mod.len);
            }
        keys.key = key_named(rest);
        if (keys_refused(keys)) return true; // written by hand, or of a version that has other rules: as it comes
    }
    KeyChoice& one = c->of[c->count++];
    format(one.word, sizeof(one.word), "%s", word);
    one.keys = keys;
    return true;
}

} // namespace orbit
