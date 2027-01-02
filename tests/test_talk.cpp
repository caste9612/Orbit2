#include "talk.h"
#include "talk_line.h"
#include "test.h"

#include "celere/core/arena.h"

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

TEST(talk_says_what_is_running) {
    static Talk t;
    new (&t) Talk();
    talk_line(&t, k_asks);
    const auto runs = [&](const char* call, const char* what, const char* more) {
        char line[700], description[200] = "";
        if (what[0]) format(description, sizeof(description), R"(,"description":"%s")", what);
        format(line, sizeof(line), R"({"type":"assistant","timestamp":"2026-12-28T10:00:00.000Z","message":{"content":[{"type":"tool_use","id":"%s","name":"Bash","input":{"command":"ninja"%s%s}}]}})", call, description, more);
        talk_line(&t, line);
    };
    runs("uno", "Compila", "");
    CHECK(t.running_count == 1 && str_eq(t.running[0].what, "Compila") && t.running[0].since == unix_time("2026-12-28T10:00:00.000Z") && !t.running[0].task[0]);
    runs("due", "", ""); // two together: each ends for itself
    CHECK(t.running_count == 2 && str_eq(t.running[1].what, "ninja"));
    answers(&t, "uno", false);
    CHECK(t.running_count == 1 && str_eq(t.running[0].call, "due"));
    answers(&t, "due", true);
    CHECK(t.running_count == 0);
    writes(&t, "Edit", "D:\\\\a.cpp", "tre"); // a file is told in its own place
    CHECK(t.running_count == 0);

    // One that goes on by itself: beyond its answer, the end of the turn and what is asked next, until the notice comes.
    runs("quattro", "Tutte le prove", R"(,"run_in_background":true)");
    talk_line(&t, R"({"type":"user","message":{"content":[{"tool_use_id":"quattro","type":"tool_result","content":"Command running in background"}]},"toolUseResult":{"stdout":"","backgroundTaskId":"b1"}})");
    CHECK(t.running_count == 1 && str_eq(t.running[0].task, "b1"));
    runs("cinque", "Un'altra", "");
    talk_line(&t, R"({"type":"user","message":{"content":[{"type":"text","text":"[Request interrupted by user]"}]}})");
    CHECK(t.running_count == 1 && str_eq(t.running[0].task, "b1"));
    talk_line(&t, k_asks);
    CHECK(t.running_count == 1 && str_eq(t.running[0].what, "Tutte le prove"));
    talk_line(&t, R"({"type":"queue-operation","operation":"enqueue","content":"<task-notification>\n<task-id>b9</task-id>\n<tool-use-id>altro</tool-use-id>\n<status>completed</status>"})");
    CHECK(t.running_count == 1);
    talk_line(&t, R"({"type":"queue-operation","operation":"enqueue","content":"<task-notification>\n<task-id>b1</task-id>\n<tool-use-id>quattro</tool-use-id>\n<status>completed</status>"})");
    CHECK(t.running_count == 0);

    // An agent, whose end is told as if the user had written it; and a command that is stopped.
    talk_line(&t, R"({"type":"assistant","timestamp":"2026-12-28T10:00:00.000Z","message":{"content":[{"type":"tool_use","id":"sei","name":"Agent","input":{"description":"Cerca i difetti","prompt":"..."}}]}})");
    talk_line(&t, R"({"type":"user","message":{"content":[{"tool_use_id":"sei","type":"tool_result","content":"ok"}]},"toolUseResult":{"isAsync":true,"status":"async_launched","agentId":"a77"}})");
    CHECK(t.running_count == 1 && str_eq(t.running[0].task, "a77") && str_eq(t.running[0].what, "Cerca i difetti"));
    talk_line(&t, R"({"type":"user","origin":{"kind":"task-notification"},"message":{"content":"<task-notification>\n<task-id>a77</task-id>\n<status>completed</status>"}})");
    CHECK(t.running_count == 0 && str_eq(t.asked, "Aggiungi un tema chiaro alla barra."));
    runs("sette", "Serve", "");
    talk_line(&t, R"({"type":"user","message":{"content":[{"tool_use_id":"sette","type":"tool_result","content":""}]},"toolUseResult":{"backgroundTaskId":"b2"}})");
    talk_line(&t, R"({"type":"user","message":{"content":[{"tool_use_id":"otto","type":"tool_result","content":""}]},"toolUseResult":{"message":"Successfully stopped task: b2","task_id":"b2","task_type":"local_bash"}})");
    CHECK(t.running_count == 0);
    for (u32 i = 0; i < 20; ++i) runs((i % 2) ? "x" : "y", "Molti", ""); // no more than there is room for
    CHECK(t.running_count == k_most_running);
}

