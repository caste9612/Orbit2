#include "scene.h"

#include "inside.h"
#include "html.h"

#include "clock.h"
#include "reading.h"
#include "notifying.h"
#include "resume.h"
#include "from_orbit.h"
#include "updating.h"

#include <initializer_list>

namespace orbit {
namespace {

constexpr const char* k_asked = "\x1b[?25l\x1b[H\x1b[2J\x1b[48;5;237m\x1b[38;5;250m > Aggiungi un tema chiaro alla barra. \x1b[0m\r\n\r\n"
                                "\x1b[1m\xE2\x97\x8F\x1b[0m Va bene. Preparo i colori chiari, poi li collego\r\n  alle impostazioni.\r\n\r\n"
                                "\x1b[32m\xE2\x97\x8F\x1b[0m \x1b[1mWrite\x1b[0m(src/tema_chiaro.h)\r\n  \xE2\x8E\xBF  Wrote 24 lines\r\n\r\n";
constexpr const char* k_works = "\x1b[38;5;173m\xE2\x9C\xBB Scrivo i colori\xE2\x80\xA6 (32s)\x1b[0m\r\n\r\n";
constexpr const char* k_done = "\x1b[1m\xE2\x97\x8F\x1b[0m Il tema chiaro funziona. Si sceglie dalle\r\n  impostazioni.\r\n\r\n"
                               "  La barra deve seguire il tema di Windows?\r\n\r\n";
constexpr const char* k_finished = "\x1b[1m\xE2\x97\x8F\x1b[0m Il tema chiaro funziona. Si sceglie dalle\r\n  impostazioni.\r\n\r\n";
constexpr const char* k_clock_asked = "\x1b[?25l\x1b[H\x1b[2J\x1b[48;5;237m\x1b[38;5;250m > Metti i secondi nell'orologio. \x1b[0m\r\n\r\n"
                                      "\x1b[32m\xE2\x97\x8F\x1b[0m \x1b[1mUpdate\x1b[0m(src/barra.cpp)\r\n  \xE2\x8E\xBF  Added 12 lines, removed 4 lines\r\n\r\n";
constexpr const char* k_clock_finished = "\x1b[1m\xE2\x97\x8F\x1b[0m L'orologio ha i secondi, e si tolgono dalle\r\n  impostazioni.\r\n\r\n";
constexpr const char* k_clock_done = "\x1b[1m\xE2\x97\x8F\x1b[0m L'orologio ha i secondi, e si tolgono dalle\r\n  impostazioni.\r\n\r\n"
                                     "  Li faccio lampeggiare quando parte un timer?\r\n\r\n";
constexpr const char* k_clock_cut = "\x1b[?25l\x1b[H\x1b[2J\x1b[48;5;237m\x1b[38;5;250m > Metti i secondi nell'orologio, e fai in modo che si \x1b[0m\r\n\x1b[48;5;237m\x1b[38;5;250m   possano togliere dalle impostazioni. \x1b[0m\r\n\r\n"
                                    "\x1b[32m\xE2\x97\x8F\x1b[0m \x1b[1mUpdate\x1b[0m(src/barra.cpp)\r\n  \xE2\x8E\xBF  Added 12 lines, removed 4 lines\r\n\r\n"
                                    "\x1b[90m\xE2\x97\x8F\x1b[0m \x1b[1mPowerShell\x1b[0m(Tutte le verifiche della barra)\r\n\r\n";
constexpr const char* k_prompt = "\x1b[38;5;244m\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\x1b[0m\r\n> \x1b[?25h";

constexpr const char* k_shell = "\x1b[?25l\x1b[H\x1b[2J\x1b[34mLedge\x1b[0m \x1b[35mmain\x1b[0m \x1b[32m\xE2\x9D\xAF\x1b[0m git log --oneline -3\r\n\x1b[33m9f31c2a\x1b[0m Volume: una riga per dispositivo\r\n"
                                "\x1b[33m51d07be\x1b[0m Due monitor, una barra ciascuno\r\n\x1b[33mc80e914\x1b[0m Orologio con la data\r\n\x1b[34mLedge\x1b[0m \x1b[35mmain\x1b[0m \x1b[32m\xE2\x9D\xAF\x1b[0m \x1b[?25h";

// A shell in which there has been a lot to read. With `up_to` less than all of it, it is still at work.
void feed_long(term::Terminal* t, u32 up_to = 126) {
    constexpr const char* k_files[] = {"barra", "orologio", "volume", "monitor", "impostazioni", "tema", "tema_chiaro", "pannelli/volume", "pannelli/orologio"};
    term::terminal_feed(t, "\x1b[?25l\x1b[H\x1b[2J\x1b[34mLedge\x1b[0m \x1b[35mmain\x1b[0m \x1b[32m\xE2\x9D\xAF\x1b[0m ./celere.ps1 build release -Test\r\n");
    for (u32 i = 0; i < up_to; ++i) {
        char line[200];
        const usize length = format(line, sizeof(line), "\x1b[90m[%u/126]\x1b[0m Building CXX object %s.cpp.obj\r\n", i + 1, k_files[i % CELERE_ARRAY_COUNT(k_files)]);
        term::terminal_feed(t, Str(line, length));
        if (i % 40 == 17) term::terminal_feed(t, "\x1b[33msrc/tema.cpp(12): warning: la variabile 'tema' non \xC3\xA8 usata\x1b[0m\r\n");
    }
    if (up_to < 126) return;
    term::terminal_feed(t, "\r\n\x1b[32m48 test passati\x1b[0m in 2,1 s\r\n\x1b[34mLedge\x1b[0m \x1b[35mmain\x1b[0m \x1b[32m\xE2\x9D\xAF\x1b[0m \x1b[?25h");
}

// A shell with its commands, one by one, as it says them (OSC 133): one that failed after a lot to read, and one that runs.
void feed_commands(term::Terminal* t) {
    constexpr struct {
        const char* command;
        const char* output;
        f64 lasts;
        i32 code; // -1: it runs
    } k_given[] = {
        {"git pull", "Updating 4c1e0aa..9b27d10\r\nFast-forward\r\n src/tema.cpp   | 14 \x1b[32m+++++++++++\x1b[31m---\x1b[0m\r\n src/volume.cpp |  3 \x1b[32m+++\x1b[0m\r\n 2 files changed, 14 insertions(+), 3 deletions(-)\r\n", 1.2, 0},
        {"./celere.ps1 build release -Test", nullptr, 8.4, 1},
        {"code src/tema.cpp", "", 0.3, 0},
        {"./celere.ps1 build release -Test", "\x1b[90m[2/2]\x1b[0m Linking CXX executable ledge.exe\r\n\x1b[32m48 test passati\x1b[0m\r\n", 3.1, 0},
        {"./celere.ps1 golden", "golden: 31 schermate su 84\r\n", 12, -1},
    };
    const auto feed = [t](const char* text) { term::terminal_feed(t, text); };
    const auto clock = [t](f64 seconds) {
        term::screen_clock(term::terminal_lock(t), seconds);
        term::terminal_unlock(t);
    };
    f64 now = 0;
    feed("\x1b[H\x1b[2J");
    for (const auto& one : k_given) {
        clock(now);
        feed("\x1b]133;A\x1b\\\x1b[34mLedge\x1b[0m \x1b[35mmain\x1b[0m \x1b[32m\xE2\x9D\xAF\x1b[0m \x1b]133;B\x1b\\");
        feed(one.command);
        feed("\r\n\x1b]133;C\x1b\\");
        if (one.output) feed(one.output);
        for (u32 i = 0; !one.output && i < 34; ++i) {
            char line[200];
            format(line, sizeof(line), "\x1b[90m[%u/34]\x1b[0m Building CXX object %s.cpp.obj\r\n", i + 1, (i % 3) != 0 ? "volume" : "tema");
            feed(i == 21 ? "\x1b[31msrc/tema.cpp(12): error: 'colore_di' non \xC3\xA8 dichiarato\x1b[0m\r\n" : line);
        }
        now += one.lasts;
        clock(now);
        if (one.code < 0) break;
        char ends[32];
        format(ends, sizeof(ends), "\x1b]133;D;%d\x1b\\", one.code);
        feed(ends);
    }
}

// Terminals in which other agents work: each says how it is in its own way of drawing, and to the terminal with a status.
struct AnAgent {
    const char* running;
    const char* screen;
    const char* says;
    i64 ago;
};
constexpr AnAgent k_agents[] = {
    {"codex",
     "\x1b[34mLedge\x1b[0m \x1b[35mmain\x1b[0m \x1b[32m\xE2\x9D\xAF\x1b[0m codex\r\n\r\n\x1b[48;5;237m \xE2\x80\xBA Riscrivi le prove del tema, una per colore. \x1b[0m\r\n\r\n"
     "\x1b[2m\xE2\x80\xA2\x1b[0m Letti \x1b[36mtests/test_tema.cpp\x1b[0m e \x1b[36msrc/tema.cpp\x1b[0m\r\n\x1b[2m\xE2\x80\xA2\x1b[0m Scritte 9 prove su 14\r\n\r\n\x1b[1m\xE2\x80\xA2 Riscrive le prove del tema\x1b[0m \x1b[2m(3m 14s)\x1b[0m\r\n",
     "\x1b]7501;state=working:app=codex:progress=64:msg=UmlzY3JpdmUgbGUgcHJvdmUgZGVsIHRlbWE=\x1b\\", 194},
    {"copilot",
     "\x1b[34mLedge\x1b[0m \x1b[35mmain\x1b[0m \x1b[32m\xE2\x9D\xAF\x1b[0m copilot\r\n\r\n\x1b[36m>\x1b[0m Manda il lavoro di oggi\r\n\r\n\x1b[32m\xE2\x97\x8F\x1b[0m Due commit pronti su main.\r\n\r\n"
     "\x1b[33m Eseguire questo comando?\x1b[0m\r\n   git push origin main\r\n\r\n \x1b[36m\xE2\x9D\xAF 1. S\xC3\xAC\x1b[0m\r\n   2. No\r\n",
     "\x1b]7501;state=blocked:kind=permission:app=copilot:msg=Z2l0IHB1c2ggb3JpZ2luIG1haW4=\x1b\\", 40},
    {"ninja", "\x1b[90m[126/126]\x1b[0m Linking CXX executable stilo.exe\r\n\r\n\x1b[32m48 prove passate\x1b[0m in 2,1 s\r\n", "\x1b]7501;state=done:app=ninja:msg=MTI2IGZpbGUgY29zdHJ1aXRpLCA0OCBwcm92ZSBwYXNzYXRl\x1b\\", 300},
    {"mappa", "\x1b[90mmappa\x1b[0m legge 104 funzioni\r\n\x1b[31mmanca la chiave della mappa\x1b[0m\r\n", "\x1b]7501;state=error:app=mappa:msg=TWFuY2EgbGEgY2hpYXZlIGRlbGxhIG1hcHBh\x1b\\", 720},
};

RunEntry an_entry(const char* name, const char* command, const char* folder = "") {
    RunEntry e;
    format(e.name, sizeof(e.name), "%s", name);
    format(e.command, sizeof(e.command), "%s", command);
    format(e.folder, sizeof(e.folder), "%s", folder);
    return e;
}

// What each can start: that in view has its own commands, and there are those that are found.
void add_runs(Model* m, bool none) {
    Scratch scratch;
    RunList* const list = push_new<RunList>(scratch.arena);
    RunList* const found = push_new<RunList>(scratch.arena);
    if (!none) {
        list->there = true;
        list->items[list->count++] = an_entry("Run", "./celere.ps1 preview");
        list->items[list->count++] = an_entry("Prove", "./celere.ps1 build release -Test");
        list->items[list->count++] = an_entry("Sito", "npm run dev", "sito");
        found->items[found->count++] = an_entry("check", "./celere.ps1 check");
        found->items[found->count++] = an_entry("build", "npm run build", "sito");
    }
    for (u32 r = 0; r < m->count; ++r) {
        m->repos[r].runs = runs_open(m->repos[r].folder);
        runs_invent(m->repos[r].runs, *list, *found);
    }
}

constexpr const char* k_site_goes = "\x1b[90m> sito@1.4.0 dev\r\n> vite\x1b[0m\r\n\r\n  \x1b[32;1mVITE\x1b[0m\x1b[32m v7.3.0\x1b[0m  pronto in \x1b[1m412\x1b[0m ms\r\n\r\n"
                                    "  \x1b[32m\xE2\x9E\x9C\x1b[0m  \x1b[1mLocale\x1b[0m:   \x1b[36mhttp://localhost:4200/\x1b[0m\r\n\r\n"
                                    "\x1b[90m10:12:04\x1b[0m \x1b[36m[vite]\x1b[0m \x1b[32mhmr\x1b[0m src/temi.css\r\n\x1b[90m10:12:31\x1b[0m \x1b[36m[vite]\x1b[0m \x1b[32mhmr\x1b[0m src/temi.css, src/barra.ts\r\n";
constexpr const char* k_tests_fail = "\x1b[90m[126/126]\x1b[0m Linking CXX executable ledge.exe\r\n\r\n\x1b[31mFALLITA\x1b[0m tema_chiaro_leggibile\r\n  tests/test_tema.cpp:41: contrasto 3.1, ne serve 4.5\r\n\r\n"
                                     "47 test passati, \x1b[31m1 fallito\x1b[0m\r\n";
constexpr const char* k_tests_pass = "\x1b[90m[126/126]\x1b[0m Linking CXX executable ledge.exe\r\n\r\n\x1b[32m48 test passati\x1b[0m in 2,1 s\r\n";

void add_repo(Model* m, const char* name) {
    Repo& r = m->repos[m->count++];
    format(r.folder, sizeof(r.folder), "C:/esempio/%s", name);
    format(r.name, sizeof(r.name), "%s", name);
}

Chat& add_chat(Model* m, u32 repo, const char* name, Doing doing, bool unseen = false) {
    u32 at = 0;
    while (m->chats[at].used) ++at;
    Chat& chat = m->chats[at];
    chat = Chat{};
    chat.used = true;
    format(chat.name, sizeof(chat.name), "%s", name);
    chat.terminal = term::terminal_create({.columns = 60, .rows = 30});
    chat.doing = doing;
    chat.unseen = unseen;
    const bool clock = str_eq(name, "Orologio con i secondi");
    term::terminal_feed(chat.terminal, clock ? k_clock_asked : k_asked);
    term::terminal_feed(chat.terminal, doing == Doing::Working ? k_works : unseen ? clock ? k_clock_done : k_done : clock ? k_clock_finished : k_finished);
    term::terminal_feed(chat.terminal, k_prompt);
    m->repos[repo].chats[m->repos[repo].count++] = at;
    return chat;
}

constexpr const char* k_paths = "docs/\nsrc/\ntests/\n.gitignore\nicona.png\nopzioni.json\nverifica.ps1\ndocs/temi.md\ndocs/uso.md\nsrc/pannelli/\n"
                                "src/barra.cpp\nsrc/impostazioni.cpp\nsrc/main.cpp\nsrc/tema.cpp\nsrc/tema_chiaro.cpp\nsrc/tema_chiaro.h\nbuild/\n.claude/\n.orbit/\n.vs/\ndist/\nnode_modules/\n.claude/skills/\n.claude/settings.json\n.orbit/run.json\n";
constexpr const char* k_status = "# branch.oid 1fa88d866c12f79e37b70a5e9f90aef0fc69046e\n# branch.head main\n# branch.ab +2 -0\n? docs/temi.md\n1 .M N 1 1 1 a b opzioni.json\n1 .M N 1 1 1 a b src/barra.cpp\n1 .M N 1 1 1 a b src/impostazioni.cpp\n"
                                 "1 .M N 1 1 1 a b src/tema.cpp\n1 A. N 1 1 1 a b src/tema_chiaro.cpp\n1 A. N 1 1 1 a b src/tema_chiaro.h\n1 .D N 1 1 1 a b src/tema_vecchio.cpp\n! build/\n! .vs/\n! dist/\n! node_modules/\n";
constexpr const char* k_lines = "38\t0\tdocs/temi.md\n3\t1\topzioni.json\n12\t4\tsrc/barra.cpp\n31\t2\tsrc/impostazioni.cpp\n9\t9\tsrc/tema.cpp\n64\t0\tsrc/tema_chiaro.cpp\n"
                                "24\t0\tsrc/tema_chiaro.h\n0\t40\tsrc/tema_vecchio.cpp\n";
constexpr const char* k_talk_theme = R"({"type":"user","timestamp":"2026-12-27T11:51:00.000Z","message":{"content":"Aggiungi un tema chiaro alla barra."}}
{"type":"assistant","message":{"content":[{"type":"text","text":"Va bene. Preparo i colori chiari, poi li collego alle impostazioni."}]}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/tema.cpp"}}]}}
{"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:59:20.000Z","message":{"content":[{"type":"tool_use","id":"b","name":"Write","input":{"file_path":"C:/esempio/Ledge/src/tema_chiaro.cpp"}}]}}
)";
constexpr const char* k_talk_clock = R"({"type":"user","message":{"content":"Metti i secondi nell'orologio, e fai in modo che si possano togliere dalle impostazioni senza riavviare la barra."}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
{"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:42:00.000Z","message":{"content":[{"type":"text","text":"L'orologio ha i secondi, e si tolgono dalle impostazioni."}],"stop_reason":"end_turn"}}
)";
constexpr const char* k_talk_asks = R"({"type":"user","message":{"content":"Aggiungi un tema chiaro alla barra."}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
{"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:48:00.000Z","message":{"content":[{"type":"text","text":"Il tema chiaro funziona. Si sceglie dalle impostazioni.\n\nLa barra deve seguire il tema di Windows?"}],"stop_reason":"end_turn"}}
)";
constexpr const char* k_talk_clock_asks = R"({"type":"user","message":{"content":"Metti i secondi nell'orologio."}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
{"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:48:00.000Z","message":{"content":[{"type":"text","text":"L'orologio ha i secondi, e si tolgono dalle impostazioni.\n\nLi faccio lampeggiare quando parte un timer?"}],"stop_reason":"end_turn"}}
)";
// Many files; and what one was looking at while the chat is at something else.
constexpr const char* k_talk_many = R"({"type":"user","timestamp":"2026-12-27T11:20:00.000Z","message":{"content":"Il tema chiaro si sceglie dalle impostazioni."}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/docs/temi.md"}},{"type":"tool_use","id":"b","name":"Edit","input":{"file_path":"C:/esempio/Ledge/opzioni.json"}}]}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"c","name":"Write","input":{"file_path":"C:/esempio/Ledge/src/tema_chiaro.h"}},{"type":"tool_use","id":"d","name":"Write","input":{"file_path":"C:/esempio/Ledge/src/tema_chiaro.cpp"}}]}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"e","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/tema.cpp"}},{"type":"tool_use","id":"f","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/impostazioni.cpp"}}]}}
{"type":"assistant","timestamp":"2026-12-27T11:42:00.000Z","message":{"content":[{"type":"text","text":"Fatto."}],"stop_reason":"end_turn"}}
)";
constexpr const char* k_talk_goes_on = R"({"type":"user","timestamp":"2026-12-27T11:50:00.000Z","message":{"content":"Metti i secondi nell'orologio."}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/impostazioni.cpp"}},{"type":"tool_use","id":"b","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
{"type":"assistant","timestamp":"2026-12-27T11:55:00.000Z","message":{"content":[{"type":"text","text":"Fatto."}],"stop_reason":"end_turn"}}
{"type":"user","timestamp":"2026-12-27T11:59:00.000Z","message":{"content":"Va bene, mandalo."}}
)";
constexpr const char* k_talk_at_work = R"({"type":"user","timestamp":"2026-12-27T11:50:00.000Z","message":{"content":"Metti i secondi nell'orologio, e fai in modo che si possano togliere dalle impostazioni senza riavviare la barra."}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
{"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:56:30.000Z","message":{"content":[{"type":"tool_use","id":"b","name":"PowerShell","input":{"command":"./celere.ps1 check","description":"Tutte le verifiche della barra"}},{"type":"tool_use","id":"c","name":"Agent","input":{"description":"Rilegge le impostazioni"}}]}}
)";
constexpr const char* k_talk_goes_by_itself = R"({"type":"user","timestamp":"2026-12-27T10:40:00.000Z","message":{"content":"Prova la barra su due monitor per un'ora."}}
{"type":"assistant","timestamp":"2026-12-27T10:53:00.000Z","message":{"content":[{"type":"tool_use","id":"a","name":"PowerShell","input":{"command":"./prova.ps1 -Minuti 60"}}]}}
{"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]},"toolUseResult":{"backgroundTaskId":"b1"}}
{"type":"assistant","timestamp":"2026-12-27T10:53:10.000Z","message":{"content":[{"type":"text","text":"La prova va avanti da sola: guardo com'\u00e8 andata quando finisce."}],"stop_reason":"end_turn"}}
)";
constexpr const char* k_talk_choice = R"({"type":"user","message":{"content":"Fai un'icona nuova per Stilo."}}
{"type":"assistant","timestamp":"2026-12-27T11:57:00.000Z","message":{"content":[{"type":"tool_use","id":"q","name":"AskUserQuestion","input":{"questions":[{"question":"Quale segno per l'icona?","options":[{"label":"La penna"},{"label":"Il cursore"},{"label":"Una esse"}]}]}}]}}
)";
constexpr const char* k_talk_permission = R"({"type":"user","message":{"content":"Prepara l'installer della 0.5."}}
{"type":"assistant","timestamp":"2026-12-27T11:50:00.000Z","message":{"content":[{"type":"tool_use","id":"t","name":"PowerShell","input":{"command":"./celere.ps1 installer; ./celere.ps1 check"}}]}}
{"type":"user","timestamp":"2026-12-27T11:52:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"t","content":"2 of 81 tests FAILED"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:59:50.000Z","message":{"content":[{"type":"tool_use","id":"q","name":"Write","input":{"file_path":"C:\\esempio\\Stilo\\installer\\firma.ps1"}}]}}
)";
constexpr const char* k_talk_done = R"({"type":"user","message":{"content":"La ricerca deve trovare anche nei file aperti e non salvati."}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Stilo/src/ricerca.cpp"}},{"type":"tool_use","id":"b","name":"Edit","input":{"file_path":"C:/esempio/Stilo/src/editor.cpp"}}]}}
{"type":"assistant","timestamp":"2026-12-27T09:20:00.000Z","message":{"content":[{"type":"tool_use","id":"t","name":"PowerShell","input":{"command":"./celere.ps1 check | Select-Object -Last 3"}}]}}
{"type":"user","timestamp":"2026-12-27T09:28:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"t","content":"check: all 8 steps passed in 24 s"}]}}
{"type":"assistant","timestamp":"2026-12-27T09:30:00.000Z","message":{"content":[{"type":"text","text":"La ricerca guarda anche ci\u00f2 che non \u00e8 ancora salvato. Tutte le prove passano."}],"stop_reason":"end_turn"}}
)";
constexpr const char* k_talk_terminal = R"({"type":"user","message":{"content":"Il terminale deve leggere anche i tasti morti."}}
{"type":"assistant","timestamp":"2026-12-27T11:30:00.000Z","message":{"content":[{"type":"tool_use","id":"t","name":"PowerShell","input":{"command":"./celere.ps1 check"}}]}}
{"type":"user","timestamp":"2026-12-27T11:31:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"t","content":"check: all 8 steps passed in 24 s"}]}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Celere/src/tasti.cpp"}}]}}
{"type":"user","timestamp":"2026-12-27T11:50:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:56:00.000Z","message":{"content":[{"type":"text","text":"Ora provo la tastiera italiana, e poi quella francese."}]}}
)";
// Tried, and then changed or not ("prove").
constexpr const char* k_tried_screen[] = {
    "\x1b[32m\xE2\x97\x8F\x1b[0m \x1b[1mPowerShell\x1b[0m(./celere.ps1 check)\r\n  \xE2\x8E\xBF  check: all 8 steps passed in 24 s\r\n\r\n\x1b[1m\xE2\x97\x8F\x1b[0m Il tema chiaro funziona. Si sceglie dalle\r\n  impostazioni.\r\n\r\n",
    "\x1b[32m\xE2\x97\x8F\x1b[0m \x1b[1mPowerShell\x1b[0m(./celere.ps1 check)\r\n  \xE2\x8E\xBF  check: all 8 steps passed in 24 s\r\n\r\n\x1b[32m\xE2\x97\x8F\x1b[0m \x1b[1mUpdate\x1b[0m(src/barra.cpp)\r\n  \xE2\x8E\xBF  Added 6 lines, removed 2 lines\r\n\r\n"
    "\x1b[1m\xE2\x97\x8F\x1b[0m L'orologio ha i secondi, e si tolgono dalle\r\n  impostazioni.\r\n\r\n",
    "\x1b[31m\xE2\x97\x8F\x1b[0m \x1b[1mPowerShell\x1b[0m(./celere.ps1 check)\r\n  \xE2\x8E\xBF  2 of 81 tests FAILED\r\n\r\n\x1b[1m\xE2\x97\x8F\x1b[0m Con il secondo monitor staccato due prove non\r\n  passano: guardo perch\xC3\xA9.\r\n\r\n"};
