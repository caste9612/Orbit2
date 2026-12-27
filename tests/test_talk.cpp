#include "talk.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {
constexpr const char* k_asks = R"({"parentUuid":null,"isSidechain":false,"type":"user","message":{"role":"user","content":"  Aggiungi un tema\n\nchiaro  alla barra. "},"origin":{"kind":"human"}})";
void writes(Talk* t, const char* tool, const char* path, const char* call) {
    char line[900];
    format(line, sizeof(line), R"({"type":"assistant","isSidechain":false,"message":{"role":"assistant","content":[{"type":"text","text":"Ecco"},{"type":"tool_use","id":"%s","name":"%s","input":{"file_path":"%s","content":"\"type\":\"user\" {["}}]}})", call, tool, path);
    talk_line(t, line);
}
void answers(Talk* t, const char* call, bool error) {
    char line[400];
    format(line, sizeof(line), R"({"type":"user","message":{"role":"user","content":[{"tool_use_id":"%s","type":"tool_result","content":"fatto","is_error":%s}]}})", call, error ? "true" : "false");
    talk_line(t, line);
}
} // namespace

TEST(talk_says_what_was_asked_and_what_it_writes) {
    static Talk t;
    new (&t) Talk();
    talk_line(&t, k_asks);
    CHECK(str_eq(t.asked, "Aggiungi un tema chiaro alla barra.") && t.count == 0);
    writes(&t, "Edit", "D:\\\\Ledge\\\\src\\\\tema.cpp", "uno");
    CHECK(t.count == 1 && str_eq(t.files[0].path, "D:\\Ledge\\src\\tema.cpp") && t.files[0].writing());
    answers(&t, "uno", false);
    CHECK(t.count == 1 && !t.files[0].writing());
    writes(&t, "Write", "D:\\\\Ledge\\\\src\\\\nuovo.h", "due");
    writes(&t, "Edit", "D:\\\\Ledge\\\\src\\\\tema.cpp", "tre");
    CHECK(t.count == 2 && str_eq(t.files[0].path, "D:\\Ledge\\src\\tema.cpp") && t.files[1].writing());
    answers(&t, "due", true); // refused: it was not written
    CHECK(t.count == 1 && t.files[0].writing());
    writes(&t, "Read", "D:\\\\Ledge\\\\README.md", "quattro");
    CHECK(t.count == 1);
    talk_line(&t, k_asks); // another turn: what it had touched stays, until it touches something else
    CHECK(t.count == 1 && t.before && !t.files[0].writing());
    talk_line(&t, k_asks);
    CHECK(t.count == 1 && t.before);
    writes(&t, "Write", "D:\\\\Ledge\\\\src\\\\altro.h", "cinque");
    CHECK(t.count == 1 && !t.before && t.since == t.began && str_eq(t.files[0].path, "D:\\Ledge\\src\\altro.h"));
}