TEST(talk_words_without_the_signs_of_markdown) {
    char out[200];
    const auto plain = [&](Str text) {
        one_line(text, out, sizeof(out), true);
        return Str(out);
    };
    CHECK(str_eq(plain("Il **file** `a.cpp`\n  c'\xC3\xA8"), "Il file a.cpp c'\xC3\xA8"));
    CHECK(str_eq(plain("*Prima* delle (*altre*), e *dopo*."), "Prima delle (altre), e dopo."));
    CHECK(str_eq(plain("2*3 fa 6, a * b, *.cpp"), "2*3 fa 6, a * b, *.cpp"));
    CHECK(str_eq(plain("In [tema.cpp](src/tema.cpp:12), e in [due](b)."), "In tema.cpp, e in due."));
    CHECK(str_eq(plain("[x] fatto, a[1](2 e [solo questo"), "[x] fatto, a[1](2 e [solo questo"));
    CHECK(str_eq(plain("[**uno**](u)"), "uno"));
}

namespace {
void line(Talk* t, const char* type, i32 second, const char* block, const char* more = "") {
    char text[1600];
    format(text, sizeof(text), R"({"type":"%s","timestamp":"2026-12-27T10:%02d:%02d.000Z","message":{"content":[%s]}%s})", type, second / 60, second % 60, block, more);
    talk_line(t, text);
}
void runs(Talk* t, i32 second, const char* call, const char* command) {
    char block[900];
    format(block, sizeof(block), R"({"type":"tool_use","id":"%s","name":"Bash","input":{"command":"%s"}})", call, command);
    line(t, "assistant", second, block);
}
void ends(Talk* t, i32 second, const char* call, const char* says, bool error = false, const char* more = "") {
    char block[900];
    format(block, sizeof(block), R"({"type":"tool_result","tool_use_id":"%s","is_error":%s,"content":"%s"})", call, error ? "true" : "false", says);
    line(t, "user", second, block, more);
}
void edits(Talk* t, i32 second, const char* path) {
    char block[900];
    format(block, sizeof(block), R"({"type":"tool_use","id":"e%d","name":"Edit","input":{"file_path":"%s"}})", second, path);
    line(t, "assistant", second, block);
    char call[20];
    format(call, sizeof(call), "e%d", second);
    ends(t, second, call, "ok");
}
void asks(Talk* t, i32 second) {
    char text[300];
    format(text, sizeof(text), R"({"type":"user","timestamp":"2026-12-27T10:%02d:%02d.000Z","message":{"content":"Vai avanti."}})", second / 60, second % 60);
    talk_line(t, text);
}
} // namespace

