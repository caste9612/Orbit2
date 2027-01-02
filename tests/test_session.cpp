#include "celere/core/arena.h"
#include "session.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {
constexpr const char* k_id = "5f0c1a2b-3c4d-4e5f-8a9b-0c1d2e3f4a5b";
}

TEST(session_comes_back_as_it_was) {
    Scratch scratch;
    SavedSession* s = push_new<SavedSession>(scratch.arena);
    SavedSession* back = push_new<SavedSession>(scratch.arena);
    s->count = 2;
    s->current = 1;
    format(s->repos[0].folder, sizeof(s->repos[0].folder), "D:\\Progetti\\Con uno spazio");
    format(s->repos[1].folder, sizeof(s->repos[1].folder), "D:\\Citt\xC3\xA0");
    s->explorer = 300;
    s->lettering.size = 17;
    s->editor.size = 11;
    s->as_text = s->wrap = true;
    s->updates_itself = false;
    s->notices.of[0].sound = false;
    CHECK(keys_read("keys git Ctrl+Shift+B", &s->keys));
    format(s->editor.family, sizeof(s->editor.family), "Consolas");
    format(s->lettering.family, sizeof(s->lettering.family), "JetBrains Mono");
    s->repos[1].color = 5;
    s->repos[1].columns = 6;
    for (u32 i = 0; i < k_most_in_repo; ++i) s->repos[1].wide[i] = 1000 + i, s->repos[1].tall[i] = 900 + i;
    s->repos[1].count = 3;
    s->repos[1].current = 2;
    for (u32 i = 0; i < 3; i += 2) format(s->repos[1].chats[i].session, sizeof(SavedChat::session), "%s", k_id);
    format(s->repos[1].chats[0].name, sizeof(SavedChat::name), "Pi\xC3\xB9 nomi, uno lungo");
    s->repos[1].chats[1].claude = false;
    s->repos[1].chats[2].heard = 0x0F20ABCD;
    s->repos[1].chats[2].reads = true;
    s->repos[1].chats[2].away = {true, true, false, -1900, 40, 620, 560};
    s->repos[1].chats[1].away = {false, false, true, 10, 20, 700, 500}; // it was, and it is back
    s->repos[1].chats[2].writes = "S\xC3\xAC, in C:\\nuova\\:\n\n  le prove\\n";
    format(s->repos[1].chats[2].asks, sizeof(SavedChat::asks), "Lo aggiungo anche alle prove?");
    format(s->repos[1].chats[1].own, sizeof(s->repos[1].chats[1].own), "I turni");
    s->repos[1].one = true;
    s->repos[1].beside = 420;
    s->repos[1].beside_open = true;
    s->repos[1].file_count = 2;
    format(s->repos[1].files[0], sizeof(s->repos[1].files[0]), "src/con uno spazio.cpp");
    format(s->repos[1].files[1], sizeof(s->repos[1].files[1]), "LEGGIMI.md");
    s->repos[1].sheet = 2;
    s->repos[1].notes = {3, 40};
    s->repos[1].at[1] = {0, 7};
    s->repos[1].folders = "src\nsrc/con uno spazio\n";
    format(s->repos[1].run.name, sizeof(RunEntry::name), "Dev");
    format(s->repos[1].run.folder, sizeof(RunEntry::folder), "web app");
    format(s->repos[1].run.command, sizeof(RunEntry::command), "cd a\\b\nnpm run dev");
    s->repos[1].below = 350;
    s->repos[1].chats[2].talked = s->repos[1].chats[2].cut = true;
    format(s->repos[1].chats[2].folder, sizeof(SavedChat::folder), "D:\\Citt\xC3\xA0\\web app");
    session_read(session_write(*s, scratch.arena), back, scratch.arena);
    CHECK(back->count == 2 && back->current == 1 && back->explorer == 300);
    CHECK(back->lettering.size == 17 && str_eq(back->lettering.family, "JetBrains Mono"));
    CHECK(back->as_text && back->wrap && !back->updates_itself);
    CHECK(back->keys.count == 1 && str_eq(back->keys.of[0].word, "git") && back->keys.of[0].keys.key == Key::B);
    CHECK(back->notices.of[0].here && !back->notices.of[0].sound && back->notices.of[1].windows);
    CHECK(back->editor.size == 11 && str_eq(back->editor.family, "Consolas"));
    CHECK(back->repos[1].columns == 6 && back->repos[0].columns == 0);
    CHECK(back->repos[1].color == 5 && back->repos[1].wide[5] == 1005 && back->repos[1].tall[0] == 900 && back->repos[0].wide[0] == 0 && back->repos[0].color == 0);
    CHECK(str_eq(back->repos[0].folder, s->repos[0].folder) && back->repos[0].count == 0);
    CHECK(str_eq(back->repos[1].folder, s->repos[1].folder) && back->repos[1].count == 3 && back->repos[1].current == 2);
    CHECK(back->repos[1].chats[0].claude && str_eq(back->repos[1].chats[0].name, s->repos[1].chats[0].name));
    CHECK(!back->repos[1].chats[1].claude);
    CHECK(str_eq(back->repos[1].chats[2].session, k_id) && !back->repos[1].chats[2].name[0]);
    CHECK(str_eq(back->repos[1].chats[1].own, "I turni") && !back->repos[1].chats[0].own[0] && back->repos[1].one && !back->repos[0].one);
    CHECK(back->repos[1].chats[2].heard == 0x0F20ABCD && !back->repos[1].chats[0].heard && back->repos[1].chats[2].reads && !back->repos[1].chats[0].reads);
    const Away &out = back->repos[1].chats[2].away, &was = back->repos[1].chats[1].away;
    CHECK(out.is && out.row && !out.above && out.x == -1900 && out.y == 40 && out.width == 620 && out.height == 560);
    CHECK(!was.is && !was.row && was.above && was.x == 10 && was.width == 700 && !back->repos[1].chats[0].away.width);
    CHECK(str_eq(back->repos[1].chats[2].writes, s->repos[1].chats[2].writes) && !back->repos[1].chats[0].writes.len);
    CHECK(str_eq(back->repos[1].chats[2].asks, "Lo aggiungo anche alle prove?") && !back->repos[1].chats[0].asks[0]);
    CHECK(back->repos[1].beside == 420 && back->repos[1].beside_open && back->repos[1].file_count == 2 && back->repos[1].sheet == 2 && !back->repos[0].beside);
    CHECK(str_eq(back->repos[1].files[0], "src/con uno spazio.cpp") && str_eq(back->repos[1].files[1], "LEGGIMI.md"));
    CHECK(back->repos[1].notes.top == 3 && back->repos[1].notes.caret == 40 && !back->repos[0].notes.caret);
    CHECK(!back->repos[1].at[0].caret && !back->repos[1].at[1].top && back->repos[1].at[1].caret == 7);
    CHECK(str_eq(back->repos[1].folders, s->repos[1].folders) && !back->repos[0].folders.len);
    CHECK(str_eq(back->repos[1].run.name, "Dev") && run_same(back->repos[1].run, s->repos[1].run) && back->repos[1].below == 350);
    CHECK(!back->repos[0].run.command[0] && !back->repos[0].below);
    CHECK(back->repos[1].chats[2].talked && !back->repos[1].chats[0].talked);
    CHECK(back->repos[1].chats[2].cut && !back->repos[1].chats[0].cut);
    CHECK(str_eq(back->repos[1].chats[2].folder, s->repos[1].chats[2].folder) && !back->repos[1].chats[0].folder[0]);
}