TEST(talk_leaves_out_what_the_user_has_not_said) {
    static Talk t;
    new (&t) Talk();
    talk_line(&t, k_asks);
    constexpr const char* k_not_said[] = {R"({"type":"user","isMeta":true,"message":{"content":"Nota"}})", R"({"type":"user","isSidechain":true,"message":{"content":"Un altro agente"}})",
                             R"({"type":"user","isCompactSummary":true,"message":{"content":"Riassunto"}})", R"({"type":"user","origin":{"kind":"task-notification"},"message":{"content":"Avviso"}})",
                             R"({"type":"user","message":{"content":"<command-name>/model</command-name>"}})", R"({"type":"last-prompt","lastPrompt":"\"type\":\"user\""})", R"({"type":"user"})", "", "{", R"({"type":"user","message":{"content":[}})"};
    for (const char* line : k_not_said) talk_line(&t, line);
    CHECK(str_eq(t.asked, "Aggiungi un tema chiaro alla barra."));
    talk_line(&t, R"({"type":"user","message":{"content":[{"type":"image","source":{}},{"type":"text","text":"Guarda qui"}]}})");
    CHECK(str_eq(t.asked, "Guarda qui"));
}

TEST(talk_has_room_for_so_many_files) {
    static Talk t;
    new (&t) Talk();
    for (u32 i = 0; i < k_most_touched + 5; ++i) {
        char path[40];
        format(path, sizeof(path), "C:/f%u", i);
        writes(&t, "Write", path, "x");
        answers(&t, "x", false);
    }
    CHECK(t.count == k_most_touched && t.others == 5 && str_eq(t.files[0].path, "C:/f28"));
}

TEST(talk_finds_the_question_a_text_ends_with) {
    const auto asks = [](const char* text, const char* question) { return str_eq(closing_question(text), question); };
    CHECK(asks("Fatto. Vuoi che lo colleghi al menu?", "Vuoi che lo colleghi al menu?"));
    CHECK(asks("Il tema **0.3.0** funziona.\n\n**Pronto.** Lo pubblico adesso, con a.cpp?\n", "Lo pubblico adesso, con a.cpp?"));
    CHECK(asks("Come procediamo?\n\n1. Il primo\n2. Il secondo", "Come procediamo?")); // the choices come after it
    CHECK(asks("- Uno\n- Lo tolgo (\"src/x\")?", "Lo tolgo (\"src/x\")?"));
    CHECK(asks("Vuoi \xC2\xABsubito?\xC2\xBB", "Vuoi \xC2\xABsubito?\xC2\xBB"));
    CHECK(asks("Tutto a posto.", "") && asks("", "") && asks("?", ""));
    CHECK(asks("Apri https://esempio.invalid/?a=1 e guarda.", "") && asks("```\nwhat ?\nch?\n```", ""));
    CHECK(asks("| Che cosa | Va? |", ""));
    char far[800] = "Lo faccio? ";
    for (usize i = std::strlen(far); i + 1 < sizeof(far); ++i) far[i] = (i % 9) != 0 ? 'a' : ' ';
    far[sizeof(far) - 1] = 0;
    CHECK(asks(far, "")); // it goes on with something else
}

TEST(talk_takes_the_first_words_of_a_text) {
    const auto first = [](const char* text, const char* words) { return str_eq(first_words(text), words); };
    CHECK(first("Il tema 0.3.0 funziona in a.cpp. Poi il resto.", "Il tema 0.3.0 funziona in a.cpp."));
    CHECK(first("Fatto. Ora provo la tastiera. E poi?", "Fatto. Ora provo la tastiera.")); // the first is too short to say anything
    CHECK(first("## Riassunto\n\n| a | b |\n---\n- Il primo pezzo\n", "Il primo pezzo") && first("```\ncodice\n```\nDopo", "Dopo") && first("\n \n", ""));
}

TEST(talk_knows_how_a_turn_ends) {
    static Talk t;
    new (&t) Talk();
    talk_line(&t, k_asks);
    talk_line(&t, R"({"type":"assistant","timestamp":"2026-12-27T10:08:25.033Z","message":{"type":"message","content":[{"type":"text","text":"Ora provo la tastiera, va bene?"}],"stop_reason":"tool_use"}})");
    CHECK(str_eq(t.said, "Ora provo la tastiera, va bene?") && !t.question[0] && !t.ended && t.when == 1798366105);
    talk_line(&t, R"({"type":"assistant","message":{"content":[{"type":"tool_use","id":"p","name":"Bash","input":{"command":"ls","description":"Prova la tastiera"}}]}})");
    CHECK(str_eq(t.wants, "Prova la tastiera") && !t.chooses);
    answers(&t, "p", false);
    CHECK(!t.wants[0]);
    talk_line(&t, R"({"type":"assistant","message":{"content":[{"type":"text","text":"Il **tema** funziona e si sceglie.\n\nDeve seguire `Windows`?"}],"stop_reason":"end_turn"}})");
    CHECK(t.ended && !t.stopped && str_eq(t.said, "Il tema funziona e si sceglie.") && str_eq(t.question, "Deve seguire Windows?"));
    talk_line(&t, R"x({"type":"system","subtype":"away_summary","content":"Il tema \u00e8 pronto. (turn off recaps in /config)"})x");
    CHECK(str_eq(t.recap, "Il tema \xC3\xA8 pronto."));
    talk_line(&t, k_asks); // answered: another turn
    CHECK(!t.question[0] && !t.ended && !t.recap[0] && !t.said[0]);
    writes(&t, "Edit", "C:/a", "x");
    talk_line(&t, R"({"type":"user","message":{"content":[{"type":"text","text":"[Request interrupted by user for tool use]"}]}})");
    CHECK(t.stopped && t.ended && str_eq(t.asked, "Aggiungi un tema chiaro alla barra.") && t.count == 1 && !t.files[0].writing());
    talk_line(&t, k_asks);
    talk_line(&t, R"({"type":"assistant","isApiErrorMessage":true,"message":{"content":[{"type":"text","text":"API Error: 529 Overloaded"}],"stop_reason":"stop_sequence"}})");
    CHECK(t.failed && t.ended && str_eq(t.said, "API Error: 529 Overloaded"));
}

TEST(talk_has_the_choice_that_is_open) {
    static Talk t;
    new (&t) Talk();
    talk_line(&t, k_asks);
    talk_line(&t, R"x({"type":"assistant","message":{"content":[{"type":"tool_use","id":"q","name":"AskUserQuestion","input":{"questions":[{"question":"Quale \u00abtema\u00bb?","options":[{"label":"Chiaro (Consigliato)","description":"x"},{"label":"Scuro"}]},{"question":"Altro?","options":[]}]}}]}})x");
    CHECK(t.chooses && str_eq(t.question, "Quale \xC2\xABtema\xC2\xBB?") && t.option_count == 2 && str_eq(t.options[1], "Scuro") && !t.ended);
    answers(&t, "altro", false);
    CHECK(t.chooses);
    answers(&t, "q", false);
    CHECK(!t.chooses && !t.question[0]);
    constexpr const char* k_inputs[] = {"{}", R"({"questions":"a"})", R"({"questions":[]})", R"({"questions":[1]})", R"({"questions":[{"options":[{"label":1}]}]})"};
    for (const char* input : k_inputs) { // whatever is written there
        char line[300];
        format(line, sizeof(line), R"({"type":"assistant","message":{"content":[{"type":"tool_use","id":"q","name":"AskUserQuestion","input":%s}]}})", input);
        talk_line(&t, line);
        CHECK(!t.chooses && !t.question[0]);
    }
}

TEST(talk_reads_the_time) {
    CHECK(unix_time("1970-01-01T00:00:00Z") == 0 && unix_time("1970-01-02T00:00:01.5Z") == 86401);
    CHECK(unix_time("2024-02-29T12:00:00.000Z") == 1709208000 && unix_time("2026-12-27T10:08:25.033Z") == 1798366105);
    constexpr const char* k_others[] = {"", "2026-12-27", "2026-13-27T10:08:25.033Z", "2026-12-27T10:08:25+01:00", "aaaa-12-27T10:08:25.033Z", "2026-12-27T1x:08:25.033Z"};
    for (const char* other : k_others) CHECK(unix_time(other) == 0);
}

TEST(talk_knows_the_files_a_command_has_written) {
    static Talk t;
    new (&t) Talk();
    talk_line(&t, R"({"type":"user","timestamp":"2026-12-27T10:08:25.033Z","message":{"content":"Aggiungi un tema."}})");
    CHECK(t.began == 1798366105);
    writes(&t, "Write", "D:\\\\Ledge\\\\src\\\\nuovo.h", "a");
    talk_line(&t, R"({"type":"user","timestamp":"2026-12-27T10:09:25.033Z","message":{"content":[{"type":"tool_result","tool_use_id":"b"}]},"toolUseResult":{"stdout":"\"changedFiles\"","bashEditDiff":{"files":[{"filePath":"D:\\x"}],"changedFiles":["D:\\Ledge\\src\\tema.cpp","D:\\Ledge\\perch\u00e9.md"],"createdFiles":["D:\\Ledge\\perch\u00e9.md"]}}})");
    CHECK(t.count == 3 && str_eq(t.files[0].path, "D:\\Ledge\\perch\xC3\xA9.md") && str_eq(t.files[1].path, "D:\\Ledge\\src\\tema.cpp") && !t.files[0].writing());
    CHECK(t.files[2].writing() && t.began == 1798366105 && t.when == 1798366165);
    constexpr const char* k_results[] = {R"("testo")", "{}", R"({"bashEditDiff":null})", R"({"bashEditDiff":{"changedFiles":"a"}})", R"({"bashEditDiff":{"changedFiles":[1,{},[],""]}})"}; // whatever is written there
    for (const char* result : k_results) {
        char line[300];
        format(line, sizeof(line), R"({"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"b"}]},"toolUseResult":%s})", result);
        talk_line(&t, line);
    }
    CHECK(t.count >= 3 && str_eq(t.files[t.count - 1].path, "D:\\Ledge\\src\\nuovo.h"));
}

