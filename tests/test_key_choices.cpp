#include "key_choices.h"

#include "celere/core/parse.h"
#include "celere/core/text.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {
struct Three {
    ui::Keys now[3];
    KeyOwner owners[3] = {{"new-chat", &now[0], {Key::N, Mod_Ctrl | Mod_Shift}}, {"git", &now[1], {Key::G, Mod_Ctrl | Mod_Shift}}, {"one", &now[2], {Key::F11}}};
};
constexpr ui::Keys k_free = {Key::B, Mod_Ctrl | Mod_Shift};
} // namespace

TEST(keys_are_given_and_swapped) {
    Three t;
    KeyChoices c;
    keys_apply(c, t.owners, 3);
    CHECK(same_keys(t.now[0], t.owners[0].as_it_comes) && same_keys(t.now[2], {Key::F11}));
    CHECK(keys_give(&c, t.owners, 3, 0, k_free) == -1 && c.count == 1 && same_keys(t.now[0], k_free));
    CHECK(keys_give(&c, t.owners, 3, 1, k_free) == 0); // it was of the first, that takes the other's
    CHECK(same_keys(t.now[1], k_free) && same_keys(t.now[0], {Key::G, Mod_Ctrl | Mod_Shift}) && c.count == 2);
    CHECK(keys_give(&c, t.owners, 3, 1, t.owners[1].as_it_comes) == 0 && c.count == 1); // back: only the first is still another
    CHECK(keys_give(&c, t.owners, 3, 0, t.owners[0].as_it_comes) == -1 && c.count == 0);
    CHECK(keys_give(&c, t.owners, 3, 2, {}) == -1 && t.now[2].key == Key::Unknown && c.count == 1); // none at all
    CHECK(keys_give(&c, t.owners, 3, 0, {}) == -1); // and two without are not one of the other
}

TEST(keys_of_a_new_command_do_not_take_a_chosen_one) {
    Three t;
    KeyChoices c;
    CHECK(keys_read("keys one Ctrl+Shift+G", &c)); // chosen before there was a command that comes with them
    keys_apply(c, t.owners, 3);
    CHECK(same_keys(t.now[2], {Key::G, Mod_Ctrl | Mod_Shift}) && t.now[1].key == Key::Unknown);
}

TEST(keys_come_back_as_they_were_written) {
    KeyChoices c;
    CHECK(keys_read("keys new-chat Ctrl+Shift+Comma", &c) && keys_read("keys git Alt+Left", &c) && keys_read("keys one F5", &c));
    CHECK(keys_read("keys of-tomorrow none", &c) && c.count == 4 && c.of[3].keys.key == Key::Unknown);
    char text[400];
    const usize length = keys_write(c, text, sizeof(text));
    CHECK(str_eq(Str(text, length), "keys new-chat Ctrl+Shift+Comma\nkeys git Alt+Left\nkeys one F5\nkeys of-tomorrow none\n"));
    KeyChoices back;
    Str rest = text;
    for (Str line; next_line(&rest, &line);) CHECK(keys_read(line, &back));
    CHECK(back.count == 4 && same_keys(back.of[0].keys, {Key::Comma, Mod_Ctrl | Mod_Shift}) && same_keys(back.of[2].keys, {Key::F5}));
    CHECK(!keys_read("lines wrapped", &back));
    CHECK(keys_read("keys", &back) == false && keys_read("keys x", &back) && keys_read("keys x Ctrl+Boh", &back) && keys_read("keys x Ctrl+C", &back) && keys_read("keys git F6", &back));
    CHECK(back.count == 4 && same_keys(back.of[1].keys, {Key::Left, Mod_Alt})); // nothing of that is taken
}

TEST(keys_that_are_of_others_are_refused) {
    constexpr ui::Keys k_no[] = {{Key::N}, {Key::N, Mod_Shift}, {Key::C, Mod_Ctrl}, {Key::C, Mod_Ctrl | Mod_Shift}, {Key::Num3, Mod_Ctrl}, {Key::Plus, Mod_Ctrl}, {Key::F4, Mod_Alt},
                                 {Key::F12}, {Key::E, Mod_Ctrl | Mod_Alt}, {Key::Enter}, {Key::Escape}, {Key::Left, Mod_Ctrl}, {Key::Tab, Mod_Alt}, {Key::Alt, Mod_Alt}, {}};
    for (const ui::Keys& k : k_no) CHECK(keys_refused(k) != nullptr);
    constexpr ui::Keys k_yes[] = {{Key::N, Mod_Ctrl | Mod_Shift}, {Key::F5}, {Key::F7, Mod_Shift}, {Key::Tab, Mod_Ctrl}, {Key::Enter, Mod_Ctrl}, {Key::Left, Mod_Alt}, {Key::Z, Mod_Alt},
                                  {Key::Comma, Mod_Ctrl}, {Key::W, Mod_Ctrl}, {Key::V, Mod_Ctrl | Mod_Shift}, {Key::F2}};
    for (const ui::Keys& k : k_yes) CHECK(keys_refused(k) == nullptr);
}