TEST(talk_knows_how_it_was_tried_last) {
    Scratch scratch;
    Talk& t = *push_new<Talk>(scratch.arena);
    const Trial* last;
    CHECK(trials_say(t.trials) == Works::Unsaid);
    asks(&t, 1);
    edits(&t, 2, "D:/Ledge/src/a.cpp");
    runs(&t, 3, "a", "ls src");
    ends(&t, 4, "a", "12 passed");
    CHECK(trials_say(t.trials) == Works::Unsaid); // it was not a test
    runs(&t, 5, "b", "./celere.ps1 check | tail -3");
    CHECK(trials_say(t.trials) == Works::Unsaid && t.trials.trying_count == 1);
    ends(&t, 9, "b", "check: all 8 steps passed in 24 s");
    CHECK(trials_say(t.trials, &last) == Works::Yes && str_eq(last->name, "celere check") && last->ended - last->began == 4 && !t.trials.trying_count);
    asks(&t, 10); // of the whole conversation
    CHECK(trials_say(t.trials) == Works::Yes);
    edits(&t, 11, "D:/Ledge/PIANO.md");
    edits(&t, 12, "C:\\\\Users\\\\io\\\\AppData\\\\Local\\\\Temp\\\\prova.py");
    edits(&t, 13, "C:/Users/io/.claude/projects/x/memory/a.json");
    CHECK(trials_say(t.trials) == Works::Yes); // of nothing that is tried
    edits(&t, 14, "D:/Ledge/src/a.cpp");
    CHECK(trials_say(t.trials) == Works::Again);
    runs(&t, 15, "c", "./celere.ps1 check | tail -3");
    ends(&t, 16, "c", "niente che si capisca");
    CHECK(trials_say(t.trials) == Works::Again); // it cannot be told: it stays to be tried
    runs(&t, 17, "d", "./celere.ps1 check");
    ends(&t, 18, "d", "Exit code 1\\n2 of 81 tests FAILED", true);
    CHECK(trials_say(t.trials, &last) == Works::No && last == &t.trials.test);
    runs(&t, 19, "e", "./celere.ps1 check");
    ends(&t, 20, "e", "The user doesn't want to proceed with this tool use.", true);
    CHECK(trials_say(t.trials) == Works::No && !t.trials.trying_count); // it was not run
}

TEST(talk_tells_a_build_from_a_test) {
    Scratch scratch;
    Talk& t = *push_new<Talk>(scratch.arena);
    const Trial* last;
    asks(&t, 1);
    runs(&t, 2, "a", "dotnet build");
    ends(&t, 3, "a", "Compilazione completata.");
    CHECK(trials_say(t.trials, &last) == Works::Yes && last == &t.trials.build);
    runs(&t, 4, "b", "dotnet test");
    ends(&t, 5, "b", "Non superato! - Non superati: 1. Superati: 11.");
    CHECK(trials_say(t.trials, &last) == Works::No && last == &t.trials.test);
    runs(&t, 6, "c", "dotnet build");
    ends(&t, 7, "c", "Compilazione completata.");
    CHECK(trials_say(t.trials) == Works::No); // it is built, and the test has not passed for that
    runs(&t, 8, "d", "dotnet test");
    ends(&t, 9, "d", "Superato! - Non superati: 0. Superati: 12.");
    CHECK(trials_say(t.trials) == Works::Yes);
    edits(&t, 10, "D:/A/a.cs");
    runs(&t, 11, "e", "dotnet build");
    ends(&t, 12, "e", "a.cs(3,1): error CS1002: ;");
    CHECK(trials_say(t.trials, &last) == Works::No && last == &t.trials.build);
    edits(&t, 13, "D:/A/a.cs");
    runs(&t, 14, "f", "dotnet build");
    ends(&t, 15, "f", "Compilazione completata.");
    CHECK(trials_say(t.trials) == Works::Again); // the tests are of before
}

