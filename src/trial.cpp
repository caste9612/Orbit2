#include "trial.h"

#include "celere/core/text.h"

namespace orbit {
namespace {

// ---- the command -------------------------------------------------------------------------------------------------

constexpr const char* k_test_words = "test tests testing check checks verify verifica verifiche lint e2e golden typecheck clippy vet spec specs unittest unittests";
constexpr const char* k_build_words = "build rebuild compile";
// Programs that do nothing else, and those that do what they are told next.
constexpr const char* k_testers = "pytest ctest jest vitest mocha eslint mypy pyright phpunit rspec tox nox shellcheck";
constexpr const char* k_builders = "msbuild ninja make nmake tsc xcodebuild";
constexpr const char* k_runners = "npm pnpm yarn bun dotnet cargo go gradle gradlew mvn mvnw just task arduino-cli pio platformio ng nx turbo swift zig rake uv poetry composer bundle dart flutter ruff playwright";
constexpr const char* k_shells = "pwsh powershell bash sh cmd";
constexpr const char* k_languages = "python python3 py node deno";
constexpr const char* k_before = "sudo time timeout env call start pwsh powershell bash sh cmd npx bunx uvx nice";
constexpr const char* k_of_packages = "install add i remove uninstall update upgrade outdated list ls info why publish";
constexpr const char* k_scripts = ".ps1 .sh .cmd .bat .py .js .mjs .ts .exe";

bool one_of(Str word, Str list) {
    for (Str one; list.len;) {
        str_cut(list, ' ', &one, &list);
        if (str_same(word, one)) return true;
    }
    return false;
}

bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || static_cast<u8>(c) >= 0x80; }

// "orbit2_tests", "test:unit", "build-installer". `first`: only by how it begins, "phase3-build" is something else.
Tries by_parts(Str name, bool first) {
    Tries out = Tries::Nothing;
    for (usize i = 0; i < name.len;) {
        usize to = i;
        while (to < name.len && letter(name.ptr[to])) ++to;
        const Str part = str_part(name, i, to);
        if (part.len && one_of(part, k_test_words)) return Tries::Test;
        if (part.len && one_of(part, k_build_words)) out = Tries::Build;
        if (first) break;
        i = to + 1;
    }
    return out;
}

struct Program {
    Str name; // without its folder, and without the end that says it is a script
    bool script = false;
};
Program program_of(Str word) {
    Program p{path_name(word), str_begins(word, "./") || str_begins(word, ".\\")};
    const Str end = path_extension(p.name);
    if (end.len && one_of(end, k_scripts)) {
        p.name.len -= end.len;
        p.script = true;
    }
    return p;
}

constexpr u32 k_most_words = 24;

TrialCommand read_command(Str s, bool given);

// One command, without pipes and without others after it. `given`: to a shell, by another command.
TrialCommand simple_command(const Str* words, u32 count, bool given) {
    TrialCommand out;
    u32 at = 0;
    for (bool skipped = false, shell = false; at < count; ++at) {
        const Str w = words[at];
        if (shell && !given && str_find(w, " ") < w.len && words[at - 1].ptr[0] == '-' && str_has(words[at - 1], "c", Case::Any)) return read_command(w, true); // bash -lc "…"
        shell = shell || (one_of(program_of(w).name, k_shells) && !str_begins(w, "-"));
        if (count - at > 2 && w.ptr[0] == '$' && str_eq(words[at + 1], "=")) { // "$out = ./check.ps1"
            ++at;
            continue;
        }
        const usize set = str_find(w, "=");
        const bool variable = set < w.len && set > 0 && str_find(w, "/") > set && str_find(w, "\\") > set && w.ptr[0] != '-';
        if (one_of(program_of(w).name, k_before) && !program_of(w).script) skipped = true;
        else if (!variable && !(skipped && (w.ptr[0] == '-' || (w.ptr[0] == '/' && w.len == 2) || (w.ptr[0] >= '0' && w.ptr[0] <= '9')))) break;
    }
    if (at == count) return out;
    if (str_find(words[at], " ") < words[at].len && path_name(words[at]).len == words[at].len) return out; // words to be written, "--- build"
    const Program program = program_of(words[at]);
    Str said;
    if (program.script) out.what = by_parts(program.name, false);
    else if (one_of(program.name, k_testers)) out.what = Tries::Test;
    else if (one_of(program.name, k_builders)) out.what = Tries::Build;
    else if (one_of(program.name, k_test_words) && !str_same(program.name, "test")) out.what = Tries::Test; // ("test -f": of the shell)
    const bool language = one_of(program.name, k_languages), cmake = str_same(program.name, "cmake");
    if (out.what != Tries::Test && (program.script || language || cmake || out.what == Tries::Build || one_of(program.name, k_runners))) {
        u32 seen = 0;
        for (u32 i = at + 1; i < count && seen < 3; ++i) {
            const Str w = words[i];
            if (w.ptr[0] == '>' || w.ptr[0] == '<' || str_find(w, ">") < w.len) break;
            if (w.ptr[0] == '-') {
                const Str option = str_part(w, w.len > 1 && w.ptr[1] == '-' ? 2 : 1);
                if (cmake && str_same(option, "build")) out.what = Tries::Build;
                if ((program.script || language) && str_same(option, "test")) out.what = Tries::Test; // "build.ps1 release -Test"
                continue;
            }
            if (language && str_find(w, " ") < w.len) break; // a program written there
            if (cmake || str_find(w, " ") < w.len) continue;
            if (one_of(w, k_of_packages)) break; // "npm install jest"
            ++seen;
            const Program next = program_of(w);
            Tries found = Tries::Nothing;
            if (one_of(next.name, k_testers)) found = Tries::Test;
            else if (one_of(next.name, k_builders) && !next.script && path_name(w).len == w.len) found = Tries::Build;
            else if (next.script ? !program.script : path_name(w).len == w.len && !path_extension(w).len) found = by_parts(next.name, !next.script);
            if (found > out.what) {
                out.what = found;
                said = next.name;
            }
            if (found != Tries::Nothing || language) break; // of a language, only what it runs
        }
    }
    if (out.what == Tries::Nothing) return out;
    out.good_tells = out.bad_tells = true;
    if (said.len && language) format(out.name, sizeof(out.name), "%s", said);
    else if (said.len) format(out.name, sizeof(out.name), "%s %s", program.name, said);
    else format(out.name, sizeof(out.name), "%s", program.name);
    return out;
}

TrialCommand read_command(Str s, bool given) {
    TrialCommand out;
    Str words[k_most_words];
    u32 count = 0;
    bool open = false;     // a word goes on
    usize from = 0;
    Str until;             // the text for a program that begins at the next line, and the line it ends with
    char closes[4] = "";
    bool chained = false;  // what comes now runs only if what was before it went well
    const auto end_word = [&](usize to) {
        if (open && to > from && count < k_most_words) {
            Str w = str_part(s, from, to);
            if (w.len > 1 && (w.ptr[0] == '"' || w.ptr[0] == '\'') && w.ptr[w.len - 1] == w.ptr[0]) w = str_part(w, 1, w.len - 1);
            if (w.len && !str_eq(w, "&")) words[count++] = w;
        }
        open = false;
    };
    const auto end_command = [&](bool pipe, bool then) { // `then`: the next one runs only if this one went well
        if (!count) return;
        const TrialCommand one = simple_command(words, count, given);
        count = 0;
        if (one.what != Tries::Nothing && one.what >= out.what) {
            out = one;
            out.good_tells = one.good_tells && !pipe;
            out.bad_tells = one.bad_tells && !pipe && !chained; // else it may be of what was before, and this has not even begun
        } else { // something else, after it
            out.good_tells = out.good_tells && chained;
            out.bad_tells = false;
        }
        if (!pipe) chained = then; // what is after a pipe runs together with what is before it
    };
    for (usize i = 0; i < s.len; ++i) {
        const char c = s.ptr[i], next = i + 1 < s.len ? s.ptr[i + 1] : '\0';
        if (c == '\'' || c == '"') {
            if (!open) from = i, open = true;
            usize to = i + 1;
            while (to < s.len && s.ptr[to] != c) to += c == '"' && ((s.ptr[to] == '\\' || s.ptr[to] == '`') && to + 1 < s.len && s.ptr[to + 1] == '"') ? 2 : 1;
            i = min_of(to, s.len - 1);
        } else if (c == '@' && (next == '\'' || next == '"') && !open) { // @' ... '@
            format(closes, sizeof(closes), "\n%c@", next);
            i = min_of(str_find(s, closes, i + 2) + 2, s.len - 1);
        } else if (c == '<' && next == '<' && !(i + 2 < s.len && s.ptr[i + 2] == '<')) { // <<'END'
            end_word(i);
            usize at = i + 2;
            while (at < s.len && (s.ptr[at] == '-' || s.ptr[at] == ' ' || s.ptr[at] == '\'' || s.ptr[at] == '"')) ++at;
            usize to = at;
            while (to < s.len && (letter(s.ptr[to]) || s.ptr[to] == '_')) ++to;
            until = str_part(s, at, to);
            while (to < s.len && (s.ptr[to] == '\'' || s.ptr[to] == '"')) ++to;
            i = to - 1;
        } else if (c == '\n') {
            const bool goes_on = i && (s.ptr[i - 1] == '\\' || s.ptr[i - 1] == '`');
            end_word(goes_on ? i - 1 : i);
            if (!goes_on) end_command(false, false);
            while (until.len && i + 1 < s.len) { // what is given to the program is not a command
                Str rest = str_part(s, i + 1), line;
                usize length = str_find(rest, "\n");
                line = str_trim(str_part(rest, 0, length));
                i += min_of(length + 1, rest.len);
                if (str_eq(line, until)) until = {};
            }
            until = {};
        } else if (c == '|' && next != '|') {
            end_word(i);
            end_command(true, false);
        } else if (c == ';' || c == '(' || c == ')' || c == '{' || c == '}') {
            if (c != ';' && open) continue; // "$(…)" and "${…}" in the middle of a word
            end_word(i);
            end_command(false, false);
        } else if ((c == '&' && next == '&') || (c == '|' && next == '|')) {
            end_word(i);
            end_command(false, c == '&');
            ++i;
        } else if (c == '#' && !open) { // a remark
            while (i + 1 < s.len && s.ptr[i + 1] != '\n') ++i;
        } else if (c == ' ' || c == '\t' || c == '\r') {
            end_word(i);
        } else if (!open) {
            from = i;
            open = true;
        }
    }
    end_word(s.len);
    end_command(false, true);
    return out;
}

} // namespace