constexpr const char* k_talk_tried = R"({"type":"user","timestamp":"2026-12-27T11:20:00.000Z","message":{"content":"Aggiungi un tema chiaro alla barra."}}
{"type":"assistant","timestamp":"2026-12-27T11:24:00.000Z","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/tema.cpp"}}]}}
{"type":"user","timestamp":"2026-12-27T11:24:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:26:00.000Z","message":{"content":[{"type":"tool_use","id":"b","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/impostazioni.cpp"}}]}}
{"type":"user","timestamp":"2026-12-27T11:26:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"b"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:40:00.000Z","message":{"content":[{"type":"tool_use","id":"c","name":"PowerShell","input":{"command":"./celere.ps1 check | Select-Object -Last 3"}}]}}
{"type":"user","timestamp":"2026-12-27T11:41:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"c","content":"check: all 8 steps passed in 24 s"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:42:00.000Z","message":{"content":[{"type":"text","text":"Il tema chiaro funziona. Si sceglie dalle impostazioni."}],"stop_reason":"end_turn"}}
)";
constexpr const char* k_talk_tried_before = R"({"type":"user","timestamp":"2026-12-27T11:30:00.000Z","message":{"content":"Metti i secondi nell'orologio."}}
{"type":"assistant","timestamp":"2026-12-27T11:34:00.000Z","message":{"content":[{"type":"tool_use","id":"a","name":"PowerShell","input":{"command":"./celere.ps1 check"}}]}}
{"type":"user","timestamp":"2026-12-27T11:35:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"a","content":"check: all 8 steps passed in 24 s"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:50:00.000Z","message":{"content":[{"type":"tool_use","id":"b","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
{"type":"user","timestamp":"2026-12-27T11:50:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"b"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:51:00.000Z","message":{"content":[{"type":"text","text":"L'orologio ha i secondi, e si tolgono dalle impostazioni."}],"stop_reason":"end_turn"}}
)";
constexpr const char* k_talk_tried_in_vain = R"({"type":"user","timestamp":"2026-12-27T11:00:00.000Z","message":{"content":"La barra deve comparire su tutti e due i monitor."}}
{"type":"assistant","timestamp":"2026-12-27T11:10:00.000Z","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/main.cpp"}}]}}
{"type":"user","timestamp":"2026-12-27T11:10:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:54:00.000Z","message":{"content":[{"type":"tool_use","id":"b","name":"PowerShell","input":{"command":"./celere.ps1 check 2>&1 | tail -4"}}]}}
{"type":"user","timestamp":"2026-12-27T11:55:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"b","content":"2 of 81 tests FAILED"}]}}
{"type":"assistant","timestamp":"2026-12-27T11:56:00.000Z","message":{"content":[{"type":"text","text":"Con il secondo monitor staccato due prove non passano: guardo perch\u00e9."}],"stop_reason":"end_turn"}}
)";
// To be read from the beginning (tests/golden/scenes.psd1, "leggi").
constexpr const char* k_story_clock = R"({"type":"user","timestamp":"2026-12-26T16:20:00.000Z","message":{"content":"Metti la data sotto l'orologio."}}
)"
    R"({"type":"assistant","timestamp":"2026-12-26T16:22:00.000Z","message":{"content":[{"type":"tool_use","id":"s1","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-26T16:22:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s1"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","+","+","+","+","-"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-26T16:24:00.000Z","message":{"content":[{"type":"text","text":"La data c'\u00e8, e segue la lingua di Windows."}],"stop_reason":"end_turn"}}
)"
    R"({"type":"user","timestamp":"2026-12-27T08:41:00.000Z","message":{"content":"Spostala a sinistra dell'ora quando la barra \u00e8 sottile."}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T08:44:00.000Z","message":{"content":[{"type":"tool_use","id":"s2","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T08:44:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s2"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","+","+","+","+","+","+","+","+","+","-","-","-","-","-","-"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T08:45:00.000Z","message":{"content":[{"type":"tool_use","id":"s3","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/impostazioni.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T08:45:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s3"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","+","+","+"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T08:47:00.000Z","message":{"content":[{"type":"text","text":"Fatto: sotto i 30 pixel passa accanto all'ora."}],"stop_reason":"end_turn"}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:12:00.000Z","message":{"content":"Metti i secondi nell'orologio, e fai in modo che si possano togliere."}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:12:20.000Z","message":{"content":[{"type":"text","text":"Guardo com'\u00e8 fatto l'orologio, e chi lo ridisegna."}],"stop_reason":"tool_use"}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:12:30.000Z","message":{"content":[{"type":"tool_use","id":"s4","name":"Read","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:12:30.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s4"}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:14:00.000Z","message":{"content":[{"type":"text","text":"I secondi si disegnano da soli: la barra intera non si muove."}],"stop_reason":"tool_use"}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:15:00.000Z","message":{"content":[{"type":"tool_use","id":"s5","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/orologio.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:15:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s5"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","-","-","-","-","-","-","-","-","-","-","-","-"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:15:10.000Z","message":{"content":[{"type":"tool_use","id":"s6","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/orologio.h"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:15:10.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s6"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","+"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:17:00.000Z","message":{"content":[{"type":"text","text":"Aggiungo l'interruttore alle **impostazioni**."}],"stop_reason":"tool_use"}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:18:00.000Z","message":{"content":[{"type":"tool_use","id":"s7","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/impostazioni.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:18:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s7"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","-","-"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:18:20.000Z","message":{"content":[{"type":"tool_use","id":"s8","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:18:20.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s8"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","-"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:19:00.000Z","message":{"content":[{"type":"tool_use","id":"s9","name":"PowerShell","input":{"command":"x","description":"Le prove dell'orologio"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:19:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s9","is_error":true}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:20:00.000Z","message":{"content":[{"type":"text","text":"Cadono per l'ora legale: il giorno del cambio un minuto dura il doppio. Lo sistemo."}],"stop_reason":"tool_use"}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:21:00.000Z","message":{"content":[{"type":"tool_use","id":"s10","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/orologio.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:21:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s10"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","+","+","+","+","-","-","-"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:22:00.000Z","message":{"content":[{"type":"tool_use","id":"s11","name":"PowerShell","input":{"command":"x","description":"Le prove dell'orologio"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:22:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s11"}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:23:00.000Z","message":{"content":[{"type":"tool_use","id":"s12","name":"PowerShell","input":{"command":"x","description":"Tutte le prove"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T10:23:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s12"}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T10:24:00.000Z","message":{"content":[{"type":"text","text":"L'orologio ha i secondi. Si tolgono dalle impostazioni, **senza riavviare la barra**.\n\n| | prima | adesso |\n|---|---:|---:|\n| A riposo | 0 % | 0,1 % |\n| Senza secondi | 0 % | 0 % |\n\nIl disegno dei numeri \u00e8 in [orologio.cpp](src/orologio.cpp).\n\nLi faccio lampeggiare quando parte un timer?"}],"stop_reason":"end_turn"}}
)";
constexpr const char* k_story_theme = R"({"type":"user","timestamp":"2026-12-27T11:51:00.000Z","message":{"content":"Aggiungi un tema chiaro alla barra."}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T11:51:20.000Z","message":{"content":[{"type":"text","text":"Preparo i colori chiari, poi li collego alle impostazioni."}],"stop_reason":"tool_use"}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T11:53:00.000Z","message":{"content":[{"type":"tool_use","id":"s13","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/tema.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T11:53:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s13"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","+","+","+","+","-","-","-","-","-","-","-","-","-"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T11:54:00.000Z","message":{"content":[{"type":"tool_use","id":"s14","name":"Write","input":{"file_path":"C:/esempio/Ledge/src/tema_chiaro.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T11:54:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s14"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+","+"]}]}}
)"
    R"({"type":"attachment","timestamp":"2026-12-27T11:55:00.000Z","attachment":{"type":"queued_command","commandMode":"prompt","prompt":"Il grigio dei bottoni un po' pi\u00f9 scuro."}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T11:56:00.000Z","message":{"content":[{"type":"text","text":"Scurisco i bottoni, e provo la barra con i due temi."}],"stop_reason":"tool_use"}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T11:57:00.000Z","message":{"content":[{"type":"tool_use","id":"s15","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/tema_chiaro.cpp"}}]}}
)"
    R"({"type":"user","timestamp":"2026-12-27T11:57:00.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"s15"}]},"toolUseResult":{"structuredPatch":[{"lines":["+","+","+","-","-","-"]}]}}
)"
    R"({"type":"assistant","timestamp":"2026-12-27T11:58:00.000Z","message":{"content":[{"type":"tool_use","id":"s16","name":"Bash","input":{"command":"./celere.ps1 golden","description":"Fotografa la barra"}}]}}
)";
constexpr const char* k_past_log = "\x01" "1fa88d866c12f79e37b70a5e9f90aef0fc69046e\t61bd88cb9be5bfbdf8b8d4cf1ea580279954c1f8\t1798370400\tada@example.com\tAda Corsi\tHEAD -> refs/heads/main\tClaude <noreply@anthropic.com>\tVolume: una riga per dispositivo\n"
                                   "\x01" "c11764209acd0097bcdbe2d40f00e5d996112e26\t563b701501fb8ee7be6ebed468863398b4655d46\t1798365720\tada@example.com\tAda Corsi\trefs/heads/menu-rapido, refs/remotes/origin/menu-rapido\tClaude <noreply@anthropic.com>\tIl menu segue la tastiera\n"
                                   "\x01" "61bd88cb9be5bfbdf8b8d4cf1ea580279954c1f8\tf8579d482f01ae07b027bcc7c0db37a831b3668b\t1798364400\tada@example.com\tAda Corsi\t\tClaude <noreply@anthropic.com>\tIl volume ricorda l'ultimo dispositivo\n"
                                   "\x01" "563b701501fb8ee7be6ebed468863398b4655d46\tf8579d482f01ae07b027bcc7c0db37a831b3668b\t1798362720\tada@example.com\tAda Corsi\t\tClaude <noreply@anthropic.com>\tPrima versione del menu rapido\n"
                                   "\x01" "e050f61a845597da4dabec898ed310fbfab37f06\t13790a8b6b6bb78a702711d221516dd37cebdec9\t1798360200\tada@example.com\tAda Corsi\trefs/heads/tasti-globali\t\tI tasti valgono in ogni finestra\n"
                                   "\x01" "f8579d482f01ae07b027bcc7c0db37a831b3668b\td2a3519fec8c2a4dd9b314091566dc1980483b6f\t1798304700\tada@example.com\tAda Corsi\trefs/remotes/origin/main, refs/remotes/origin/HEAD\t\tDue monitor, una barra ciascuno\n"
                                   "\x01" "d2a3519fec8c2a4dd9b314091566dc1980483b6f\t13790a8b6b6bb78a702711d221516dd37cebdec9 2ef4bf015cf600018e601a700800a131b42f5bf5\t1798284600\tada@example.com\tAda Corsi\t\t\tMerge branch 'notifiche'\n"
                                   "\x01" "2ef4bf015cf600018e601a700800a131b42f5bf5\t544edceea2c0fd4e1be8531f81c5468a5ee99ea0\t1798283400\tada@example.com\tAda Corsi\t\tClaude <noreply@anthropic.com>\tLe notifiche si raggruppano\n"
                                   "\x01" "544edceea2c0fd4e1be8531f81c5468a5ee99ea0\t5ab495aaa83d5a388a9fe230d7bb51dc0745b98a\t1798280100\tada@example.com\tAda Corsi\t\tClaude <noreply@anthropic.com>\tSilenzia per un'ora\n"
                                   "\x01" "5ab495aaa83d5a388a9fe230d7bb51dc0745b98a\taeba8b4734f9ff93a51ebf68b79c271e7fa4bda5\t1798275720\tada@example.com\tAda Corsi\t\tClaude <noreply@anthropic.com>\tNotifiche accanto all'orologio\n"
                                   "\x01" "13790a8b6b6bb78a702711d221516dd37cebdec9\taeba8b4734f9ff93a51ebf68b79c271e7fa4bda5\t1798273200\tada@example.com\tAda Corsi\t\tClaude <noreply@anthropic.com>\tI pannelli si aprono sul monitor giusto\n"
                                   "\x01" "aeba8b4734f9ff93a51ebf68b79c271e7fa4bda5\t776ced4323b340cf2b8903994b32d08cce17e3c0\t1798130880\tada@example.com\tAda Corsi\trefs/heads/orologio-tondo\t\tOrologio con la data\n"
                                   "\x01" "776ced4323b340cf2b8903994b32d08cce17e3c0\t8b7903a8d2ed06135e644a367ac9d2314a5ad14f\t1798122000\tada@example.com\tAda Corsi\ttag: refs/tags/v0.7.0\tClaude <noreply@anthropic.com>\tLa barra resta sopra i giochi in finestra\n"
                                   "\x01" "8b7903a8d2ed06135e644a367ac9d2314a5ad14f\t5d7f0b4d61c61d4cb6c25403870a81e9c7814d06\t1798104660\tada@example.com\tAda Corsi\t\t\tLe icone vicino all'orologio\n"
                                   "\x01" "5d7f0b4d61c61d4cb6c25403870a81e9c7814d06\t\t1796742120\tada@example.com\tAda Corsi\t\t\tLa prima barra\n";
