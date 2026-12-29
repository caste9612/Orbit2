#include "runs.h"

#include "celere/core/arena.h"
#include "celere/core/text.h"
#include "celere/platform/os.h"
#include "test.h"

#include <filesystem>
#include <memory>

using namespace celere;
using namespace orbit;

TEST(runs_reads_the_file_of_before) {
    auto list = std::make_unique<RunList>();
    runs_read("{\n  \"configurations\": [\n    { \"name\": \"Dev\", \"command\": \"npm run dev\", \"cwd\": \".\" },\n"
              "    { \"name\": \"Prove\", \"command\": \"cargo test\", \"cwd\": \".\\\\src-tauri\\\\\" },\n"
              "    { \"name\": \"Rotto\" },\n"
              "    { \"command\": \"python a.py --x \\\"y z\\\"\" }\n  ]\n}\n", list.get());
    CHECK(list->there && !list->broken && list->count == 3);
    CHECK(str_eq(list->items[0].name, "Dev") && !list->items[0].folder[0]);
    CHECK(str_eq(list->items[1].folder, "src-tauri"));
    CHECK(str_eq(list->items[2].command, "python a.py --x \"y z\"") && str_eq(list->items[2].name, list->items[2].command)); // without a name, it is what it does
    runs_read("{ \"configurations\": [ { \"name\": \"Dev\", \"comm", list.get()); // half written: what there was stays
    CHECK(list->broken && list->count == 3);
    runs_read("{ \"configurations\": [] }", list.get());
    CHECK(!list->broken && !list->count);
    runs_read("{}", list.get());
    CHECK(!list->broken && !list->count);
}

TEST(runs_writes_only_what_has_changed) {
    Scratch scratch;
    auto list = std::make_unique<RunList>();
    const Str before = "{\n  \"altro\": { \"a\": 1 },\n  \"configurations\": [\n    { \"name\": \"Dev\", \"command\": \"npm run dev\", \"cwd\": \"web\", \"porta\": 5173 },\n    {\"name\":\"B\",\"command\":\"b\"}\n  ],\n  \"dopo\": true\n}\n";
    runs_read(before, list.get());
    CHECK(list->count == 2);
    format(list->items[1].command, sizeof(list->items[1].command), "b \"due\" \\ tre");
    const Str after = runs_write(*list, before, scratch.arena);
    CHECK(str_has(after, "\"altro\": { \"a\": 1 }") && str_has(after, "\"dopo\": true"));
    CHECK(str_has(after, "{ \"name\": \"Dev\", \"command\": \"npm run dev\", \"cwd\": \"web\", \"porta\": 5173 }")); // what is not known here stays
    auto again = std::make_unique<RunList>();
    runs_read(after, again.get());
    CHECK(again->count == 2 && str_eq(again->items[1].command, "b \"due\" \\ tre") && !again->items[1].folder[0]);
    // From nothing, and to nothing.
    const Str first = runs_write(*list, {}, scratch.arena);
    runs_read(first, again.get());
    CHECK(!again->broken && again->count == 2 && str_eq(again->items[0].folder, "web"));
    list->count = 0;
    runs_read(runs_write(*list, first, scratch.arena), again.get());
    CHECK(!again->broken && !again->count);
}

TEST(runs_are_called_as_what_they_do) {
    CHECK(str_eq(run_name_of("  npm run dev \r\nnpm test"), "npm run dev"));
    CHECK(str_eq(run_name_of("avvia pi\xC3\xB9"), "avvia pi\xC3\xB9")); // whole: its last letter is of two bytes
    CHECK(str_eq(run_name_of("123456789 123456789 123456789 123456789\xC3\xB9 oltre"), "123456789 123456789 123456789 123456789")); // and never half of one
    CHECK(run_name_of("").len == 0);
}

TEST(runs_stay_inside) {
    CHECK(run_folder_inside("") && run_folder_inside("web/src") && run_folder_inside("a..b"));
    CHECK(!run_folder_inside("..") && !run_folder_inside("web/../..") && !run_folder_inside("C:/x") && !run_folder_inside("/x"));
}

TEST(runs_are_found_in_the_repository) {
    Scratch scratch;
    char folder[700];
    format(folder, sizeof(folder), "%s/tests_runs", os::exe_dir(scratch.arena));
    std::filesystem::remove_all(folder);
    const auto put = [&](Str path, Str text) {
        const Str whole = push_strf(scratch.arena, "%s/%s", folder, path);
        std::filesystem::create_directories(std::filesystem::path(whole.ptr).parent_path());
        CHECK(os::file_write(whole.ptr, text.ptr, text.len));
    };
    put("package.json", "{ \"name\": \"x\", \"scripts\": { \"lint\": \"eslint .\", \"build\": \"vite build\", \"prebuild\": \"x\", \"test\": \"vitest\", \"dev\": \"vite --open \\\"a\\\"\" } }");
    put("web/pnpm-lock.yaml", "");
    put("web/package.json", "{ \"scripts\": { \"start\": \"ng serve\" } }");
    put("node_modules/x/package.json", "{ \"scripts\": { \"start\": \"no\" } }");
    put("Misure.sln", "Project(\"{9A19103F}\") = \"Misure\", \"src\\Misure\\Misure.csproj\", \"{1}\"\nProject(\"{9A19103F}\") = \"Libreria\", \"src\\Libreria\\Libreria.csproj\", \"{2}\"\n");
    put("src/Misure/Misure.csproj", "<Project Sdk=\"Microsoft.NET.Sdk\"><PropertyGroup><OutputType>WinExe</OutputType></PropertyGroup></Project>");
    put("src/Libreria/Libreria.csproj", "<Project Sdk=\"Microsoft.NET.Sdk\"></Project>");
    put("verifica.ps1", "");
    put("con spazio.cmd", "");
    put("motore/Cargo.toml", "[package]\nname = \"m\"\n");
    auto list = std::make_unique<RunList>();
    runs_find(folder, list.get());
    const auto at = [&](Str command, Str inside) {
        for (u32 i = 0; i < list->count; ++i)
            if (str_eq(list->items[i].command, command) && str_eq(list->items[i].folder, inside)) return static_cast<i32>(i);
        return -1;
    };
    CHECK(at("npm run dev", "") == 0 || at("dotnet run --project \"src/Misure\"", "") == 0); // what one stays to look at comes first
    CHECK(at("npm run dev", "") >= 0 && at("npm run build", "") > at("npm run dev", "") && at("npm run test", "") > at("npm run build", ""));
    CHECK(at("npm run lint", "") >= 0 && at("npm run prebuild", "") < 0);
    CHECK(at("pnpm run start", "web") > at("npm run dev", "") && at("pnpm run start", "web") < at("npm run build", ""));
    CHECK(at("npm run start", "node_modules/x") < 0);
    CHECK(at("dotnet run --project \"src/Misure\"", "") >= 0 && at("dotnet run --project \"src/Libreria\"", "") < 0 && at("dotnet build \"Misure.sln\"", "") > 0);
    CHECK(at("./verifica.ps1", "") > 0 && at("& \"./con spazio.cmd\"", "") > 0);
    CHECK(at("cargo build", "motore") > 0 && at("cargo run", "motore") < 0); // there is no program in it
    std::filesystem::remove_all(folder);
}
