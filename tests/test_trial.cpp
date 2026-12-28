#include "trial.h"

#include "test.h"

#include "celere/core/arena.h"

using namespace celere;
using namespace orbit;

namespace {
bool is(const char* command, Tries what, const char* name, bool good, bool bad) {
    const TrialCommand c = trial_command(command);
    const bool same = c.what == what && str_eq(c.name, name) && c.good_tells == good && c.bad_tells == bad;
    if (!same) std::printf("  %s -> %d '%s' %d %d\n", command, static_cast<int>(c.what), c.name, c.good_tells, c.bad_tells);
    return same;
}
bool nothing(const char* command) { return is(command, Tries::Nothing, "", false, false); }
bool ends(const char* written, Outcome how, i32 code = -1) {
    const Outcome o = trial_outcome(written, code);
    if (o != how) std::printf("  %s -> %d\n", written, static_cast<int>(o));
    return o == how;
}
} // namespace

TEST(trial_knows_the_commands_that_try) {
    CHECK(is("./celere.ps1 check", Tries::Test, "celere check", true, true));
    CHECK(is("npm test", Tries::Test, "npm test", true, true) && is("npm run test:unit", Tries::Test, "npm test:unit", true, true));
    CHECK(is("dotnet test src/Prove.csproj --nologo", Tries::Test, "dotnet test", true, true) && is("cargo build --release", Tries::Build, "cargo build", true, true));
    CHECK(is("pytest -q", Tries::Test, "pytest", true, true) && is("python -m pytest tests/", Tries::Test, "pytest", true, true) && is("uv run pytest", Tries::Test, "uv pytest", true, true));
    CHECK(is("python tests/test_uno.py -v", Tries::Test, "test_uno", true, true) && is("node --test", Tries::Test, "node", true, true));
    CHECK(is(".\\build\\debug\\orbit2_tests.exe talk", Tries::Test, "orbit2_tests", true, true));
    CHECK(is("cmake --build build --config Release", Tries::Build, "cmake", true, true) && is("ninja -C build", Tries::Build, "ninja", true, true) && is("make test", Tries::Test, "make test", true, true));
    CHECK(is("./build.ps1 release", Tries::Build, "build", true, true) && is("./build.ps1 release -Test", Tries::Test, "build", true, true));
    CHECK(is("\"D:\\Un posto\\check.ps1\" -Quick", Tries::Test, "check", true, true) && is("CI=1 DIR=/tmp/a npm run build", Tries::Build, "npm build", true, true));
    CHECK(is("& pwsh -NoProfile -File .\\celere.ps1 golden *> \"$sp\\a.txt\"", Tries::Test, "celere golden", true, true));
    CHECK(is("bash -lc \"cd a && npm test\"", Tries::Test, "npm test", true, false) && is("pwsh -NoProfile -Command \"./celere.ps1 check 2>&1 | Select-Object -Last 3\"", Tries::Test, "celere check", false, false));
    CHECK(is("npx playwright test --headed", Tries::Test, "playwright test", true, true) && is("ruff check .", Tries::Test, "ruff check", true, true));
    CHECK(is("$r = ./scripts/check.ps1 -Quick", Tries::Test, "check", true, true) && is("timeout 60 ./e2e.sh", Tries::Test, "e2e", true, true));
}

TEST(trial_is_not_what_only_speaks_of_one) {
    CHECK(nothing("") && nothing("git commit -m \"check the tests\"") && nothing("cat tests/test_uno.py") && nothing("grep -rn test src") && nothing("ls build"));
    CHECK(nothing("test -f a.txt && echo c'e") && nothing("npm install --save-dev jest") && nothing("npx playwright install") && nothing("\"--- the build\"; ls") && nothing("./move.ps1 fase3-build") && nothing("Set-Content a.txt \"`\"; ./check.ps1\"") && nothing("npm run dev") && nothing("just commit \"the tests pass\""));
    CHECK(nothing("python -c \"import check; check.test()\"") && nothing("cd build && ls") && nothing("rm -rf build") && nothing("# ./check.ps1") && nothing("echo './check.ps1'"));
    CHECK(nothing("python - <<'E'\nmake test\n./check.sh\nE\nls") && nothing("git commit -F - <<EOF\nnpm test\nEOF") && nothing("$t = @'\nnpm test\nit's 'here\n'@\nSet-Content a.txt $t"));
    CHECK(nothing("'") && nothing("\"") && nothing("<<") && nothing("@'") && nothing("&&||;|") && nothing("(((") && nothing("\\"));
}

TEST(trial_knows_whose_the_exit_code_is) {
    CHECK(is("./celere.ps1 check | tail -5", Tries::Test, "celere check", false, false) && is("dotnet build 2>&1 | grep error; ls", Tries::Build, "dotnet build", false, false));
    CHECK(is("npm test; git status", Tries::Test, "npm test", false, false) && is("npm test || true", Tries::Test, "npm test", false, false));
    CHECK(is("npm test && git add -A && git log | head", Tries::Test, "npm test", true, false)); // it got there: they had passed
    CHECK(is("npm test && git add -A; ls", Tries::Test, "npm test", false, false));
    CHECK(is("cd web && npm test", Tries::Test, "npm test", true, false)); // else there may be no such folder
    CHECK(is("cd web; npm test\n", Tries::Test, "npm test", true, true));
    CHECK(is("npm run build && npm test", Tries::Test, "npm test", true, false) && is("npm test && npm run build", Tries::Test, "npm test", true, false)); // the tests, of the two
    CHECK(is("python edit.py <<'E'\nx | y\nE\n./celere.ps1 check", Tries::Test, "celere check", true, true));
    CHECK(is("npm run lint &&\n  npm test", Tries::Test, "npm test", true, false) && is("dotnet test \\\n  --nologo", Tries::Test, "dotnet test", true, true));
}

