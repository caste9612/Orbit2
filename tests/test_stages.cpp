// A turn of a conversation, its steps put together (stages.h).

#include "stages.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {

struct Told { // a story made by hand
    Story s;
    Arena arena = arena_create(CELERE_MB(4));
    Told() {
        story_open(&s);
        line(R"({"type":"user","message":{"content":"Fallo."},"timestamp":"2026-12-28T10:00:00.000Z"})");
    }
    ~Told() {
        story_close(&s);
        arena_destroy(&arena);
    }
    void line(Str text) { story_line(&s, text); }
    void says(const char* words, bool last) {
        line(push_strf(&arena, R"({"type":"assistant","message":{"content":[{"type":"text","text":"%s"}],"stop_reason":"%s"}})", words, last ? "end_turn" : "tool_use"));
    }
    void does(const char* tool, const char* input, bool failed = false, const char* result = "{}") {
        line(push_strf(&arena, R"({"type":"assistant","message":{"content":[{"type":"tool_use","id":"x","name":"%s","input":%s}]}})", tool, input));
        line(push_strf(&arena, R"({"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"x","is_error":%s}]},"toolUseResult":%s})", failed ? "true" : "false", result));
        s.steps[s.step_count - 1].call = {}; // the next has the same name
    }
    Stages stages() { return stages_of(s, s.turns[s.turn_count - 1], &arena); }
};

constexpr const char* k_two_lines = R"({"structuredPatch":[{"lines":["+a","+b","-c"]}]})";

} // namespace

TEST(stages_put_what_was_done_under_what_was_said) {
    Told t;
    t.does("Read", R"({"file_path":"a.cpp"})"); // only a look, without a word: nothing to read
    t.says("Guardo com'\u00E8 fatto.", false);
    t.does("Read", R"({"file_path":"a.cpp"})");
    t.says("Lo cambio.", false);
    t.does("Edit", R"({"file_path":"a.cpp"})", false, k_two_lines);
    t.does("Edit", R"({"file_path":"b.cpp"})", false, k_two_lines);
    t.does("Edit", R"({"file_path":"a.cpp"})", false, k_two_lines);
    t.does("Edit", R"({"file_path":"c.cpp"})", true); // refused: not touched
    t.does("Bash", R"({"command":"prove","description":"Le prove"})", true);
    t.says("Ora passano.", false);
    t.does("Edit", R"({"file_path":"b.cpp"})", false, k_two_lines);
    t.does("Bash", R"({"command":"x","description":"Una"})", true);
    t.does("Bash", R"({"command":"prove"})");
    const Stages s = t.stages();
    CHECK(s.count == 3 && !s.answer.len && !s.question.len);
    if (s.count != 3) return;
    CHECK(str_eq(s.items[0].said, "Guardo com'\xC3\xA8 fatto.") && s.items[0].looked == 1 && !s.items[0].file_count && !s.items[0].commands);
    CHECK(s.items[1].file_count == 2 && str_eq(s.items[1].files[0].path, "a.cpp") && s.items[1].files[0].added == 4 && s.items[1].files[0].removed == 2);
    CHECK(str_eq(s.items[1].files[1].path, "b.cpp") && s.items[1].files[1].added == 2);
    CHECK(s.items[1].commands == 1 && s.items[1].ends_badly && str_eq(s.items[1].failure, "Le prove"));
    CHECK(str_eq(s.items[1].did, "Le prove") && str_eq(s.items[2].did, "Una\nprove"));
    CHECK(s.items[2].file_count == 1 && str_eq(s.items[2].files[0].path, "b.cpp") && s.items[2].commands == 2 && s.items[2].failed == 1 && !s.items[2].ends_badly);
}

