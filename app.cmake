# Everything that identifies this application, in one place. The build turns it into the name of
# the executable, its icon, its version information (the Details tab in Explorer) and the
# CELERE_APP_TITLE / CELERE_APP_VERSION constants that main.cpp can use.

set(APP_NAME    "orbit2")       # name of the .exe and of the build target: lower case, no spaces
set(APP_TITLE   "Orbit 2")    # window title and product name
set(APP_VERSION "0.41.0")     # major.minor.patch
set(APP_COMPANY "")
set(APP_ICON    "${CMAKE_CURRENT_LIST_DIR}/assets/orbit2.ico")
# The name the taskbar knows the application by, "Company.Product", never shown: its windows and its
# shortcut are one thing also if the program moves to another folder. To be chosen before it is
# given to anyone, and not changed after: a program pinned to the taskbar is found again by it.
# Empty: the system goes by the path of the file.
set(APP_ID      "Celere.orbit2")

# Source files, relative to this folder. Files that need a specific instruction set go in
# APP_AVX2_SOURCES: they are compiled with /arch:AVX2 and must only be reached after a run-time
# check (docs/prestazioni.md).
set(APP_SOURCES
    src/main.cpp
    src/runs.cpp
    src/running.cpp
    src/run_page.cpp
    src/settings.cpp
    src/commands.cpp
    src/key_choices.cpp
    src/keys_page.cpp
    src/palettes.cpp
    src/theme_page.cpp
    src/cursors.cpp
    src/cursor_page.cpp
    src/notices.cpp
    src/notices_page.cpp
    src/notifying.cpp
    src/updating.cpp
    src/map_page.cpp
    src/page.cpp
    src/past.cpp
    src/past_page.cpp
    src/link_path.cpp
    src/arranging.cpp
    src/away.cpp
    src/beside.cpp
    src/chats.cpp
    src/claude_files.cpp
    src/open_ones.cpp
    src/clock.cpp
    src/commit.cpp
    src/commit_page.cpp
    src/commit_rows.cpp
    src/days.cpp
    src/disk.cpp
    src/explorer.cpp
    src/files.cpp
    src/find.cpp
    src/first_orbit.cpp
    src/from_orbit.cpp
    src/found.cpp
    src/git_hands.cpp
    src/git_log.cpp
    src/graph.cpp
    src/git_news.cpp
    src/git_signs.cpp
    src/git_start.cpp
    src/home.cpp
    src/html.cpp
    src/html_place.cpp
    src/inside.cpp
    src/layout.cpp
    src/lettering.cpp
    src/notes.cpp
    src/paste.cpp
    src/reading.cpp
    src/reading_page.cpp
    src/resume.cpp
    src/scene.cpp
    src/sent.cpp
    src/session.cpp
    src/shelf.cpp
    src/shelving.cpp
    src/sheets.cpp
    src/signs.cpp
    src/site_address.cpp
    src/spaces.cpp
    src/stages.cpp
    src/story.cpp
    src/talk.cpp
    src/telling.cpp
    src/trial.cpp
    src/tree_work.cpp
    src/wrote.cpp
    src/wrote_line.cpp)
set(APP_AVX2_SOURCES)
set(APP_AVX512_SOURCES) # the same for AVX-512 (/arch:AVX512): reached only where cpu_info().avx512 says so
# Compute shaders for the graphics card (Direct3D 11, any card): "file.hlsl:entry" for each
# entry point. The build compiles each into a header, <APP_NAME>_<entry>.h, holding the array
# g_<APP_NAME>_<entry> to give to gfx::compute_create (docs/prestazioni.md).
set(APP_COMPUTE_SHADERS)
# The light runtime, for who wants a smaller program: ON, and the release build does without
# what the C library prepares for the arguments of main, for its streams (printf, fopen) and for
# the names of types (28 KB less). It is not for an application that uses the streams (the linker
# says "already defined in libucrt"), and is never applied together with CUDA kernels. Left OFF,
# the program is an ordinary one and may use all of the C and C++ library. See docs/applicazione.md.
set(APP_LIGHT_RUNTIME OFF)
# CUDA kernels (.cu): part of the build only where the CUDA Toolkit is installed. The code that
# calls them goes inside #if CELERE_HAS_CUDA and always has a CPU path to fall back on.
set(APP_CUDA_SOURCES)
# The installer: ON, and the build also makes <APP_NAME>-setup.exe, the program that installs
# this one for one user, with no rights asked, and takes it away again; ./celere.ps1 installer
# then puts the application inside it and tries it out (docs/applicazione.md). What it offers
# beyond the program, the menu and the entry that uninstalls it:
#   APP_DESCRIPTION  a few words after the version: "un editor di testo per note e codice"
#   APP_FILE_TYPES   the kinds of file the program opens, to be offered for in "Open with": .txt .md
#   APP_OPEN_WITH    ON for a program that opens any file: "Apri con <title>" on every file
# (A program that is given a file finds it in app::arguments.)
set(APP_SETUP ON)
set(APP_DESCRIPTION "i repository e le chat di Claude Code, affiancate")
set(APP_FILE_TYPES)
set(APP_OPEN_WITH OFF)
# Files of its own that go next to the program, in the package and in the installer: names of
# files the application's build puts next to the executable (a library, say). Usually none.
set(APP_FILES)
# The notices of Windows (celere/app/notices.h), for who is in another program: Windows takes them only from a copy that is installed.
set(APP_NOTICES ON)
# An installed copy brings itself up to date from here (docs/applicazione.md of the framework): the files of the latest release, signed with
# this key, whose private part is with who publishes them. Without a key nothing is looked for.
set(APP_UPDATE_KEY "cbed710dde9c223af09afc518ccaef2d3864e9cb0170b5e5181f4b8b9598de728556051773aa424d444f7c947ed3397174d1aab9b93973d36ec506eab85462b9")
if(APP_UPDATE_KEY)
    set(APP_UPDATES "https://github.com/caste9612/Orbit2/releases/latest/download")
endif()
# The web panel, an experiment (docs/web.md): ON for an application with a web page in its window.
set(APP_WEB ON)