constexpr const char* k_past_sizes = "\x01" "1fa88d866c12f79e37b70a5e9f90aef0fc69046e\n\n 2 files changed, 96 insertions(+), 31 deletions(-)\n"
                                     "\x01" "c11764209acd0097bcdbe2d40f00e5d996112e26\n\n 1 files changed, 42 insertions(+), 6 deletions(-)\n"
                                     "\x01" "61bd88cb9be5bfbdf8b8d4cf1ea580279954c1f8\n\n 1 files changed, 27 insertions(+), 3 deletions(-)\n"
                                     "\x01" "563b701501fb8ee7be6ebed468863398b4655d46\n\n 2 files changed, 180 insertions(+), 2 deletions(-)\n"
                                     "\x01" "e050f61a845597da4dabec898ed310fbfab37f06\n\n 1 files changed, 64 insertions(+), 20 deletions(-)\n"
                                     "\x01" "f8579d482f01ae07b027bcc7c0db37a831b3668b\n\n 2 files changed, 118 insertions(+), 12 deletions(-)\n"
                                     "\x01" "2ef4bf015cf600018e601a700800a131b42f5bf5\n\n 1 files changed, 58 insertions(+), 18 deletions(-)\n"
                                     "\x01" "544edceea2c0fd4e1be8531f81c5468a5ee99ea0\n\n 1 files changed, 31 insertions(+), 2 deletions(-)\n"
                                     "\x01" "5ab495aaa83d5a388a9fe230d7bb51dc0745b98a\n\n 2 files changed, 74 insertions(+), 5 deletions(-)\n"
                                     "\x01" "13790a8b6b6bb78a702711d221516dd37cebdec9\n\n 1 files changed, 39 insertions(+), 1 deletions(-)\n"
                                     "\x01" "aeba8b4734f9ff93a51ebf68b79c271e7fa4bda5\n\n 1 files changed, 9 insertions(+), 58 deletions(-)\n"
                                     "\x01" "776ced4323b340cf2b8903994b32d08cce17e3c0\n\n 1 files changed, 22 insertions(+), 8 deletions(-)\n"
                                     "\x01" "8b7903a8d2ed06135e644a367ac9d2314a5ad14f\n\n 1 files changed, 104 insertions(+), 12 deletions(-)\n"
                                     "\x01" "5d7f0b4d61c61d4cb6c25403870a81e9c7814d06\n\n 2 files changed, 347 insertions(+)\n";