TEST(trial_reads_how_it_ended) {
    // Of the tools of every day, as they write it.
    CHECK(ends("check: all 8 steps passed in 23 s", Outcome::Passed) && ends("81 tests passed", Outcome::Passed) && ends("all passed", Outcome::Passed));
    CHECK(ends("Superato!     - Non superati:     0. Superati:    12. Ignorati:     0. Totale: 12", Outcome::Passed));
    CHECK(ends("Non superato! - Non superati:     1. Superati:    11. Ignorati:     0.", Outcome::Failed));
    CHECK(ends("Passed!  - Failed:     0, Passed:    12, Skipped:     0", Outcome::Passed) && ends("Failed!  - Failed:     2, Passed:    10", Outcome::Failed));
    CHECK(ends("Compilazione completata.\n    Avvisi: 0\n    Errori: 0", Outcome::Passed) && ends("    3 Avvisi\n    2 Errori", Outcome::Failed) && ends("    0 Warning(s)\n    0 Error(s)", Outcome::Passed));
    CHECK(ends("test result: ok. 12 passed; 0 failed; 0 ignored", Outcome::Passed) && ends("test result: FAILED. 11 passed; 1 failed", Outcome::Failed));
    CHECK(ends("    Finished `dev` profile [unoptimized] target(s) in 0.4s", Outcome::Passed) && ends("error[E0308]: mismatched types", Outcome::Failed) && ends("error: could not compile `a`", Outcome::Failed));
    CHECK(ends("===== 12 passed in 0.31s =====", Outcome::Passed) && ends("===== 1 failed, 11 passed in 0.31s =====", Outcome::Failed) && ends("Ran 3 tests\n\nOK", Outcome::Passed) && ends("FAILED (failures=1)", Outcome::Failed));
    CHECK(ends(" Tests  12 passed (12)", Outcome::Passed) && ends(" Tests  2 failed | 10 passed (12)", Outcome::Failed) && ends("npm error code ELIFECYCLE", Outcome::Failed));
    CHECK(ends("a.cpp(12): error C2065: 'x': undeclared", Outcome::Failed) && ends("a.cpp:12:5: error: no", Outcome::Failed) && ends("src/a.ts(3,1): error TS2304: no", Outcome::Failed) && ends("LINK : fatal error LNK1104: a", Outcome::Failed));
    CHECK(ends("ninja: build stopped: subcommand failed.", Outcome::Failed) && ends("ninja: no work to do.", Outcome::Passed) && ends("BUILD SUCCESSFUL in 3s", Outcome::Passed) && ends("Build FAILED.", Outcome::Failed));
    CHECK(ends("Traceback (most recent call last):", Outcome::Failed) && ends("\x1b[32m3 passed\x1b[0m", Outcome::Passed) && ends("golden: every scene matches its approved picture (106)", Outcome::Passed));
    CHECK(ends("tests passed\nexit 1", Outcome::Failed) && ends("exit code 3", Outcome::Failed) && ends("exit: 2", Outcome::Failed));
    CHECK(ends("  non riuscito: 4\n  riuscito: 12", Outcome::Failed) && ends("  non riuscito: 0\n  riuscito: 12", Outcome::Passed) && ends("Compilazione non riuscita.", Outcome::Failed) && ends("Compilazione riuscita", Outcome::Passed));
}

TEST(trial_says_when_it_cannot_be_told) {
    CHECK(ends("", Outcome::Unknown) && ends("[27/28] Linking CXX executable orbit2_tests.exe", Outcome::Unknown) && ends("exit 0", Outcome::Unknown));
    CHECK(ends("src/error.cpp\nfailed_builds.txt", Outcome::Unknown) && ends("10:05:00 error handler ready", Outcome::Unknown) && ends("What to do when one of them failed", Outcome::Unknown));
    CHECK(ends("if (!$ok) { throw 'tests failed' }", Outcome::Unknown) && ends("a panic ends with exit code 3", Outcome::Unknown));
    CHECK(ends("0 tests passed", Outcome::Unknown) && ends("warning: 3 lines", Outcome::Unknown));
    CHECK(ends("", Outcome::Passed, 0) && ends("", Outcome::Failed, 2) && ends("12 passed", Outcome::Failed, 1) && ends("1 failed", Outcome::Failed, 0));
    Scratch scratch;
    constexpr usize k_room = 20000;
    char* lines = push_array<char>(scratch.arena, k_room); // of a long text the end counts
    usize n = format(lines, k_room, "3 failed\n");
    while (n < 15000) n += format(lines + n, k_room - n, "a line that says nothing\n");
    format(lines + n, k_room - n, "12 passed");
    CHECK(ends(lines, Outcome::Passed));
}
