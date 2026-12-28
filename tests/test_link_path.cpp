#include "link_path.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {
bool leads(const char* of, const char* link, const char* path, const char* heading = "", i32 line = -1) {
    LinkPath to;
    return link_path(of, link, &to) && str_eq(Str(to.path), path) && str_eq(Str(to.heading), heading) && to.line == line;
}
bool nowhere(const char* of, const char* link) {
    LinkPath to;
    return !link_path(of, link, &to);
}
} // namespace

TEST(links_lead_to_the_files_of_the_repository) {
    CHECK(leads("README.md", "docs/uso.md", "docs/uso.md"));
    CHECK(leads("docs/guide/a.md", "../uso.md#si-avvia", "docs/uso.md", "si-avvia"));
    CHECK(leads("docs/a.md", "./b.md", "docs/b.md") && leads("docs/a.md", "/README.md", "README.md"));
    CHECK(leads("docs/a.md", "due%20parole%C3%A8.md", "docs/due parole\xC3\xA8.md"));
    CHECK(leads("a.md", "src\\main.cpp#L12", "src/main.cpp", "", 11));
    CHECK(leads("docs/a.md", "#uno", "docs/a.md", "uno"));
    CHECK(leads("docs/a.md", "../", "") && leads("a.md", "docs/", "docs"));
    CHECK(leads("a.md", "b.md#Lista", "b.md", "Lista") && leads("a.md", "b.md?x=1", "b.md"));
}

TEST(links_that_are_not_of_the_repository) {
    CHECK(nowhere("a.md", "https://example.com/a.md") && nowhere("a.md", "mailto:a@b.it") && nowhere("a.md", "C:/a.md"));
    CHECK(nowhere("a.md", "../fuori.md") && nowhere("docs/a.md", "../../fuori.md"));
    CHECK(nowhere("a.md", "x%00.md"));
    char link[2000];
    for (char& c : link) c = 'a';
    LinkPath to;
    CHECK(!link_path("a.md", Str(link, sizeof(link)), &to) && !link_path("a.md", Str(link, 600), &to));
}
