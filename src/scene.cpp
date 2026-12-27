#include "scene.h"

namespace orbit {
namespace {

constexpr const char* k_asked = "\x1b[?25l\x1b[H\x1b[2J\x1b[48;5;237m\x1b[38;5;250m > Aggiungi un tema chiaro alla barra. \x1b[0m\r\n\r\n"
                                "\x1b[1m\xE2\x97\x8F\x1b[0m Va bene. Preparo i colori chiari, poi li collego\r\n  alle impostazioni.\r\n\r\n"
                                "\x1b[32m\xE2\x97\x8F\x1b[0m \x1b[1mWrite\x1b[0m(src/tema_chiaro.h)\r\n  \xE2\x8E\xBF  Wrote 24 lines\r\n\r\n";
constexpr const char* k_works = "\x1b[38;5;173m\xE2\x9C\xBB Scrivo i colori\xE2\x80\xA6 (32s)\x1b[0m\r\n\r\n";
constexpr const char* k_done = "\x1b[1m\xE2\x97\x8F\x1b[0m Il tema chiaro funziona. Si sceglie dalle\r\n  impostazioni.\r\n\r\n"
                               "  La barra deve seguire il tema di Windows?\r\n\r\n";
constexpr const char* k_prompt = "\x1b[38;5;244m\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\xE2\x94\x80\x1b[0m\r\n> \x1b[?25h";

constexpr const char* k_shell = "\x1b[?25l\x1b[H\x1b[2J\x1b[34mLedge\x1b[0m \x1b[35mmain\x1b[0m \x1b[32m\xE2\x9D\xAF\x1b[0m git log --oneline -3\r\n\x1b[33m9f31c2a\x1b[0m Volume: una riga per dispositivo\r\n"
                                "\x1b[33m51d07be\x1b[0m Due monitor, una barra ciascuno\r\n\x1b[33mc80e914\x1b[0m Orologio con la data\r\n\x1b[34mLedge\x1b[0m \x1b[35mmain\x1b[0m \x1b[32m\xE2\x9D\xAF\x1b[0m \x1b[?25h";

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
    term::terminal_feed(chat.terminal, k_asked);
    term::terminal_feed(chat.terminal, doing == Doing::Working ? k_works : k_done);
    term::terminal_feed(chat.terminal, k_prompt);
    m->repos[repo].chats[m->repos[repo].count++] = at;
    return chat;
}

constexpr const char* k_paths = "docs/\nsrc/\ntests/\n.gitignore\nicona.png\nopzioni.json\nverifica.ps1\ndocs/temi.md\ndocs/uso.md\nsrc/pannelli/\n"
                                "src/barra.cpp\nsrc/impostazioni.cpp\nsrc/main.cpp\nsrc/tema.cpp\nsrc/tema_chiaro.cpp\nsrc/tema_chiaro.h\nbuild/\n";
constexpr const char* k_status = "# branch.head main\n? docs/temi.md\n1 .M N 1 1 1 a b opzioni.json\n1 .M N 1 1 1 a b src/barra.cpp\n1 .M N 1 1 1 a b src/impostazioni.cpp\n"
                                 "1 .M N 1 1 1 a b src/tema.cpp\n1 A. N 1 1 1 a b src/tema_chiaro.cpp\n1 A. N 1 1 1 a b src/tema_chiaro.h\n1 .D N 1 1 1 a b src/tema_vecchio.cpp\n! build/\n";
constexpr const char* k_lines = "38\t0\tdocs/temi.md\n3\t1\topzioni.json\n12\t4\tsrc/barra.cpp\n31\t2\tsrc/impostazioni.cpp\n9\t9\tsrc/tema.cpp\n64\t0\tsrc/tema_chiaro.cpp\n"
                                "24\t0\tsrc/tema_chiaro.h\n0\t40\tsrc/tema_vecchio.cpp\n";
constexpr const char* k_talk_theme = R"({"type":"user","message":{"content":"Aggiungi un tema chiaro alla barra."}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/tema.cpp"}}]}}
{"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"b","name":"Write","input":{"file_path":"C:/esempio/Ledge/src/tema_chiaro.cpp"}}]}}
)";
constexpr const char* k_talk_clock = R"({"type":"user","message":{"content":"Metti i secondi nell'orologio, e fai in modo che si possano togliere dalle impostazioni senza riavviare la barra."}}
{"type":"assistant","message":{"content":[{"type":"tool_use","id":"a","name":"Edit","input":{"file_path":"C:/esempio/Ledge/src/barra.cpp"}}]}}
{"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"a"}]}}
)";