constexpr const char* k_past_branches = "*\t1fa88d866c12f79e37b70a5e9f90aef0fc69046e\t1798370400\t\trefs/heads/main\n"
                                        "\tc11764209acd0097bcdbe2d40f00e5d996112e26\t1798365720\t\trefs/heads/menu-rapido\n"
                                        "\tc11764209acd0097bcdbe2d40f00e5d996112e26\t1798365720\t\trefs/remotes/origin/menu-rapido\n"
                                        "\te050f61a845597da4dabec898ed310fbfab37f06\t1798360200\t\trefs/heads/tasti-globali\n"
                                        "\tf8579d482f01ae07b027bcc7c0db37a831b3668b\t1798304700\t\trefs/remotes/origin/main\n"
                                        "\taeba8b4734f9ff93a51ebf68b79c271e7fa4bda5\t1798130880\t\trefs/heads/orologio-tondo\n"
                                        "\t57225e46fc18b0641f97c2faae0b8f488acebf43\t1788426000\t\trefs/heads/vecchia-griglia\n";
constexpr const char* k_past_chosen = "f8579d482f01ae07b027bcc7c0db37a831b3668b"; // that is the sixth of them
constexpr const char* k_past_one = "\x01" "20261226\tbbbb\tDue monitor, una barra ciascuno\n:000000 100644 0 b A\tsrc/monitor.cpp\n118\t0\tsrc/monitor.cpp\n:100644 100644 a b M\tsrc/main.cpp\n0\t12\tsrc/main.cpp\n";
constexpr const char* k_past_words = "La barra si disegna una volta per monitor.\nChi stacca uno schermo non perde i pannelli.";

