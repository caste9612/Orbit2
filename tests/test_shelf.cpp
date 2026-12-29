#include "shelf.h"

#include "celere/core/arena.h"
#include "celere/core/text.h"
#include "test.h"

#include <initializer_list>

using namespace celere;
using namespace orbit;

namespace {

struct Bench {
    Arena arena = arena_create(CELERE_MB(16));
    ShelfRules rules;
    Shelf shelf;
    ~Bench() { arena_destroy(&arena); }

    // A path on each line: "/" at the end, a folder; "!" at the beginning, git ignores it.
    void fill(Str paths) {
        ShelfThing* things = push_array<ShelfThing>(&arena, 64);
        u32 count = 0;
        for (Str line; paths.len && count < 64;) {
            str_cut(paths, '\n', &line, &paths);
            ShelfThing t;
            if (str_begins(line, "!")) t.ignored = true, line = str_part(line, 1);
            if (str_ends(line, "/")) t.folder = true, --line.len;
            t.path = line;
            if (line.len) things[count++] = t;
        }
        shelf_fill(&shelf, rules, things, count, &arena);
    }
    // "Config: .claude .orbit | Generated: build", as it would be shown.
    Str told() {
        char* const out = static_cast<char*>(arena_push(&arena, 4096, 1));
        usize len = 0;
        out[0] = 0;
        for (u32 i = 0; i < shelf.count; ++i) {
            const ShelfEntry& e = shelf.items[shelf.shown[i]];
            const bool same = i && str_eq(shelf.items[shelf.shown[i - 1]].group, e.group);
            if (!same) len += format(out + len, 4096 - len, "%s%s:", i ? " | " : "", e.group);
            len += format(out + len, 4096 - len, " %s", e.path);
        }
        return Str(out, len);
    }
    void does(ShelfAct act, const char* what, const char* group = "", bool folder = true, bool ignored = false) {
        ShelfChange c{.act = act, .folder = folder, .ignored = ignored};
        format(c.what, sizeof(c.what), "%s", what);
        format(c.group, sizeof(c.group), "%s", group);
        shelf_change(&rules, c, &arena);
    }
    void again(Str before = {}) { // written, and read
        const Str text = shelf_write(rules, before, &arena);
        shelf_read(text, &rules, &arena);
        CHECK(!rules.broken);
    }
};

constexpr const char* k_repository = "src/\n.claude/\n.orbit/\n.gitignore\nREADME.md\n!build/\n!.vs/\n!src/a/bin/\n!src/b/bin/\n!src/b/note.log\n!out.log\ntests/\ndocs/\n";

} // namespace

TEST(shelf_fills_by_itself) {
    Bench b;
    b.fill(k_repository);
    CHECK(str_eq(b.told(), "Config: .claude .orbit .vs | Generated: src/a/bin src/b/bin build out.log src/b/note.log"));
    CHECK(shelf_find(b.shelf, ".claude/settings.json") && shelf_find(b.shelf, "src/a/bin") && !shelf_find(b.shelf, "src/a") && !shelf_find(b.shelf, ".gitignore") && !shelf_find(b.shelf, "builder"));
    CHECK(str_eq(shelf_find(b.shelf, "out.log")->key, "*.log") && str_eq(shelf_find(b.shelf, "src/b/bin/x.dll")->key, "bin"));
    b.fill("");
    CHECK(!b.shelf.count && !shelf_find(b.shelf, "src"));
}

TEST(shelf_what_is_in_it_is_there_once) {
    Bench b;
    b.fill(".claude/\n!.claude/x.local\n.claude/skills/\n!build/\nbuild/\n!build/a.log\nbuild-tools/\nweb/.config/\n");
    CHECK(str_eq(b.told(), "Config: .claude | Generated: build")); // (a dot deeper in is of who works there)
}

TEST(shelf_puts_and_takes_back) {
    Bench b;
    b.does(ShelfAct::Put, "docs");
    b.does(ShelfAct::Put, "tests", "Prove");
    b.does(ShelfAct::Put, "README.md", "Prove", false);
    b.again();
    b.fill(k_repository);
    CHECK(str_eq(b.told(), "Config: .claude .orbit .vs | Generated: src/a/bin src/b/bin build out.log src/b/note.log | Other: docs | Prove: tests README.md"));
    b.does(ShelfAct::Back, "docs");
    CHECK(!b.rules.in_tree_count && b.rules.count == 2); // it is not one that goes there by itself: nothing to remember
    b.does(ShelfAct::Back, ".claude");
    b.does(ShelfAct::Back, "build", "", true, true);
    b.does(ShelfAct::Back, "src/a/bin", "", true, true);
    b.again();
    b.fill(k_repository);
    CHECK(b.rules.in_tree_count == 3);
    CHECK(str_eq(b.told(), "Config: .orbit .vs | Generated: src/b/bin out.log src/b/note.log | Prove: tests README.md"));
    b.fill(".claude/\n!.claude/x.local\n"); // and all that is in it
    CHECK(!b.shelf.count);
    b.does(ShelfAct::Put, ".claude"); // without saying where: as if it had never been touched
    b.does(ShelfAct::Put, "build", "Generated", true, true);
    CHECK(b.rules.in_tree_count == 1 && b.rules.count == 2);
    b.does(ShelfAct::Put, "build", "Prove", true, true);
    b.fill(k_repository);
    CHECK(str_eq(b.told(), "Config: .claude .orbit .vs | Generated: src/b/bin out.log src/b/note.log | Prove: build tests README.md"));
}

