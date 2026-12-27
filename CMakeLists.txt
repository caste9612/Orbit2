cmake_minimum_required(VERSION 3.25)
project(orbit2 LANGUAGES CXX RC)

# The framework: where it is, and the version this application was written against. (The same
# path is in CMakePresets.json and in celere.ps1: scripts/new-app.ps1 -Relink writes all three.)
include("celere/cmake/celere.cmake")
celere_requires(0.85)

# The application: app.cmake says what it is (name, title, version, icon, source files).
celere_add_app(.)

# Its tests, when it has some: its own files on the framework's test bench (tests/test.h), run by
# ./celere.ps1 build -Test. The code they test goes in a file of its own, not in main.cpp.
# celere_add_tests(orbit2_tests tests/test_orbit2.cpp)