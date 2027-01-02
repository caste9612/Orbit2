cmake_minimum_required(VERSION 3.25)
project(orbit2 LANGUAGES CXX RC)

# The framework: where it is, and the version this application was written against. (The same
# path is in CMakePresets.json and in celere.ps1: scripts/new-app.ps1 -Relink writes all three.)
include("celere/cmake/celere.cmake")
celere_requires(0.148.0)

# The application: app.cmake says what it is (name, title, version, icon, source files).
celere_add_app(.)

# Its tests, when it has some: its own files on the framework's test bench (celere/tests/test.h), run by
# ./celere.ps1 build -Test. The code they test goes in a file of its own, not in main.cpp.
celere_add_tests(orbit2_tests
    tests/test_claude_files.cpp
    tests/test_commit.cpp
    tests/test_days.cpp
    tests/test_graph.cpp
    tests/test_disk.cpp
    tests/test_first_orbit.cpp
    tests/test_git_news.cpp
    tests/test_inside.cpp
    tests/test_key_choices.cpp
    tests/test_layout.cpp
    tests/test_lines_in.cpp
    tests/test_html_place.cpp
    tests/test_link_path.cpp
    tests/test_notes.cpp
    tests/test_notices.cpp
    tests/test_palettes.cpp
    tests/test_patient.cpp
    tests/test_paste.cpp
    tests/test_runs.cpp
    tests/test_sent.cpp
    tests/test_cursors.cpp
    tests/test_session.cpp
    tests/test_shelf.cpp
    tests/test_site_address.cpp
    tests/test_stages.cpp
    tests/test_story.cpp
    tests/test_talk.cpp
    tests/test_telling.cpp
    tests/test_trial.cpp
    src/claude_files.cpp
    src/commit_rows.cpp
    src/days.cpp
    src/graph.cpp
    src/disk.cpp
    src/first_orbit.cpp
    src/git_news.cpp
    src/git_start.cpp
    src/inside.cpp
    src/key_choices.cpp
    src/layout.cpp
    src/html_place.cpp
    src/link_path.cpp
    src/notes.cpp
    src/notices.cpp
    src/palettes.cpp
    src/paste.cpp
    src/runs.cpp
    src/sent.cpp
    src/cursors.cpp
    src/session.cpp
    src/shelf.cpp
    src/site_address.cpp
    src/stages.cpp
    src/story.cpp
    src/talk.cpp
    src/telling.cpp
    src/trial.cpp
    src/wrote_line.cpp)
target_include_directories(orbit2_tests PRIVATE src)