TEST(stages_have_the_answer_and_the_question_apart) {
    Told t;
    t.says("Fatto.\\n\\n- uno\\n- due\\n\\nLo mando?", true);
    Stages s = t.stages();
    CHECK(!s.count && str_eq(s.answer, "Fatto.\n\n- uno\n- due") && str_eq(s.question, "Lo mando?"));
    t.line(R"({"type":"user","message":{"content":"Ancora."}})");
    t.says("Lo mando?", true);
    s = t.stages();
    CHECK(!s.answer.len && str_eq(s.question, "Lo mando?"));
    t.line(R"({"type":"user","message":{"content":"Ancora."}})");
    t.says("Fatto. Lo mando?", true); // in the middle of a line: it stays there
    s = t.stages();
    CHECK(str_eq(s.answer, "Fatto. Lo mando?") && !s.question.len);
    // Work after the answer: it was not the last word.
    t.does("Edit", R"({"file_path":"a.cpp"})", false, k_two_lines);
    s = t.stages();
    CHECK(s.count == 1 && str_eq(s.items[0].said, "Fatto. Lo mando?") && s.items[0].file_count == 1 && !s.answer.len);
}

TEST(stages_of_a_turn_without_a_word) {
    Told t;
    Stages s = t.stages();
    CHECK(!s.count && !s.answer.len);
    t.does("Edit", R"({"file_path":"a.cpp"})", false, k_two_lines);
    t.does("AskUserQuestion", R"({"questions":[{"question":"Quale?"}]})", false, R"({"questions":[{"question":"Quale?"}],"answers":{"Quale?":"La prima"}})");
    t.does("Edit", R"({"file_path":"a.cpp"})", false, k_two_lines);
    s = t.stages();
    CHECK(s.count == 3);
    if (s.count != 3) return;
    CHECK(!s.items[0].said.len && s.items[0].file_count == 1);
    CHECK(s.items[1].kind == StageKind::Choice && str_eq(s.items[1].said, "Quale?") && str_eq(s.items[1].reply, "La prima"));
    CHECK(s.items[2].kind == StageKind::Work && s.items[2].file_count == 1);
}

TEST(stages_have_every_question_of_a_choice) {
    Told t;
    t.does("AskUserQuestion", R"({"questions":[{"question":"Quale?"},{"question":"E poi?"}]})", false, R"({"questions":[{"question":"Quale?"},{"question":"E poi?"}],"answers":{"Quale?":"La prima","E poi?":"Niente"}})");
    const Stages s = t.stages();
    CHECK(s.count == 2 && str_eq(s.items[0].reply, "La prima") && str_eq(s.items[1].said, "E poi?") && str_eq(s.items[1].reply, "Niente"));
}

TEST(stages_have_the_files_a_command_only_names) {
    Told t;
    t.does("Bash", R"({"command":"x"})", false, R"({"bashEditDiff":{"files":[{"filePath":"D:\\a.cpp","hunks":[{"lines":["+a"]}]}],"changedFiles":["D:\\a.cpp","D:\\b.cpp"]}})");
    const Stages s = t.stages();
    CHECK(s.count == 1 && s.items[0].file_count == 2 && s.items[0].files[0].added == 1 && str_eq(s.items[0].files[1].path, "D:\\b.cpp"));
}

TEST(stages_tell_the_last_of_many_commands) {
    Told t;
    for (u32 i = 0; i < 12; ++i) t.does("Bash", push_strf(&t.arena, R"({"command":"numero %u"})", i).ptr);
    const Stages s = t.stages();
    CHECK(s.count == 1 && s.items[0].commands == 12);
    if (s.count == 1) CHECK(str_eq(s.items[0].did, "\xE2\x80\xA6\nnumero 4\nnumero 5\nnumero 6\nnumero 7\nnumero 8\nnumero 9\nnumero 10\nnumero 11"));
}

TEST(stages_tell_the_command_that_has_not_ended) {
    Told t;
    t.does("Bash", R"({"command":"ninja","description":"Compila"})", true);
    t.line(R"({"type":"assistant","message":{"content":[{"type":"tool_use","id":"y","name":"Bash","input":{"command":"ctest","description":"Le prove"}}]}})");
    Stages s = t.stages();
    CHECK(s.count == 1 && s.items[0].commands == 2 && str_eq(s.items[0].running, "Le prove") && !s.items[0].ends_badly);
    t.line(R"({"type":"user","message":{"content":[{"type":"tool_result","tool_use_id":"y"}]},"toolUseResult":{}})");
    s = t.stages();
    CHECK(s.count == 1 && s.items[0].commands == 2 && !s.items[0].running.len);
}