constexpr const char* k_history_lines = "\x01" "20261227\taaaa\tVolume: una riga per dispositivo\n:100644 100644 a b M\tsrc/pannelli/volume.cpp\n41\t12\tsrc/pannelli/volume.cpp\n"
                                        ":100644 100644 a b M\tsrc/barra.cpp\n6\t2\tsrc/barra.cpp\n"
                                        "\x01" "20261226\tbbbb\tDue monitor, una barra ciascuno\n:000000 100644 0 b A\tsrc/monitor.cpp\n118\t0\tsrc/monitor.cpp\n:100644 100644 a b M\tsrc/main.cpp\n22\t9\tsrc/main.cpp\n"
                                        ":100644 100644 a b M\tdocs/uso.md\n14\t1\tdocs/uso.md\n"
                                        "\x01" "20261226\tcccc\tI pannelli si aprono sul monitor giusto\n:100644 100644 a b M\tsrc/main.cpp\n3\t3\tsrc/main.cpp\n"
                                        "\x01" "20261223\tdddd\tOrologio con la data\n:100644 100644 a b M\tsrc/barra.cpp\n9\t1\tsrc/barra.cpp\n:100644 000000 a 0 D\tsrc/ora.cpp\n0\t57\tsrc/ora.cpp\n"
                                        "\x01" "20261208\t\tLa prima barra\n:000000 100644 0 b A\tsrc/main.cpp\n80\t0\tsrc/main.cpp\n:000000 100644 0 b A\tsrc/barra.cpp\n210\t0\tsrc/barra.cpp\n"
                                        ":000000 100644 0 b A\tsrc/ora.cpp\n57\t0\tsrc/ora.cpp\n:000000 100644 0 b A\ticona.png\n-\t-\ticona.png\n";

