// The parts of commit.h that are plain computations.

#include "commit.h"

#include "talk_line.h"

namespace orbit {

u32 commit_rows(const CommitFile* files, u32 count, const i32* chats, u32 chat_count, CommitRow* rows) {
    u32 made = 0, groups = 0;
    for (u32 c = 0; c <= chat_count; ++c) {
        const i32 chat = c < chat_count ? chats[c] : -1;
        const u32 title = made;
        for (u32 i = 0; i < count; ++i) {
            if (files[i].chat != chat) continue;
            if (made == title) rows[made++] = {-1, chat};
            rows[made++] = {static_cast<i32>(i), chat};
        }
        groups += made != title;
    }
    if (groups == 1 && rows[0].chat < 0) { // nobody's, and nothing else: there is nothing to say of them
        for (u32 i = 1; i < made; ++i) rows[i - 1] = rows[i];
        --made;
    }
    return made;
}

Str commit_problem(Str said) {
    Str last, line;
    for (Str rest = said; next_line(&rest, &line);) {
        line = str_trim(line);
        if (str_begins(line, "fatal: ") || str_begins(line, "error: ")) {
            if (str_has(line, "index.lock")) return "Un altro programma sta usando git qui: riprova tra poco";
            if (str_has(line, "partial commit during a merge")) return "C'\xC3\xA8 un'unione da finire: prima quella";
            if (str_has(line, "auto-detect email") || str_has(line, "empty ident")) return "git non sa chi sei: mancano user.name e user.email";
            return Str(line.ptr + 7, line.len - 7);
        }
        if (line.len && !str_begins(line, "warning: ") && !str_begins(line, "hint: ")) last = line;
    }
    return last;
}

} // namespace orbit