TrialCommand trial_command(Str command) { return read_command(command, false); }

// ---- what it wrote -----------------------------------------------------------------------------------------------

namespace {

struct Word {
    Str text;
    i64 number = -1;     // it is one
    char after = '\0';   // the sign that follows it at once, ':' or '=' or another
    bool apart = true;   // there is only space before it
};
constexpr u32 k_most_in_line = 48;

u32 words_in(Str line, Word (&out)[k_most_in_line]) {
    u32 count = 0;
    bool apart = true;
    for (usize i = 0; i < line.len && count < k_most_in_line;) {
        const char c = line.ptr[i];
        if (c == '\x1b') { // a color
            for (++i; i < line.len && !((line.ptr[i] >= 'a' && line.ptr[i] <= 'z') || (line.ptr[i] >= 'A' && line.ptr[i] <= 'Z')); ++i) {}
            ++i;
            continue;
        }
        if (!letter(c)) {
            if (c != ' ' && c != '\t' && c != '|') apart = false;
            ++i;
            continue;
        }
        usize to = i;
        const auto digit = [&](usize at) { return line.ptr[at] >= '0' && line.ptr[at] <= '9'; };
        const bool joined = i > 1 && digit(i) && digit(i - 2) && !letter(line.ptr[i - 1]) && line.ptr[i - 1] != ' '; // of an hour, of a version: it counts nothing
        i64 number = joined ? -1 : 0;
        for (; to < line.len && letter(line.ptr[to]); ++to) number = number >= 0 && number < 100000000 && line.ptr[to] >= '0' && line.ptr[to] <= '9' ? number * 10 + (line.ptr[to] - '0') : -1;
        out[count++] = {str_part(line, i, to), number, to < line.len ? line.ptr[to] : '\0', apart};
        apart = true;
        i = to;
    }
    return count;
}

constexpr const char* k_bad = "failed failure failures failing error errors errore errori fallito falliti fallite";
constexpr const char* k_good = "passed superato superati superata superate riuscito riusciti riuscita riuscite";

// How many the word at `at` is about: "3 failed", "2 tests failed", "Errori: 0"; less than zero, it does not say.
i64 how_many(const Word* words, u32 count, u32 at, u32 first) { // `first`: where what is counted begins, "Non superati"
    if ((words[at].after == ':' || words[at].after == '=') && at + 1 < count && words[at + 1].number >= 0) return words[at + 1].number;
    for (u32 back = 1; back <= 3 && back <= first; ++back) {
        if (!words[first - back + 1].apart) return -1;
        const Word& w = words[first - back];
        if (w.number >= 0) return w.number;
        if (one_of(w.text, k_bad) || one_of(w.text, k_good)) return -1;
    }
    return -1;
}

i32 verdict(Str line) { // 1: it went well; -1: it did not; 0: it does not say
    Word w[k_most_in_line];
    const u32 count = words_in(line, w);
    bool good = false;
    const auto is = [&](u32 i, const char* word) { return i < count && str_same(w[i].text, word); };
    for (u32 i = 0; i < count; ++i) {
        const Str text = w[i].text;
        const bool denied = i && is(i - 1, "non");
        if (one_of(text, k_bad) || (denied && one_of(text, k_good))) {
            const i64 many = how_many(w, count, i, denied ? i - 1 : i);
            if (many > 0) return -1;
            if (many == 0) {
                good = true;
            } else if (i && (is(i - 1, "no") || is(i - 1, "nessun"))) {
                good = true;
            } else if (w[i].after == '\'' || w[i].after == '"') { // "throw 'tests failed'": a program that is being read
            } else if (denied || str_eq(text, "FAILED") || (i && one_of(text, "failed") && one_of(w[i - 1].text, "build test tests command assertion compilation check step"))) {
                return -1;
            } else if (one_of(text, "error")) { // of a compiler: "a.cpp(12): error C2065", "error[E0308]", "error: it does not build"
                const bool begins = i == 0 || w[i - 1].after == ':' || !w[i].apart || one_of(w[i - 1].text, "fatal npm");
                const bool code = i + 1 < count && w[i + 1].text.len >= 3 && w[i + 1].text.ptr[0] >= 'A' && w[i + 1].text.ptr[0] <= 'Z' && w[i + 1].text.ptr[w[i + 1].text.len - 1] >= '0' && w[i + 1].text.ptr[w[i + 1].text.len - 1] <= '9';
                if ((begins && w[i].after == ':') || (begins && code) || (i && is(i - 1, "npm"))) return -1;
            }
        } else if (one_of(text, k_good)) {
            if (how_many(w, count, i, i) > 0 || (!str_same(text, "passed") && w[i].after == '!') || (i && is(i - 1, "compilazione"))) good = true;
            for (u32 back = 1; back <= 4 && back <= i; ++back) good = good || is(i - back, "all");
        } else if (str_eq(text, "FAIL") || str_same(text, "panicked") || (str_same(text, "Traceback") && is(i + 1, "most")) || (str_eq(text, "ERR") && i && is(i - 1, "npm"))) {
            return -1;
        } else if (i == 0 && str_same(text, "exit")) { // written by who gave the command: "exit 1"
            const u32 at = is(i + 1, "code") ? i + 2 : i + 1;
            if (at < count && w[at].number > 0) return -1;
        } else if (str_same(text, "stopped") && i && is(i - 1, "build")) {
            return -1;
        } else if (one_of(text, "succeeded successful completata") && i && one_of(w[i - 1].text, "build compilazione")) {
            good = true;
        } else if (str_same(text, "ok") && ((i == 0 && str_eq(text, "OK") && (count == 1 || is(1, "skipped"))) || (i && is(i - 1, "result")) || (i && is(i - 1, "all")))) {
            good = true;
        } else if (str_same(text, "work") && i && is(i - 1, "no") && is(i + 1, "to") && is(i + 2, "do")) {
            good = true;
        } else if (one_of(text, "issues problems problemi problema") && i && one_of(w[i - 1].text, "no nessun")) {
            good = true;
        } else if (str_same(text, "in") && i && is(i - 1, "built")) {
            good = true;
        } else if (i == 0 && str_same(text, "finished") && str_has(line, "target(s)")) {
            good = true;
        } else if (str_same(text, "matches")) {
            for (u32 back = 1; back <= 3 && back <= i; ++back) good = good || is(i - back, "every");
        }
    }
    return good ? 1 : 0;
}

} // namespace

Outcome trial_outcome(Str written, i32 code) {
    constexpr usize k_end = 12000; // how it went is said at the end
    if (written.len > k_end) {
        written = str_part(written, written.len - k_end);
        written = str_part(written, str_find(written, "\n"));
    }
    bool good = false;
    while (written.len) {
        const usize to = str_find(written, "\n");
        const i32 said = verdict(str_part(written, 0, to));
        if (said < 0) return Outcome::Failed;
        good = good || said > 0;
        written = str_part(written, to + 1);
    }
    return code > 0 ? Outcome::Failed : good || code == 0 ? Outcome::Passed : Outcome::Unknown;
}

} // namespace orbit
