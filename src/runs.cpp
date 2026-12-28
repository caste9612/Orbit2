#include "runs.h"

#include "trial.h"

#include "celere/core/arena.h"
#include "celere/core/json.h"
#include "celere/core/text.h"
#include "celere/platform/os.h"

#include <algorithm>
#include <cstring>

namespace orbit {
namespace {

bool read_entry(Str object, RunEntry* out, Arena* arena) {
    const Str name = json_string(object, "name", arena), command = json_string(object, "command", arena);
    Str folder = json_string(object, "cwd", arena);
    if (!str_trim(command).len || command.len >= sizeof(out->command) || folder.len >= sizeof(out->folder)) return false;
    *out = {};
    format(out->name, sizeof(out->name), "%s", str_first(name.len ? name : command, sizeof(out->name) - 1));
    format(out->command, sizeof(out->command), "%s", command);
    while (str_begins(folder, "./") || str_begins(folder, ".\\")) folder = str_part(folder, 2);
    while (folder.len && (folder.ptr[folder.len - 1] == '/' || folder.ptr[folder.len - 1] == '\\')) --folder.len;
    if (!str_eq(folder, ".")) format(out->folder, sizeof(out->folder), "%s", folder);
    for (char& c : out->folder)
        if (c == '\\') c = '/';
    for (char& c : out->name)
        if (c && static_cast<u8>(c) < 32) c = ' '; // it is on one line, wherever it is
    return true;
}

// The members of an object whose values are texts, one at each call: json_next is of arrays.
bool next_text(Str* rest, Str* name, Str* value) {
    const auto text = [&](Str* out) {
        while (rest->len && rest->ptr[0] != '"' && rest->ptr[0] != '}') *rest = str_part(*rest, 1);
        if (!rest->len || rest->ptr[0] != '"') return false;
        usize end = 1;
        while (end < rest->len && rest->ptr[end] != '"') end += rest->ptr[end] == '\\' ? 2 : 1;
        if (end >= rest->len) return false;
        *out = str_part(*rest, 1, end);
        *rest = str_part(*rest, end + 1);
        return true;
    };
    return text(name) && text(value);
}

// ---- what there is ----

struct Finding {
    Arena* arena;
    RunList* out;
    u32 rank[k_most_entries]; // the lower the first
};

void add(Finding* f, u32 rank, Str folder, Str name, Str command) {
    if (f->out->count == k_most_entries || !command.len || command.len >= sizeof(RunEntry::command) || folder.len >= sizeof(RunEntry::folder)) return;
    RunEntry& e = f->out->items[f->out->count];
    e = {};
    format(e.name, sizeof(e.name), "%s", str_first(name, sizeof(e.name) - 1));
    format(e.command, sizeof(e.command), "%s", command);
    format(e.folder, sizeof(e.folder), "%s", folder);
    for (u32 i = 0; i < f->out->count; ++i)
        if (run_same(f->out->items[i], e)) return;
    f->rank[f->out->count++] = rank * 8 + (folder.len ? 1u : 0u);
}

enum : u32 { k_goes, k_builds, k_tests, k_rest, k_scripts_rank };

// The words that begin something one stays to look at.
bool goes(Str name) {
    for (const char* const word : {"dev", "start", "serve", "run", "watch", "preview", "storybook"})
        if (str_begins(name, word, Case::Any)) return true;
    return false;
}
u32 rank_of(Str name, Str command) {
    if (goes(name)) return k_goes;
    const Tries what = trial_command(command).what;
    return what == Tries::Build ? k_builds : what == Tries::Test ? k_tests : k_rest;
}

bool has(const os::DirList& list, Str name) {
    for (u32 i = 0; i < list.count; ++i)
        if (!list.entries[i].is_dir && str_same(list.entries[i].name, name)) return true;
    return false;
}

Str text_of(Finding* f, Str folder, Str name) {
    Str text;
    if (!os::file_read(push_strf(f->arena, "%s/%s", folder, name).ptr, f->arena, &text) || text.len > CELERE_MB(2)) return {};
    return text;
}

void of_node(Finding* f, const os::DirList& list, Str whole, Str inside) {
    const char* const with = has(list, "pnpm-lock.yaml") ? "pnpm" : has(list, "yarn.lock") ? "yarn" : has(list, "bun.lock") || has(list, "bun.lockb") ? "bun" : "npm";
    Str scripts, name, value;
    if (!json_member(text_of(f, whole, "package.json"), "scripts", &scripts) || json_kind(scripts) != JsonKind::Object) return;
    for (Str rest = scripts; next_text(&rest, &name, &value);) {
        // Those that others call by themselves, before and after.
        if (str_begins(name, "pre") || str_begins(name, "post") || str_eq(name, "ng") || str_eq(name, "install") || str_find(name, "\\") < name.len) continue;
        const Str command = push_strf(f->arena, "%s run %s", with, name);
        u32 rank = rank_of(name, command);
        if (rank == k_rest) rank = trial_command(value).what == Tries::Test ? static_cast<u32>(k_tests) : static_cast<u32>(k_rest);
        add(f, rank, inside, name, command);
    }
}

// A program of .NET, and not a library: its project says so, or of what kind it is.
bool project_runs(Str text) {
    return str_has(text, "<OutputType>Exe", Case::Any) || str_has(text, "<OutputType>WinExe", Case::Any) || str_has(text, "Microsoft.NET.Sdk.Web\"", Case::Any) || str_has(text, "Microsoft.NET.Sdk.Worker\"", Case::Any);
}

void of_solution(Finding* f, Str whole, Str inside, Str file) {
    const Str text = text_of(f, whole, file);
    u32 seen = 0;
    for (usize at = 0; seen < 24;) { // both kinds of solution write the path of each project between quotes
        const usize end = str_find(text, ".csproj\"", at, Case::Any);
        if (end >= text.len) break;
        usize from = end;
        while (from && text.ptr[from - 1] != '"') --from;
        at = end + 1;
        ++seen;
        char project[260];
        format(project, sizeof(project), "%s.csproj", str_part(text, from, end));
        for (char& c : project)
            if (c == '\\') c = '/';
        if (!project_runs(text_of(f, whole, project))) continue;
        const Str folder = path_folder(project), name = path_name(project);
        add(f, k_goes, inside, str_part(name, 0, name.len - 7), folder.len ? push_strf(f->arena, "dotnet run --project \"%s\"", folder) : Str("dotnet run"));
    }
    if (!seen) return; // of C++: that is built by who has opened it
    add(f, k_builds, inside, "build", push_strf(f->arena, "dotnet build \"%s\"", file));
    add(f, k_tests, inside, "test", push_strf(f->arena, "dotnet test \"%s\"", file));
}

void look_in(Finding* f, Str repository, Str inside) {
    const Str whole = inside.len ? push_strf(f->arena, "%s/%s", repository, inside) : repository;
    const os::DirList list = os::dir_list(whole.ptr, f->arena);
    if (!list.ok) return;
    std::sort(list.entries, list.entries + list.count, [](const os::DirEntry& a, const os::DirEntry& b) { return str_order(a.name, b.name) < 0; });
    if (has(list, "package.json")) of_node(f, list, whole, inside);
    if (has(list, "Cargo.toml")) {
        const Str text = text_of(f, whole, "Cargo.toml");
        if (os::path_kind(push_strf(f->arena, "%s/src/main.rs", whole).ptr) == os::PathKind::File || str_has(text, "[[bin]]")) add(f, k_goes, inside, "run", "cargo run");
        add(f, k_builds, inside, "build", "cargo build");
        add(f, k_tests, inside, "test", "cargo test");
    }
    bool solution = false;
    for (u32 i = 0; i < list.count; ++i) {
        const Str name = list.entries[i].name, end = path_extension(name);
        if (list.entries[i].is_dir || (!str_same(end, ".sln") && !str_same(end, ".slnx"))) continue;
        of_solution(f, whole, inside, name);
        solution = true;
    }
    const bool environment = os::path_kind(push_strf(f->arena, "%s/.venv/Scripts/python.exe", whole).ptr) == os::PathKind::File;
    const char* const python = environment ? ".venv/Scripts/python.exe" : "python";
    u32 programs = 0;
    for (u32 i = 0; i < list.count; ++i) {
        const Str name = list.entries[i].name, end = path_extension(name);
        if (list.entries[i].is_dir) continue;
        const Str alone = str_part(name, 0, name.len - end.len);
        const bool spaced = str_find(name, " ") < name.len;
        if (!solution && str_same(end, ".csproj")) {
            if (project_runs(text_of(f, whole, name))) add(f, k_goes, inside, alone, "dotnet run");
            add(f, k_builds, inside, "build", "dotnet build");
        } else if (str_same(name, "manage.py")) {
            add(f, k_goes, inside, "runserver", push_strf(f->arena, "%s manage.py runserver", python));
        } else if (str_same(end, ".py") && !str_begins(name, "_") && !str_same(name, "setup.py") && !str_same(name, "conftest.py") && programs < 6) {
            ++programs;
            const bool first = str_same(name, "main.py") || str_same(name, "app.py");
            add(f, first ? static_cast<u32>(k_goes) : rank_of(alone, {}) == k_goes ? static_cast<u32>(k_goes) : static_cast<u32>(k_scripts_rank), inside, alone, push_strf(f->arena, spaced ? "%s \"%s\"" : "%s %s", python, name));
        } else if (str_same(name, "celere.ps1")) { // an application of this framework
            add(f, k_goes, inside, "run", "./celere.ps1 build release -Run");
            add(f, k_tests, inside, "check", "./celere.ps1 check");
        } else if (str_same(end, ".ps1") || str_same(end, ".cmd") || str_same(end, ".bat")) {
            const Str command = push_strf(f->arena, spaced ? "& \"./%s\"" : "./%s", name);
            const u32 rank = rank_of(alone, command);
            add(f, rank == k_rest ? static_cast<u32>(k_scripts_rank) : rank, inside, alone, command);
        }
    }
    if (has(list, "go.mod")) {
        if (has(list, "main.go")) add(f, k_goes, inside, "run", "go run .");
        add(f, k_builds, inside, "build", "go build ./...");
        add(f, k_tests, inside, "test", "go test ./...");
    }
    if (has(list, "pytest.ini") || has(list, "conftest.py") || str_has(text_of(f, whole, has(list, "pyproject.toml") ? Str("pyproject.toml") : Str("?")), "[tool.pytest"))
        add(f, k_tests, inside, "pytest", push_strf(f->arena, "%s -m pytest", python));
    if (has(list, "platformio.ini")) {
        add(f, k_builds, inside, "build", "pio run");
        add(f, k_goes, inside, "upload", "pio run -t upload");
        add(f, k_goes, inside, "monitor", "pio device monitor");
    }
    if (has(list, "sketch.yaml") && str_has(text_of(f, whole, "sketch.yaml"), "default_fqbn")) {
        add(f, k_builds, inside, "compile", "arduino-cli compile");
        add(f, k_goes, inside, "upload", "arduino-cli compile --upload");
    }
    if (has(list, "compose.yaml") || has(list, "compose.yml") || has(list, "docker-compose.yml") || has(list, "docker-compose.yaml")) add(f, k_goes, inside, "compose", "docker compose up");
    if (has(list, "Makefile")) add(f, k_builds, inside, "make", "make");
}

} // namespace

bool run_folder_inside(Str folder) {
    if (str_find(folder, ":") < folder.len || str_begins(folder, "/") || str_begins(folder, "\\")) return false;
    for (Str rest = folder, part; rest.len;) {
        str_cut(rest, '/', &part, &rest);
        if (str_eq(part, "..")) return false;
    }
    return true;
}

void runs_read(Str text, RunList* out) {
    Scratch scratch;
    out->there = true;
    out->broken = false;
    Str list, element;
    text = str_trim(text);
    if (str_begins(text, "\xEF\xBB\xBF")) text = str_part(text, 3);
    if (!text.len) {
        out->count = 0;
        return;
    }
    // Whether it is JSON at all is seen by looking for what is not there: json_member stops at what it does not understand.
    if (text.ptr[0] != '{' || text.ptr[text.len - 1] != '}' || (!json_member(text, "configurations", &list) && str_has(text, "\"configurations\""))) {
        out->broken = true;
        return;
    }
    out->count = 0;
    while (out->count < k_most_entries && json_next(&list, &element))
        if (json_kind(element) == JsonKind::Object && read_entry(element, &out->items[out->count], scratch.arena)) ++out->count;
}

Str runs_write(const RunList& list, Str before, Arena* arena) {
    const usize room = CELERE_KB(4) + before.len + static_cast<usize>(list.count) * (sizeof(RunEntry) * 6 + 80);
    char* text = static_cast<char*>(arena_push(arena, room, 1));
    usize len = 0;
    const auto put = [&](Str s) {
        std::memcpy(text + len, s.ptr, s.len); // (there is room for all of it: `room`)
        len += s.len;
    };
    Str old;
    const bool within = json_member(before, "configurations", &old) && json_kind(old) == JsonKind::Array;
    if (within) put(Str(before.ptr, static_cast<usize>(old.ptr - before.ptr)));
    else put("{\n  \"configurations\": ");
    put(list.count ? Str("[\n") : Str("["));
    for (u32 i = 0; i < list.count; ++i) {
        const RunEntry& e = list.items[i];
        put("    ");
        Str as_it_was, element;
        for (Str rest = within ? old : Str(); !as_it_was.len && json_next(&rest, &element);) {
            RunEntry was;
            Scratch scratch(arena);
            if (json_kind(element) == JsonKind::Object && read_entry(element, &was, scratch.arena) && run_same(was, e) && str_eq(was.name, e.name)) as_it_was = element;
        }
        if (as_it_was.len) {
            put(as_it_was);
        } else {
            Scratch scratch(arena);
            const auto quoted = [&](Str s) {
                Json j = json_begin(scratch.arena, s.len * 6 + 16);
                json_string(&j, s);
                put(json_text(j));
            };
            put("{ \"name\": ");
            quoted(e.name);
            put(", \"command\": ");
            quoted(e.command);
            put(", \"cwd\": ");
            quoted(e.folder[0] ? Str(e.folder) : Str("."));
            put(" }");
        }
        put(i + 1 < list.count ? Str(",\n") : Str("\n"));
    }
    put(list.count ? Str("  ]") : Str("]"));
    if (within) put(str_part(before, static_cast<usize>(old.ptr - before.ptr) + old.len));
    else put("\n}\n");
    return Str(text, len);
}

void runs_find(const char* repository, RunList* out) {
    Scratch scratch;
    out->count = 0; // (it is too large to be made on the stack)
    out->there = out->broken = false;
    Finding f{scratch.arena, out, {}};
    look_in(&f, repository, {});
    const os::DirList list = os::dir_list(repository, scratch.arena);
    u32 looked = 0;
    for (u32 i = 0; i < list.count && looked < 40; ++i) {
        const Str name = list.entries[i].name;
        if (!list.entries[i].is_dir || str_begins(name, ".")) continue;
        bool others = false; // what is there was not written here
        for (const char* const not_ours : {"node_modules", "bin", "obj", "target", "build", "dist", "out", "venv", "vendor", "packages", "third_party", "celere"}) others = others || str_same(name, not_ours);
        if (others || os::path_kind(push_strf(scratch.arena, "%s/%s/.git", repository, name).ptr) != os::PathKind::None) continue; // (or it is another repository)
        ++looked;
        look_in(&f, repository, name);
    }
    u32 order[k_most_entries];
    for (u32 i = 0; i < out->count; ++i) order[i] = i;
    std::stable_sort(order, order + out->count, [&](u32 a, u32 b) { return f.rank[a] < f.rank[b]; });
    RunList* sorted = push_new<RunList>(scratch.arena);
    for (u32 i = 0; i < out->count; ++i) sorted->items[i] = out->items[order[i]];
    sorted->count = out->count;
    *out = *sorted;
}

} // namespace orbit