TEST(session_that_is_not_whole) {
    Scratch scratch;
    SavedSession* s = push_new<SavedSession>(scratch.arena);
    CHECK(session_whole(session_write(*s, scratch.arena))); // nothing was open: that is something to know too
    s->count = 1;
    format(s->repos[0].folder, sizeof(s->repos[0].folder), "D:\\a\\front 0");
    const Str text = session_write(*s, scratch.arena);
    CHECK(session_whole(text));
    CHECK(!session_whole(Str(text.ptr, 18))); // cut
    CHECK(!session_whole(""));
    char zeros[64] = {};
    CHECK(!session_whole(Str(zeros, sizeof(zeros)))); // what a disk leaves when the power goes
}

TEST(session_name_of_a_folder_kept) {
    CHECK(key_of_path("D:\\Progetti\\Misure") == key_of_path("d:/progetti/misure"));
    CHECK(key_of_path("D:\\Progetti\\Misure") != key_of_path("D:\\Progetti\\Misura"));
}

TEST(session_full_has_room) {
    Scratch scratch;
    SavedSession* s = push_new<SavedSession>(scratch.arena);
    SavedSession* back = push_new<SavedSession>(scratch.arena);
    s->count = k_most_repos;
    for (SavedRepo& repo : s->repos) {
        std::memset(repo.folder, 'a', sizeof(repo.folder) - 1);
        repo.count = k_most_in_repo;
        repo.current = k_most_in_repo - 1;
        repo.beside = 900;
        repo.file_count = repo.sheet = k_most_files;
        repo.notes = {1u << 30, 1u << 30};
        for (LinePlace& at : repo.at) at = repo.notes;
        repo.folders = "a\nb\nc\nd\ne\nf\ng\nh\n"; // the most that is added to each letter
        for (auto& file : repo.files) std::memset(file, 'c', sizeof(file) - 1);
        for (SavedChat& chat : repo.chats) {
            format(chat.session, sizeof(chat.session), "%s", k_id);
            std::memset(chat.name, 'b', sizeof(chat.name) - 1);
            std::memset(chat.own, 'b', sizeof(chat.own) - 1);
            std::memset(chat.asks, 'b', sizeof(chat.asks) - 1);
            chat.heard = 0xFFFFFFFF;
            chat.talked = chat.cut = true;
            std::memset(chat.folder, 'd', sizeof(chat.folder) - 1);
            chat.away = {true, true, false, -99999, -99999, 99999, 99999};
        }
    }
    session_read(session_write(*s, scratch.arena), back, scratch.arena);
    CHECK(back->count == k_most_repos);
    CHECK(str_eq(back->repos[k_most_repos - 1].chats[k_most_in_repo - 1].name, s->repos[0].chats[0].name));
    CHECK(str_eq(back->repos[k_most_repos - 1].files[k_most_files - 1], s->repos[0].files[0]) && back->repos[0].sheet == k_most_files);
    CHECK(back->repos[k_most_repos - 1].at[k_most_files - 1].caret == 1u << 30 && str_eq(back->repos[k_most_repos - 1].folders, s->repos[0].folders));
    CHECK(str_eq(back->repos[k_most_repos - 1].chats[k_most_in_repo - 1].folder, s->repos[0].chats[0].folder));
}

TEST(session_touched_by_hand_does_no_harm) {
    Scratch scratch;
    SavedSession* s = push_new<SavedSession>(scratch.arena);
    session_read("chat 5f0c1a2b-3c4d-4e5f-8a9b-0c1d2e3f4a5b senza repository\nrepo\nrepo D:\\a\r\nchat non-un-numero\nchat 5f0c1a2b-3c4d-4e5f-8a9b-0c1d2e3f4a5b\n"
                 "altro\ncurrent 9\nfront -3\n",
                 s, scratch.arena);
    CHECK(s->count == 1 && s->current == 0);
    CHECK(str_eq(s->repos[0].folder, "D:\\a"));
    CHECK(s->repos[0].count == 1 && s->repos[0].current == 0);
    session_read("", s, scratch.arena);
    CHECK(s->count == 0);
}
