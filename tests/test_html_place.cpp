#include "html_place.h"

#include "celere/core/arena.h"
#include "test.h"

#include <cstring>
#include <initializer_list>

using namespace celere;
using namespace orbit;

namespace {

constexpr const char* k_page = "<!DOCTYPE html>\r\n<html><head><title>a < b <p>no</p></title><style>p > b { color: red }</style>\r\n"
                               "<script>const p = '<p class=\"x\">non sono qui</p>';</script></head>\r\n<body>\r\n<!-- <p>nemmeno io</p> -->\r\n"
                               "<h1 id=\"su\">Perch&eacute; s&igrave; &amp; no</h1>\r\n<p class='x' data-a=\"1 > 0\">Uno   <b>grassetto</b> e\r\n  coda</p>\r\n<p class=\"x\">Due</p>\r\n"
                               "<ul><li>primo<li>secondo<li>terzo</ul>\r\n<img alt=\"<p>\"><P CLASS=x>Tre</P>\r\n</body></html>\r\n";

const char* at(const HtmlElement& e, bool* sure = nullptr) { // what is written from there on
    static char text[40];
    HtmlPlace p;
    if (!html_place(k_page, e, &p)) return "";
    if (sure) *sure = p.sure;
    format(text, sizeof(text), "%u:", p.line);
    const usize n = std::strlen(text);
    format(text + n, sizeof(text) - n, "%s", Str(k_page + p.end, 6));
    return text;
}

const char* changed(const HtmlElement& e, u32 nth, Str was, Str now) { // what is written in place of what
    static char text[200];
    Scratch scratch;
    HtmlPlace p;
    HtmlChange c;
    if (!html_place(k_page, e, &p) || !html_change(k_page, p, nth, was, now, scratch.arena, &c)) return "no";
    format(text, sizeof(text), "[%s]->[%s]", Str(k_page + c.from, c.to - c.from), c.with);
    return text;
}

} // namespace

TEST(html_an_element_of_the_page_is_found_in_its_file) {
    bool sure = false;
    CHECK(str_eq(at({"p", "", "x", 0, 3, "Uno grassetto e coda"}, &sure), "6:Uno   ") && sure);
    CHECK(str_eq(at({"p", "", "x", 1, 3, "Due"}, &sure), "8:Due</p") && sure);
    CHECK(str_eq(at({"p", "", "x", 2, 3, "Tre"}), "10:Tre</P")); // not those of the script, of the comment, of an attribute
    CHECK(str_eq(at({"h1", "su", "", 0, 1, "Perch\xC3\xA9 s\xC3\xAC & no"}, &sure), "5:Perch&") && sure);
    CHECK(str_eq(at({"li", "", "", 1, 3, "secondo"}), "9:second"));
    CHECK(str_eq(at({"p", "", "x", 4, 9, "Due"}, &sure), "8:Due</p") && sure);        // the scripts have made others: by its words
    CHECK(str_eq(at({"p", "", "x acceso", 0, 1, "Due"}, &sure), "8:Due</p") && sure); // and have given it a class
    CHECK(str_eq(at({"h1", "su", "", 0, 2, "Altro"}, &sure), "5:Perch&") && !sure);   // the only one of its kind: there, but it says something else
    CHECK(!*at({"p", "", "x", 5, 9, "Di uno script"}) && !*at({"nav", "", "", 0, 1, ""}) && !*at({}));
}

TEST(html_only_the_words_that_are_different_are_written) {
    CHECK(str_eq(changed({"p", "", "x", 1, 3, "Due"}, 0, "Due", "Due e mezzo"), "[]->[ e mezzo]"));
    CHECK(str_eq(changed({"p", "", "x", 0, 3, "Uno"}, 0, "Uno   ", "Un   "), "[o]->[]"));
    CHECK(str_eq(changed({"p", "", "x", 0, 3, "Uno"}, 1, " e\n  coda", " e\n  testa & <coda>"), "[coda]->[testa &amp; &lt;coda&gt;]"));
    CHECK(str_eq(changed({"h1", "su", "", 0, 1, "Perch"}, 0, "Perch\xC3\xA9 s\xC3\xAC & no", "Perch\xC3\xA8 s\xC3\xAC & no"), "[&eacute;]->[\xC3\xA8]")); // one letter, whole
    CHECK(str_eq(changed({"h1", "su", "", 0, 1, "Perch"}, 0, "Perch\xC3\xA9 s\xC3\xAC & no", "Perch\xC3\xA9 no"), "[s&igrave; &amp; ]->[]"));
    CHECK(str_eq(changed({"li", "", "", 1, 3, "secondo"}, 0, "secondo", "il secondo"), "[]->[il ]"));
    CHECK(str_eq(changed({"p", "", "x", 1, 3, "Due"}, 0, "Tre", "Quattro"), "no")); // it was not that
    CHECK(str_eq(changed({"li", "", "", 1, 3, "secondo"}, 1, "terzo", "x"), "no"));   // it is of the one after
    CHECK(str_eq(changed({"p", "", "x", 1, 3, "Due"}, 0, "Due", "Due\xC2\xA0"), "[]->[ ]"));
}

// Whatever the file is, cut anywhere: nothing is read past its end, and what is changed is where it says.
TEST(html_a_page_that_is_cut_short) {
    const usize len = std::strlen(k_page);
    Scratch scratch;
    for (usize n = 0; n <= len; ++n) {
        char* cut = push_array<char>(scratch.arena, n);
        if (n) std::memcpy(cut, k_page, n);
        for (const char* name : {"p", "li", "h1", "b"}) {
            HtmlPlace p;
            if (!html_place(Str(cut, n), {name, "", *name == 'p' ? "x" : "", 0, 1, ""}, &p)) continue;
            CHECK(p.at < p.end && p.end <= n && cut[p.at] == '<');
            HtmlChange c;
            if (html_change(Str(cut, n), p, 0, "Uno   ", "Mai", scratch.arena, &c)) CHECK(c.from <= c.to && c.to <= n);
        }
    }
}