constexpr const char* k_notes = "# Tema chiaro\n\nAggiungi un tema chiaro alla barra.\nUsa gli stessi grigi di Stilo, e non toccare le icone.\n\nSi sceglie dalle impostazioni.\n\n"
                                "# Due monitor\n\nLa barra deve comparire su tutti e due, ognuna con il suo volume.\n\n# Per dopo\n\n- orologio con i secondi\n- provare su un portatile\n";
constexpr const char* k_code = "#include \"tema.h\"\n\nTema tema_scelto(const Impostazioni& i) {\n    if (i.tema == Scelta::Chiaro) {\n        return tema_chiaro();\n    }\n    return tema_scuro();\n}\n\n"
                               "// I colori della barra, e di ci\xC3\xB2 che le sta sopra.\nvoid tema_applica(const Tema& t) {\n    barra_colora(t.fondo, t.testo);\n    if (t.contrasto) bordo_netto();\n}\n\n"
                               "static Tema tema_scuro() {\n    Tema t;\n    t.fondo = 0x18181A;\n    t.testo = 0xDCDCE0;\n    return t;\n}\n";
constexpr const char* k_hunks = "@@ -3,0 +4,3 @@\n@@ -9 +12 @@\n@@ -16,2 +18,0 @@\n";

} // namespace

void scene_make(Model* m, Str name) {
    if (str_eq(name, "niente")) return;
    add_repo(m, "Celere");
    add_repo(m, "Ledge");
    add_repo(m, "Stilo");
    m->repos[0].color = 1;
    m->repos[2].color = 2;
    m->current = 1;
    if (str_eq(name, "vuoto")) {
        m->repos[1].files = files_open(m->repos[1].folder);
        files_invent(m->repos[1].files, k_paths, "", "# branch.head main\n! build/\n", "", "");
        return;
    }
    add_chat(m, 0, "Terminale", Doing::Working);
    add_chat(m, 2, "Ricerca nei file", Doing::Resting);
    const bool notes = str_eq(name, "appunti"), file = str_eq(name, "file") || str_eq(name, "scontro");
    if (str_eq(name, "lavora") || notes || file) {
        add_chat(m, 1, "Tema chiaro", Doing::Working);
        add_chat(m, 1, "Orologio con i secondi", Doing::Resting);
    } else if (str_eq(name, "aspetta")) {
        add_chat(m, 1, "Tema chiaro", Doing::Working);
        add_chat(m, 1, "Orologio con i secondi", Doing::Resting, true);
        Chat& shell = add_chat(m, 1, "", Doing::Unknown);
        shell.claude = false;
        term::terminal_feed(shell.terminal, k_shell);
        add_chat(m, 2, "Icona", Doing::Asking);
        add_chat(m, 2, "Installer", Doing::Resting, true);
    } else { // "sei", "una"
        add_chat(m, 1, "Tema chiaro", Doing::Resting, true);
        add_chat(m, 1, "Orologio con i secondi", Doing::Working);
        add_chat(m, 1, "Un nome lungo, di quelli che non stanno mai nello spazio che c'\xC3\xA8 sopra una chat", Doing::Resting);
        add_chat(m, 1, "", Doing::Unknown);
        add_chat(m, 1, "Due monitor", Doing::Asking);
        Chat& last = add_chat(m, 1, "Volume", Doing::Resting);
        last.ended = true;
        m->repos[1].one = str_eq(name, "una");
    }
    m->repos[1].files = files_open(m->repos[1].folder);
    files_invent(m->repos[1].files, k_paths, "docs\nsrc\n", k_status, k_lines, "src/tema_chiaro.cpp\n");
    if (notes || file) {
        m->repos[1].beside = true;
        Sheets* sheets = repo_sheets(m, &m->repos[1]);
        sheets_invent(sheets, k_notes, "src/tema.cpp", k_code, k_hunks);
        sheets->current = file ? 1 : 0;
        sheets->take_focus = notes;
        edit::Document& notes_text = sheets->items[0]->text;
        notes_text.caret.at = notes_text.caret.anchor = 60;
        if (str_eq(name, "scontro")) { // written in here, and by another program
            sheets->items[1]->text.on_disk = edit::OnDisk::Changed;
            edit::buffer_unsaved(&sheets->items[1]->text.buffer);
        }
    }
    chat_talk_invent(&chat_at(m, 1, 0), k_talk_theme);
    chat_talk_invent(&chat_at(m, 1, 1), k_talk_clock);
}

} // namespace orbit