TEST(shelf_all_those_with_a_name) {
    Bench b;
    b.does(ShelfAct::BackAll, "bin", "", true, true);
    b.does(ShelfAct::PutAll, "*.log", "Registri", false, true);
    b.again();
    b.fill(k_repository);
    CHECK(str_eq(b.told(), "Config: .claude .orbit .vs | Generated: build | Registri: out.log src/b/note.log"));
    b.does(ShelfAct::PutAll, "bin", "", true, true);
    b.does(ShelfAct::PutAll, "*.log", "Generated", false, true);
    CHECK(!b.rules.count && !b.rules.in_tree_count);
    b.does(ShelfAct::BackAll, "*.log", "", false, true);
    b.fill(k_repository);
    CHECK(str_eq(b.told(), "Config: .claude .orbit .vs | Generated: src/a/bin src/b/bin build"));
}

TEST(shelf_groups_have_the_names_one_gives) {
    Bench b;
    b.does(ShelfAct::Put, "docs", "Config");
    b.does(ShelfAct::Rename, "Config", "Strumenti \"miei\"");
    b.does(ShelfAct::Put, "tests");
    b.does(ShelfAct::Rename, "Other", "Prove");
    b.again();
    b.fill(k_repository);
    CHECK(str_eq(b.told(), "Strumenti \"miei\": .claude .orbit .vs docs | Generated: src/a/bin src/b/bin build out.log src/b/note.log | Prove: tests"));
    b.does(ShelfAct::Rename, "Prove", "Generated"); // there is one: they are one
    b.fill(k_repository);
    CHECK(str_eq(b.told(), "Strumenti \"miei\": .claude .orbit .vs docs | Generated: src/a/bin src/b/bin build tests out.log src/b/note.log"));
    b.does(ShelfAct::Rename, "Generated", "");
    CHECK(str_eq(b.rules.ignored, "Generated"));
}

TEST(shelf_follows_what_changes_its_name) {
    Bench b;
    b.does(ShelfAct::Put, "docs/vecchi", "Prove");
    b.does(ShelfAct::Back, ".claude");
    b.does(ShelfAct::Moved, "docs", "documenti");
    b.does(ShelfAct::Moved, ".claude", ".cose");
    b.fill("documenti/\ndocumenti/vecchi/\n.cose/\ndocs/vecchi/\n");
    CHECK(str_eq(b.told(), "Prove: documenti/vecchi"));
}

TEST(shelf_reads_the_one_of_before) {
    Bench b;
    const Str before = "{\n  \"shelved\": {\n    \".claude\": [\"Config\"],\n    \"dist\": [\"Build\", \"Web\"]\n  },\n  \"byName\": { \"obj\": [\"Build\"], \"*.Tests\": [\"Prove\"] },\n"
                       "  \"files\": { \"*.user\": [\"Build\"] },\n  \"suo\": { \"a\": [1, { \"b\": \"}\" }] },\n  \"nota\": \"con \\\"virgolette\\\"\",\n  \"quanti\": 3\n}\n";
    shelf_read(before, &b.rules, &b.arena);
    CHECK(!b.rules.broken && b.rules.count == 5);
    b.fill(".claude/\ndist/\nsrc/\nsrc/obj/\nsrc/App.Tests/\nsrc/app.csproj.USER\nobj\n");
    CHECK(str_eq(b.told(), "Config: .claude | Build: dist src/obj src/app.csproj.USER | Prove: src/App.Tests"));
    b.does(ShelfAct::Put, "docs");
    const Str after = shelf_write(b.rules, before, &b.arena);
    CHECK(str_has(after, "\"dist\": [\"Build\", \"Web\"]") && str_has(after, "\"suo\": { \"a\": [1, { \"b\": \"}\" }] }") && str_has(after, "\"nota\": \"con \\\"virgolette\\\"\"") && str_has(after, "\"quanti\": 3\n}"));
    ShelfRules again;
    shelf_read(after, &again, &b.arena);
    CHECK(!again.broken && again.count == 6);
    CHECK(str_eq(shelf_write(again, after, &b.arena), after));
}

TEST(shelf_does_not_trust_the_text) {
    Bench b;
    for (const char* const bad : {"[]", "{ \"shelved\": { \"a\": [\"b\"", "ciao", "{ \"shelved\": { \"a\": [\"b\"] ", "{ \"shelved\" }", "{ \"a\": \"b }"}) {
        shelf_read(bad, &b.rules, &b.arena);
        CHECK(b.rules.broken && !b.rules.count);
    }
    for (const char* const odd : {"", "  \n", "{}", "\xEF\xBB\xBF{ }", "{ \"shelved\": [1, 2], \"byName\": null, \"inTree\": \"x\", \"groups\": [] }", "{ \"shelved\": { \"a\": [], \"b\": [3], \"\": [\"x\"], \"c\": {} } }"}) {
        shelf_read(odd, &b.rules, &b.arena);
        CHECK(!b.rules.broken && !b.rules.count && !b.rules.in_tree_count && str_eq(b.rules.dots, "Config"));
    }
}