constexpr const char* k_notes = "# Tema chiaro\n\nAggiungi un tema chiaro alla barra.\nUsa gli stessi grigi di Stilo, e non toccare le icone.\n\nSi sceglie dalle impostazioni.\n\n"
                                "# Due monitor\n\nLa barra deve comparire su tutti e due, ognuna con il suo volume.\n\n# Per dopo\n\n- orologio con i secondi\n- provare su un portatile\n";
constexpr const char* k_code = "#include \"tema.h\"\n\nTema tema_scelto(const Impostazioni& i) {\n    if (i.tema == Scelta::Chiaro) {\n        return tema_chiaro();\n    }\n    return tema_scuro();\n}\n\n"
                               "// I colori della barra, e di ci\xC3\xB2 che le sta sopra.\nvoid tema_applica(const Tema& t) {\n    barra_colora(t.fondo, t.testo);\n    if (t.contrasto) bordo_netto();\n}\n\n"
                               "static Tema tema_scuro() {\n    Tema t;\n    t.fondo = 0x18181A;\n    t.testo = 0xDCDCE0;\n    return t;\n}\n";
constexpr const char* k_readme = "<p align=\"center\"><img src=\"assets/orbit2.png\" width=\"72\" alt=\"\" /></p>\n\n# Ledge\n\nUna barra che prende il posto di quella di Windows. **Ferma non consuma niente**: si ridisegna solo ci\xC3\xB2 che cambia. Le scelte sono in [PIANO.md](PIANO.md).\n\n"
                                 "## Come si prova\n\nServe `celere.ps1`, che trova da s\xC3\xA9 Visual Studio:\n\n```powershell\n# tutte le verifiche\n./celere.ps1 check\n./celere.ps1 preview -Monitor 2\n```\n\n"
                                 "## A che punto \xC3\xA8\n\n- [x] L'orologio, con i secondi\n- [x] Un pannello per il volume\n- [ ] Il tema chiaro\n\n"
                                 "| Pannello | Memoria | Si apre in |\n|---|--:|--:|\n| Orologio | 1,2 MB | 8 ms |\n| Volume | 1,9 MB | 11 ms |\n\n> La barra non si aggiorna mentre c'\xC3\xA8 un gioco a tutto schermo.\n\n"
                                 "## Le regole\n\n1. Un pannello alla volta\n2. Ci\xC3\xB2 che si apre si chiude con `Esc`\n   - anche il calendario\n   - anche il volume\n3. *Niente* di pi\xC3\xB9 largo dello schermo\n";
constexpr const char* k_readme_hunks = "@@ -20,0 +20,1 @@\n@@ -25,0 +26,2 @@\n";
// (tests/golden/volume.svg, which is what is drawn)
constexpr const char* k_drawing =
                                  "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\" viewBox=\"0 0 24 24\" fill=\"none\" stroke=\"#000\" stroke-width=\"1.5\" stroke-linecap=\"round\" stroke-linejoin=\"round\">\n"
                                  "  <path d=\"M4 9.5h3.5l4.5-4v13l-4.5-4H4z\" fill=\"#000\"/>\n"
                                  "  <path d=\"M15.5 9.2a4 4 0 0 1 0 5.6\"/>\n"
                                  "  <path d=\"M18 6.7a7.5 7.5 0 0 1 0 10.6\"/>\n"
                                  "</svg>\n";

constexpr const char* k_razor = "@page \"/misure\"\n@using Officina.Misure\n@inject Archivio Dati\n\n<h1 class=\"titolo\">Misure</h1>\n\n<div class=\"filtri\">\n"
                                "    @foreach (var stato in Stati.Tutti)\n    {\n        <button class=\"chip @(scelto == stato ? \"attivo\" : \"\")\" @onclick=\"() => Scegli(stato)\">@stato.Nome</button>\n    }\n</div>\n\n"
                                "@if (righe.Count == 0)\n{\n    <p>Nessuna misura.</p>\n}\nelse\n{\n    <Tabella Righe=\"@righe\" />\n}\n\n"
                                "@code {\n    List<Misura> righe = [];\n    Stato? scelto;\n\n    // Solo quelle dello stato scelto.\n    async Task Scegli(Stato stato)\n    {\n        scelto = stato;\n"
                                "        righe = await Dati.Leggi(stato, massimo: 300);\n    }\n}\n";
constexpr const char* k_hunks = "@@ -3,0 +4,3 @@\n@@ -9 +12 @@\n-    barra_colora(t.fondo);\n@@ -16,2 +18,0 @@\n-    t.bordo = 0x2A2A2E; // uno solo, per tutti e due\n-    t.ombra = 0;\n";

constexpr const char* k_inside = "docs/temi.md:1:3:# Tema chiaro e tema scuro\n"
                                 "docs/temi.md:5:6:Ogni tema \xC3\xA8 una Tema, e si sceglie dalle impostazioni.\n"
                                 "src/impostazioni.cpp:18:5:    tema = Scelta::Scuro;\n"
                                 "src/impostazioni.cpp:44:9:        tema_applica(tema_scelto(i));\n"
                                 "src/tema.cpp:1:11:#include \"tema.h\"\n"
                                 "src/tema.cpp:3:1:Tema tema_scelto(const Impostazioni& i) {\n"
                                 "src/tema.cpp:4:11:    if (i.tema == Scelta::Chiaro) {\n"
                                 "src/tema.cpp:5:16:        return tema_chiaro();\n"
                                 "src/tema.cpp:7:12:    return tema_scuro();\n"
                                 "src/tema.cpp:11:6:void tema_applica(const Tema& t) {\n"
                                 "src/tema.cpp:16:8:static Tema tema_scuro() {\n"
                                 "src/tema_chiaro.h:4:1:Tema tema_chiaro();\n";

// What the first Orbit has open. (Of Ledge there are two chats that are not here.)
void invent_first() {
    constexpr struct {
        const char* folder;
        const char* chats[4];
        bool notes;
    } k_there[] = {{"D:\\Progetti\\Github\\Ledge", {"Volume, una riga per dispositivo", "Due monitor"}, true},
                   {"D:\\Progetti\\Github\\Misure", {"La tabella dei turni", "Esporta in CSV", "Le medie di ogni giorno, con il grafico", "Un nome per ogni sensore"}, false},
                   {"D:\\Progetti\\Github\\Sito", {"Pagina dei prezzi"}, true},
                   {"D:\\Progetti\\Github\\Appunti di viaggio", {}, false}};
    Scratch scratch;
    FirstOrbit* const all = push_new<FirstOrbit>(scratch.arena);
    u32 number = 0;
    for (const auto& there : k_there) {
        FirstRepo& r = all->repos[all->count++];
        format(r.folder, sizeof(r.folder), "%s", there.folder);
        r.notes = there.notes;
        for (const char* const name : there.chats) {
            if (!name) break;
            SavedChat& chat = r.chats[r.count++];
            format(chat.session, sizeof(chat.session), "00000000-0000-0000-0001-%012u", ++number);
            format(chat.name, sizeof(chat.name), "%s", name);
        }
    }
    from_orbit_invent(*all, 5);
}

} // namespace

