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

} // namespace

void scene_make(Model* m, Str name) {
    if (str_eq(name, "niente")) return;
    add_repo(m, "Celere");
    add_repo(m, "Ledge");
    add_repo(m, "Stilo");
    m->current = 1;
    if (str_eq(name, "vuoto")) return;
    add_chat(m, 0, "Terminale", Doing::Working);
    add_chat(m, 2, "Ricerca nei file", Doing::Resting);
    if (str_eq(name, "lavora")) {
        add_chat(m, 1, "Tema chiaro", Doing::Working);
        add_chat(m, 1, "Orologio con i secondi", Doing::Resting);
    } else if (str_eq(name, "aspetta")) {
        add_chat(m, 1, "Tema chiaro", Doing::Resting, true);
        add_chat(m, 1, "Orologio con i secondi", Doing::Working);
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
}

} // namespace orbit