TEST(talk_has_the_files_of_the_agents_it_has_sent) {
    static Talk t;
    new (&t) Talk();
    talk_line(&t, R"({"type":"user","timestamp":"2026-12-27T10:08:25.033Z","message":{"content":"Aggiungi un tema."}})");
    writes(&t, "Edit", "D:\\\\Ledge\\\\src\\\\tema.cpp", "uno");
    const auto theirs = [](const char* minute, const char* path, const char* call) {
        char line[900];
        format(line, sizeof(line), R"({"type":"assistant","isSidechain":true,"timestamp":"2026-12-27T10:%s:25.033Z","message":{"content":[{"type":"text","text":"Va bene?"},{"type":"tool_use","id":"%s","name":"Write","input":{"file_path":"%s","description":"altro"}}],"stop_reason":"end_turn"}})", minute, call, path);
        helper_line(&t, line);
    };
    theirs("07", "D:\\\\Ledge\\\\prima.h", "a"); // before the chat was asked
    CHECK(t.count == 1);
    theirs("09", "D:\\\\Ledge\\\\src\\\\aiuto.h", "b");
    CHECK(t.count == 2 && str_eq(t.files[0].path, "D:\\Ledge\\src\\aiuto.h") && t.files[0].writing());
    CHECK(!t.question[0] && !t.ended && str_eq(t.said, "Ecco") && str_eq(t.asked, "Aggiungi un tema.")); // its words are not of the chat
    helper_line(&t, R"({"type":"user","isSidechain":true,"timestamp":"2026-12-27T10:09:26.033Z","message":{"content":[{"type":"tool_result","tool_use_id":"b"}]},"toolUseResult":{"bashEditDiff":{"changedFiles":["D:\\Ledge\\src\\comando.h"]}}})");
    CHECK(t.count == 3 && str_eq(t.files[0].path, "D:\\Ledge\\src\\comando.h") && !t.files[1].writing() && t.files[2].writing());
    helper_line(&t, R"({"type":"user","isSidechain":true,"timestamp":"2026-12-27T10:09:27.033Z","message":{"content":"Un compito, a parole"}})");
    helper_line(&t, "{\"type\":\"assistant\"");
    CHECK(t.count == 3 && str_eq(t.asked, "Aggiungi un tema."));
}

TEST(past_chats_have_a_name_and_the_last_request) {
    PastChat p;
    past_line(&p, R"({"type":"ai-title","aiTitle":"Tema chiaro","sessionId":"x"})");
    past_line(&p, R"({"type":"last-prompt","lastPrompt":"Aggiungi un tema.\nSubito","sessionId":"x"})");
    past_line(&p, R"({"type":"last-prompt","leafUuid":"x"})");
    past_line(&p, R"({"type":"last-prompt","lastPrompt":"<command-name>/clear</command-name>"})");
    past_line(&p, R"({"type":"user","message":{"content":"\"type\":\"ai-title\""}})");
    CHECK(str_eq(p.title, "Tema chiaro") && str_eq(p.asked, "Aggiungi un tema. Subito") && !p.named);
    past_line(&p, R"({"type":"custom-title","customTitle":"La barra"})");
    past_line(&p, R"({"type":"ai-title","aiTitle":"Un altro"})"); // the user's own stays
    CHECK(str_eq(p.title, "La barra") && p.named);
    past_line(&p, R"({"type":"ai-title"})");
    past_line(&p, "niente");
    CHECK(str_eq(p.title, "La barra"));
}