TEST(talk_follows_a_test_that_goes_on_by_itself) {
    Scratch scratch;
    Talk& t = *push_new<Talk>(scratch.arena);
    asks(&t, 1);
    runs(&t, 2, "a", "./celere.ps1 check");
    ends(&t, 3, "a", "Command running in background with ID: b1", false, R"(,"toolUseResult":{"backgroundTaskId":"b1"})");
    CHECK(t.trials.trying_count == 1 && trials_say(t.trials) == Works::Unsaid);
    asks(&t, 4);
    const auto notice = [&](const char* id, const char* summary) {
        char text[700];
        format(text, sizeof(text), R"({"type":"queue-operation","operation":"enqueue","timestamp":"2026-12-27T10:02:00.000Z","content":"<task-notification>\n<task-id>%s</task-id>\n<status>completed</status>\n<summary>%s</summary>\n</task-notification>"})", id, summary);
        talk_line(&t, text);
    };
    notice("b2", "Background command \\\"x\\\" completed (exit code 0)");
    CHECK(t.trials.trying_count == 1);
    notice("b1", "Background command \\\"echo exit code 1; check\\\" completed (exit code 0)");
    CHECK(!t.trials.trying_count && trials_say(t.trials) == Works::Yes);
    runs(&t, 130, "c", "./celere.ps1 check");
    ends(&t, 131, "c", "Command running in background with ID: b3", false, R"(,"toolUseResult":{"backgroundTaskId":"b3"})");
    edits(&t, 132, "D:/Ledge/src/a.cpp");
    notice("b3", "Background command \\\"x\\\" failed with exit code 1");
    CHECK(trials_say(t.trials) == Works::Again && t.trials.test.how == Outcome::Failed); // written while it ran
    runs(&t, 140, "d", "npm test");
    talk_line(&t, R"({"type":"user","timestamp":"2026-12-27T10:02:30.000Z","message":{"content":[{"type":"text","text":"[Request interrupted by user]"}]}})");
    CHECK(!t.trials.trying_count);
}

TEST(talk_reads_an_answer_in_parts_and_one_cut_short) {
    Scratch scratch;
    Talk& t = *push_new<Talk>(scratch.arena);
    asks(&t, 1);
    runs(&t, 2, "a", "npm test | tail");
    line(&t, "user", 3, R"({"type":"tool_result","tool_use_id":"a","content":[{"type":"text","text":"12 passed"},{"type":"image"}]})");
    CHECK(trials_say(t.trials) == Works::Yes);
    runs(&t, 4, "b", "npm test | cat");
    ends(&t, 5, "b", "<persisted-output>\\nPreview (first 2KB):\\n1 failed");
    CHECK(trials_say(t.trials) == Works::Yes); // how it ended is not in there
    runs(&t, 6, "c", "npm test | tail");
    ends(&t, 7, "c", "[27/28] 3 failed");
    CHECK(trials_say(t.trials) == Works::No);
    helper_line(&t, R"({"type":"assistant","isSidechain":true,"timestamp":"2026-12-27T10:00:08.000Z","message":{"content":[{"type":"tool_use","id":"h","name":"Bash","input":{"command":"npm test"}}]}})");
    helper_line(&t, R"({"type":"user","isSidechain":true,"timestamp":"2026-12-27T10:00:09.000Z","message":{"content":[{"type":"tool_result","tool_use_id":"h","content":"12 passed"}]}})");
    CHECK(trials_say(t.trials) == Works::Yes); // tried by one it had sent to work
}

// Its program ended while it worked: nothing in the conversation says so, but that the turn has no end. What Claude Code puts there by
// itself the next time is not an answer.
TEST(talk_of_a_turn_that_was_cut_stays_open) {
    static Talk t;
    new (&t) Talk();
    talk_line(&t, k_asks);
    writes(&t, "Edit", "D:\\\\Ledge\\\\src\\\\tema.cpp", "uno");
    answers(&t, "uno", false);
    CHECK(t.asked[0] && !t.ended && str_eq(t.said, "Ecco"));
    talk_line(&t, R"({"type":"assistant","timestamp":"2027-01-02T09:00:00.000Z","message":{"model":"<synthetic>","content":[{"type":"text","text":"No response requested."}],"stop_reason":"stop_sequence"}})");
    CHECK(!t.ended && str_eq(t.said, "Ecco") && t.when == 0);
    talk_line(&t, R"({"type":"assistant","timestamp":"2027-01-02T09:01:00.000Z","isApiErrorMessage":true,"message":{"model":"<synthetic>","content":[{"type":"text","text":"La rete non risponde, per ora."}],"stop_reason":"stop_sequence"}})");
    CHECK(t.ended && t.failed && str_eq(t.said, "La rete non risponde, per ora."));
}