void scene_make(Model* m, Str name) {
    g_still_time = unix_time("2026-12-27T12:00:00Z");
    if (str_eq(name, "niente")) return;
    add_repo(m, "Celere");
    add_repo(m, "Ledge");
    add_repo(m, "Stilo");
    m->repos[0].color = 1;
    m->repos[2].color = 2;
    m->current = 1;
    if (str_eq(name, "vuoto")) {
        m->repos[1].files = files_open(m->repos[1].folder);
        files_invent(m->repos[1].files, k_paths, "", "# branch.head main\n! build/\n! .vs/\n! dist/\n! node_modules/\n", "", "");
        add_runs(m, true);
        return;
    }
    add_chat(m, 0, "Terminal", Doing::Working);
    add_chat(m, 2, "Ricerca nei file", Doing::Resting);
    const bool all = str_eq(name, "tutte") || str_eq(name, "agenti-tutte") || str_eq(name, "interrotta-tutte"), days = str_eq(name, "git") || str_eq(name, "commit"), notes = str_eq(name, "appunti"), picture = str_eq(name, "immagine"),
               page = str_eq(name, "pagina"), razor = str_eq(name, "razor"), drawing = str_eq(name, "disegno"), html = str_eq(name, "html") || str_eq(name, "indica") || str_eq(name, "ritocca") || str_eq(name, "sito"),
               file = str_eq(name, "file") || str_eq(name, "scontro") || picture || page || razor || drawing || html, many = str_eq(name, "tanti"), runs = str_eq(name, "esegue"), tried = str_eq(name, "prove"), reads = str_eq(name, "leggi") || str_eq(name, "interrotta-leggi"),
               cut = str_begins(name, "interrotta"); // by the end of its program, in the middle of a turn
    if (str_eq(name, "copia")) { // what was open could not be read
        m->unread = true;
        m->copy_of = 20261226;
    }
    if (str_eq(name, "molte")) { // more repositories than there is room for
        constexpr const char* k_more[] = {"agenda.net", "Banco", "Tavolo luminoso", "dotfiles", "Fotogrammi", "un-progetto-dal-nome-che-non-finisce-mai", "Appunti", "Sito"};
        for (const char* more : k_more) {
            m->repos[m->count].color = m->count;
            add_repo(m, more);
        }
        add_chat(m, 4, "Misure", Doing::Resting, true);
        add_chat(m, 1, "Tema chiaro", Doing::Working);
    } else if (reads) {
        for (u32 i = 0; i < 2; ++i) {
            const bool theme = cut ? !i : i;
            Chat& chat = add_chat(m, 1, theme ? "Tema chiaro" : "Orologio con i secondi", theme && !cut ? Doing::Working : Doing::Resting, !i && !cut);
            chat.reads = true;
            chat.cut = cut && theme;
            chat.page = reading_make();
            reading_invent(chat.page, theme ? k_story_theme : k_story_clock);
        }
    } else if (cut && !all) {
        add_chat(m, 1, "Tema chiaro", Doing::Resting);
        Chat& clock = add_chat(m, 1, "Orologio con i secondi", Doing::Resting);
        clock.cut = true;
        term::terminal_feed(clock.terminal, k_clock_cut);
        term::terminal_feed(clock.terminal, k_prompt);
    } else if (many) {
        add_chat(m, 1, "Tema chiaro", Doing::Resting);
        add_chat(m, 1, "Orologio con i secondi", Doing::Working);
    } else if (str_eq(name, "lavora") || str_eq(name, "avviato") || str_eq(name, "fallito") || str_ends(name, "scarica") || str_begins(name, "nuova") || str_eq(name, "avviso") || notes || file || days || str_eq(name, "shelf")) {
        add_chat(m, 1, "Tema chiaro", Doing::Working);
        add_chat(m, 1, "Orologio con i secondi", Doing::Resting);
        if (str_eq(name, "avviso")) {
            Chat& asks = add_chat(m, 2, "Icona", Doing::Asking);
            chat_talk_invent(&asks, k_talk_choice);
            notifying_invent(static_cast<u32>(&asks - m->chats));
        }
    } else if (tried) {
        constexpr const char* k_names[] = {"Tema chiaro", "Orologio con i secondi", "Due monitor"};
        for (u32 i = 0; i < 3; ++i) {
            auto* terminal = add_chat(m, 1, k_names[i], Doing::Resting).terminal;
            term::terminal_feed(terminal, "\x1b[?25l\x1b[H\x1b[2J");
            term::terminal_feed(terminal, k_tried_screen[i]);
            term::terminal_feed(terminal, k_prompt);
        }
    } else if (runs) {
        add_chat(m, 1, "Orologio con i secondi", Doing::Working);
        add_chat(m, 1, "Tema chiaro", Doing::Working);
        add_chat(m, 1, "Due monitor", Doing::Working);
    } else if (str_eq(name, "altrove")) { // another program is in it
        add_chat(m, 1, "Tema chiaro", Doing::Working).also = 9120;
        Chat& there = add_chat(m, 1, "Volume", Doing::Unknown);
        term::terminal_destroy(there.terminal);
        there.terminal = nullptr;
        there.talked = true;
        there.elsewhere = 28144;
        there.problem = k_elsewhere;
    } else if (str_eq(name, "persa")) {
        add_chat(m, 1, "Tema chiaro", Doing::Working);
        Chat& lost = add_chat(m, 1, "Volume", Doing::Unknown);
        term::terminal_destroy(lost.terminal);
        lost.terminal = nullptr;
        lost.talked = lost.lost = true;
        lost.problem = "La conversazione non c'\xC3\xA8 pi\xC3\xB9";
    } else if (str_eq(name, "caduto")) {
        m->held = true;
        for (const char* const its : {"Tema chiaro", "Orologio con i secondi"}) {
            Chat& chat = add_chat(m, 1, its, Doing::Unknown);
            term::terminal_destroy(chat.terminal);
            chat.terminal = nullptr;
        }
    } else if (str_begins(name, "agenti")) {
        add_chat(m, 1, "Tema chiaro", Doing::Working);
        for (u32 i = 0; i < CELERE_ARRAY_COUNT(k_agents); ++i) {
            const AnAgent& a = k_agents[i];
            Chat& shell = add_chat(m, i < 2 ? 1 : i == 2 ? 2 : 0, "", Doing::Unknown);
            shell.claude = false;
            format(shell.running, sizeof(shell.running), "%s", a.running);
            term::terminal_feed(shell.terminal, "\x1b[?25l\x1b[H\x1b[2J");
            term::terminal_feed(shell.terminal, a.screen);
            chat_tells_invent(&shell, a.says, a.ago);
        }
    } else if (str_eq(name, "aspetta") || str_eq(name, "copia") || str_begins(name, "fuori") || all) {
        add_chat(m, 1, "Tema chiaro", Doing::Working);
        add_chat(m, 1, "Orologio con i secondi", Doing::Resting, true);
        Chat& shell = add_chat(m, 1, "", Doing::Unknown);
        shell.claude = false;
        term::terminal_feed(shell.terminal, k_shell);
        chat_talk_invent(&add_chat(m, 2, "Icona", Doing::Asking), k_talk_choice);
        chat_talk_invent(&add_chat(m, 2, "Installer", Doing::Asking), k_talk_permission);
    } else if (str_eq(name, "lungo")) {
        Chat& shell = add_chat(m, 1, "", Doing::Unknown);
        shell.claude = false;
        feed_long(shell.terminal);
        add_chat(m, 1, "Tema chiaro", Doing::Working);
    } else if (str_eq(name, "comandi")) {
        Chat& shell = add_chat(m, 1, "", Doing::Unknown);
        shell.claude = false;
        format(shell.running, sizeof(shell.running), "golden");
        feed_commands(shell.terminal);
        add_chat(m, 1, "Tema chiaro", Doing::Working);
    } else if (str_eq(name, "gira")) {
        add_chat(m, 1, "Tema chiaro", Doing::Resting);
        Chat& shell = add_chat(m, 1, "", Doing::Unknown);
        shell.claude = false;
        format(shell.running, sizeof(shell.running), "ninja");
        feed_long(shell.terminal, 87);
    } else { // "sei", "una"
        add_chat(m, 1, "Tema chiaro", Doing::Resting, true);
        add_chat(m, 1, "Orologio con i secondi", Doing::Working);
        add_chat(m, 1, "Un nome lungo, di quelli che non stanno mai nello spazio che c'\xC3\xA8 sopra una chat", Doing::Resting);
        add_chat(m, 1, "", Doing::Unknown);
        add_chat(m, 1, "Due monitor", Doing::Asking);
        Chat& last = add_chat(m, 1, "Volume", Doing::Resting);
        last.ended = true;
        term::terminal_feed(last.terminal, "\x1b[?25l"); // as when its program ends
        m->repos[1].one = str_eq(name, "una");
    }
    m->repos[1].files = files_open(m->repos[1].folder);
    const bool shelf = str_eq(name, "shelf"); // several projects, each with what it builds; something put there by hand, and something changed in it
    char paths[2048], status[2048], lines[1024];
    format(status, sizeof(status), "%s%s", k_status, shelf ? "! src/barra/bin/\n! src/barra/obj/\n! src/tema/bin/\n! src/tema/obj/\n! tests/bin/\n! tests/obj/\n! avvio.log\n! src/barra/barra.log\n1 .M N 1 1 1 a b .claude/settings.json\n" : "");
    format(lines, sizeof(lines), "%s%s", k_lines, shelf ? "4\t1\t.claude/settings.json\n" : "");
    format(paths, sizeof(paths), "%s%s", k_paths, shelf ? "esempi/\nesempi/primo.cpp\n" : many ? "src/pannelli/barra.cpp\n" : html ? "docs/temi.html\n" : ""); // two with the same name
    files_invent(m->repos[1].files, paths, shelf ? "docs\n" : "docs\nsrc\n", status, lines, many ? "" : "src/tema_chiaro.cpp\n", shelf ? "{ \"shelved\": { \"esempi\": [\"Other\"] } }" : "");
    files_invent_days(m->repos[1].files, k_history_lines);
    m->repos[1].past = past_open(m->repos[1].folder);
    past_invent(m->repos[1].past, k_past_log, k_past_sizes, k_past_branches, "GitHub", k_past_words);
    PastChat past[5];
    constexpr const char* k_past[][2] = {{"Volume, una riga per dispositivo", "Metti anche il nome del dispositivo, non solo l'icona."}, {"Due monitor", "Prova con il secondo monitor staccato e riattaccato."},
                                         {"Orologio con la data", "Va bene cos\xC3\xAC, manda tutto."}, {"", "Perch\xC3\xA9 la barra resta sotto le finestre a tutto schermo?"}, {"La prima barra", "Cominciamo."}};
    constexpr i64 k_hours[] = {5, 22, 96, 120, 450};
    for (u32 i = 0; i < 5; ++i) {
        format(past[i].session, sizeof(past[i].session), "00000000-0000-0000-0000-00000000000%u", i);
        format(past[i].title, sizeof(past[i].title), "%s", k_past[i][0]);
        format(past[i].asked, sizeof(past[i].asked), "%s", k_past[i][1]);
        past[i].when = time_now() - k_hours[i] * 3600;
        past[i].elsewhere = i == 1;
    }
    resume_invent(past, 5);
    if (str_eq(name, "orbit1")) invent_first();
    inside_invent(k_inside);
    constexpr const char* k_fonts[] = {"Cascadia Code", "Cascadia Mono", "Consolas", "Courier New", "Lucida Console"}; // of every Windows 11
    lettering_invent(k_fonts, CELERE_ARRAY_COUNT(k_fonts));
    add_runs(m, false);
    {
        app::Updates now;
        const bool downloads = str_eq(name, "scarica"), fails = str_eq(name, "non-scarica"), later = str_eq(name, "nuova-dopo");
        now.state = str_eq(name, "nuova") || later ? app::UpdateState::Ready : downloads ? app::UpdateState::Downloading : fails ? app::UpdateState::Failed : app::UpdateState::Latest;
        now.why = fails ? app::UpdateFailure::Away : app::UpdateFailure::None;
        now.version = "1.5.0";
        now.notes = "- Le chat in una finestra loro\n- Il tasto **play**, con i comandi trovati nel repository\n- Windows avvisa quando una chat ti aspetta\n";
        now.done = 1310000;
        now.size = 2420000;
        updating_invent(now, "1.4.0", later ? UpdateWhen::Resting : UpdateWhen::Unsaid);
    }
    if (Runs* const its = m->repos[1].runs; str_eq(name, "avviato")) {
        run_invent(its, an_entry("Prove", "./celere.ps1 build release -Test"), k_tests_pass, 21, 0);
        run_invent(its, an_entry("Sito", "npm run dev", "sito"), k_site_goes, 1920, -1);
    } else if (str_eq(name, "fallito")) {
        run_invent(its, an_entry("Sito", "npm run dev", "sito"), k_site_goes, 1920, -1);
        run_invent(its, an_entry("Prove", "./celere.ps1 build release -Test"), k_tests_fail, 24, 1);
    }
    m->all = all;
    if (all) chat_talk_invent(&add_chat(m, 0, "", Doing::Resting), ""); // opened, and nothing asked yet
    for (u32 i = 0; i < 2 && all; ++i) { // of the last time, that nobody has looked at: one had asked something
        Chat& asleep = add_chat(m, i * 2, i ? "Caratteri dell'editor" : "Porta il parser su due thread", Doing::Unknown);
        term::terminal_destroy(asleep.terminal);
        asleep.terminal = nullptr;
        if (i) format(asleep.asks, sizeof(asleep.asks), "Tengo nella lista anche quelli a larghezza variabile?");
        else asleep.cut = cut;
        if (cut) { // and one that is there again
            Chat& clock = chat_at(m, 1, 1);
            clock.cut = true;
            clock.unseen = false;
        }
    }
    if (notes || file || days) {
        m->repos[1].beside = true;
        m->repos[1].git = days;
        if (days) files_invent_commit(m->repos[1].files, k_past_chosen, k_past_one);
        if (days && !str_eq(name, "commit")) files_show_commit(m->repos[1].files, {}); // it is there for when one is chosen
        Sheets* sheets = repo_sheets(m, &m->repos[1]);
        if (page) sheets_invent(sheets, k_notes, "README.md", k_readme, k_readme_hunks);
        else if (drawing) sheets_invent(sheets, k_notes, "tests/golden/volume.svg", k_drawing, "");
        else if (html) { // (tests/golden/temi.html)
            sheets_invent(sheets, str_eq(name, "indica") ? "docs/temi.html:34 \xC2\xAB" "12:00\xC2\xBB pi\xC3\xB9 grande, e in grassetto\n" : k_notes, str_eq(name, "sito") ? "http://localhost:4200/temi" : "docs/temi.html", "<!DOCTYPE html>\n<html lang=\"it\">\n", "");
            html_invent(str_eq(name, "indica") ? "tests/golden/temi-indica.png" : str_eq(name, "ritocca") ? "tests/golden/temi-ritocca.png" : "tests/golden/temi.png");
        }
        else if (razor) sheets_invent(sheets, k_notes, "src/Misure.razor", k_razor, "");
        else sheets_invent(sheets, k_notes, "src/tema.cpp", k_code, k_hunks);
        if (picture) sheets_invent_picture(sheets, "assets/orbit2.png");
        sheets->current = file ? sheets->count - 1 : 0;
        sheets->take_focus = notes;
        edit::Document& notes_text = sheets->items[0]->text;
        notes_text.caret.at = notes_text.caret.anchor = 60;
        if (str_eq(name, "scontro")) { // written in here, and by another program
            sheets->items[1]->text.on_disk = edit::OnDisk::Changed;
            edit::buffer_unsaved(&sheets->items[1]->text.buffer);
        }
    }
    chat_talk_invent(&chat_at(m, 0, 0), k_talk_terminal);
    chat_talk_invent(&chat_at(m, 2, 0), k_talk_done);
    if (runs) chat_talk_invent(&chat_at(m, 1, 2), k_talk_goes_by_itself);
    if (tried) {
        constexpr const char* k_tried[] = {k_talk_tried, k_talk_tried_before, k_talk_tried_in_vain};
        for (u32 i = 0; i < 3; ++i) chat_talk_invent(&chat_at(m, 1, i), k_tried[i]);
    }
    for (u32 i = 0; i < min_of(m->repos[1].count, 2u) && !tried; ++i) {
        Chat& chat = chat_at(m, 1, i);
        if (!chat.claude) continue;
        if (cut) {
            const bool clock = i != (reads ? 0u : 1u);
            chat_talk_invent(&chat, reads ? clock ? k_talk_clock : k_talk_theme : clock ? k_talk_theme : k_talk_at_work);
            continue;
        }
        if (reads) {
            chat_talk_invent(&chat, i ? k_talk_theme : k_talk_clock_asks);
            continue;
        }
        if (runs) {
            chat_talk_invent(&chat, i ? k_talk_theme : k_talk_at_work);
            continue;
        }
        chat_talk_invent(&chat, many ? i ? k_talk_goes_on : k_talk_many : chat.unseen ? i ? k_talk_clock_asks : k_talk_asks : i ? k_talk_clock : k_talk_theme);
    }
    if (str_begins(name, "fuori")) { // one that works in a row, one that waits whole; and with "fuori-tutte" the last one too
        chat_at(m, 1, 0).away.row = true;
        for (u32 i = 0; i < (str_eq(name, "fuori-tutte") ? 3u : 2u); ++i) chat_go_away(m, 1, i);
    }
}

} // namespace orbit
