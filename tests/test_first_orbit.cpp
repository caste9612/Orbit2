#include "first_orbit.h"
#include "test.h"

#include "celere/core/arena.h"

#include <initializer_list>

using namespace celere;
using namespace orbit;

namespace {
constexpr const char* k_one = "5f0c1a2b-3c4d-4e5f-8a9b-0c1d2e3f4a5b";
constexpr const char* k_terminals =
    "{\"v\":1,\"repos\":[{\"root\":\"D:\\\\Progetti\\\\Misure\",\"tabs\":["
    "{\"kind\":\"claude\",\"title\":\"Claude\",\"shortName\":\"Claude\",\"customTitle\":null,\"autoTitle\":\"\xE2\x9C\xB3 Volume, una riga\",\"cwd\":\"D:\\\\Progetti\\\\Misure\",\"chat\":{\"id\":\"5f0c1a2b-3c4d-4e5f-8a9b-0c1d2e3f4a5b\",\"cwd\":\"D:\\\\Progetti\\\\Misure\"}},"
    "{\"kind\":\"shell\",\"title\":\"pwsh\",\"customTitle\":null,\"autoTitle\":null,\"cwd\":null,\"chat\":null},"
    "{\"kind\":\"claude\",\"title\":\"Claude\",\"customTitle\":\"Le \\\"prove\\\"\",\"autoTitle\":null,\"chat\":{\"id\":\"6f0c1a2b-3c4d-4e5f-8a9b-0c1d2e3f4a5b\",\"cwd\":\"D:\\\\Progetti\\\\Misure\\\\web\"}},"
    "{\"kind\":\"claude\",\"title\":\"Claude\",\"chat\":{\"id\":\"--resume & calc\",\"cwd\":null}}"
    "],\"active\":0},{\"root\":\"D:/Progetti/Altro/\",\"tabs\":[]}]}";
FirstOrbit g_all; // large, for a stack
} // namespace

TEST(names_of_the_files_of_the_first_orbit) { // the same numbers its own tests have
    char name[32];
    first_file("", "", name);
    CHECK(str_eq(name, "30406ea523c53def.json"));
    first_file("a", "", name);
    CHECK(str_eq(name, "719b50b9a4f0e9f3.json"));
    first_file("1234567", "", name);
    CHECK(str_eq(name, "b9a4f30e757fe044.json"));
    first_file("12345678", "", name);
    CHECK(str_eq(name, "40cc4e544a5af2cd.json"));
    first_file("k1791704813816-9", "C:\\Progetti\\repo", name);
    CHECK(str_eq(name, "dcbbf0717a129776.json"));
    first_file("k1", "#terminals", name);
    CHECK(str_eq(name, "0c19cf1ecbb36b48.json"));
}

TEST(window_of_the_first_orbit) {
    FirstWindow w;
    CHECK(first_window("{\"folder\":\"D:\\\\Progetti\\\\Citt\\u00e0\",\"x\":1,\"maximized\":true,\"id\":\"12-3\",\"key\":\"k17-9\"}", &w));
    CHECK(str_eq(w.key, "k17-9") && str_eq(w.folder, "D:\\Progetti\\Citt\xC3\xA0"));
    CHECK(!first_window("{\"folder\":\"D:\\\\x\",\"key\":\"\"}", &w) && !first_window("{\"folder\":\"D:\\\\x\"}", &w) && !first_window("", &w) && !first_window("null", &w));
    CHECK(first_window("{\"folder\":null,\"key\":\"k\"}", &w) && !w.folder[0]);
}

TEST(repositories_and_chats_of_the_first_orbit) {
    new (&g_all) FirstOrbit();
    first_repos("{\"v\":2,\"root\":\"D:\\\\Progetti\\\\Altro\",\"repos\":[\"D:\\\\Progetti\\\\Altro\",\"d:/progetti/misure\",7,null,\"\"],\"groups\":[]}", &g_all);
    CHECK(g_all.count == 2 && str_eq(g_all.repos[0].folder, "D:\\Progetti\\Altro"));
    first_terminals(k_terminals, &g_all);
    CHECK(g_all.count == 2 && g_all.repos[0].count == 0 && g_all.repos[1].count == 2); // the same folders, written otherwise
    const SavedChat& a = g_all.repos[1].chats[0];
    const SavedChat& b = g_all.repos[1].chats[1];
    CHECK(str_eq(a.session, k_one) && str_eq(a.name, "Volume, una riga") && !a.own[0] && !a.folder[0] && a.talked && a.claude);
    CHECK(!b.name[0] && str_eq(b.own, "Le \"prove\"") && str_eq(b.folder, "D:\\Progetti\\Misure\\web"));
    first_terminals(k_terminals, &g_all); // of another window
    CHECK(g_all.count == 2 && g_all.repos[1].count == 2);
}

TEST(what_is_not_of_the_first_orbit) {
    new (&g_all) FirstOrbit();
    for (const char* text : {"", "null", "[]", "{}", "{\"repos\":{}}", "{\"repos\":[1,[],\"x", "{\"repos\":[{\"root\":\"D:\\\\a\"},{\"tabs\":[{}]},{\"root\":\"\",\"tabs\":[]}]}"}) first_terminals(text, &g_all);
    CHECK(g_all.count == 1 && !g_all.repos[0].count);
    const Str whole = k_terminals;
    for (usize cut = 0; cut < whole.len; ++cut) { // half written
        new (&g_all) FirstOrbit();
        first_terminals(Str(whole.ptr, cut), &g_all);
        CHECK(g_all.count <= 2);
    }
}

TEST(more_than_there_is_room_for) {
    Scratch scratch;
    new (&g_all) FirstOrbit();
    for (u32 i = 0; i < k_most_first_repos + 5; ++i) first_repos(push_strf(scratch.arena, "{\"repos\":[\"D:\\\\r%u\"]}", i), &g_all);
    CHECK(g_all.count == k_most_first_repos);
    for (u32 i = 0; i < k_most_first_chats + 5; ++i)
        first_terminals(push_strf(scratch.arena, "{\"repos\":[{\"root\":\"D:\\\\r0\",\"tabs\":[{\"chat\":{\"id\":\"00000000-0000-0000-0000-%012u\"}}]}]}", i), &g_all);
    CHECK(g_all.repos[0].count == k_most_first_chats);
}

TEST(scratchpad_of_the_first_orbit) {
    Scratch scratch;
    Arena* const a = scratch.arena;
    CHECK(str_eq(first_notes("", "uno\r\ndue\r\n", a), "uno\ndue\n"));
    CHECK(str_eq(first_notes("mio\r\n\r\n", "\xEF\xBB\xBFuno\n  due", a), "mio\n\nuno\n  due\n"));
    CHECK(!first_notes("mio\n\nuno\r\ndue\n\naltro", "uno\ndue\n", a).len); // it is there
    CHECK(!first_notes("mio", " \r\n\n", a).len && !first_notes("mio", "", a).len);
    CHECK(!first_notes("mio", "\xE0 la", a).len); // not a text as it writes them
}
