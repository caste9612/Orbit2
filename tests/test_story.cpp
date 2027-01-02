// A conversation from its beginning (story.h), made of the lines Claude Code writes.

#include "story.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {

struct Read {
    Story s;
    Arena arena = arena_create(CELERE_MB(8));
    Read() { story_open(&s); }
    ~Read() {
        story_close(&s);
        arena_destroy(&arena);
    }
    void line(Str text) { story_line(&s, text); }
    void asks(const char* words, const char* at = "2026-12-28T10:00:00.000Z") {
        line(push_strf(&arena, R"({"type":"user","message":{"content":"%s"},"origin":{"kind":"human"},"timestamp":"%s"})", words, at));
    }
    void says(const char* words, bool last, const char* at = "2026-12-28T10:01:00.000Z") {
        line(push_strf(&arena, R"({"type":"assistant","message":{"content":[{"type":"text","text":"%s"}],"stop_reason":"%s"},"timestamp":"%s"})", words, last ? "end_turn" : "tool_use", at));
    }
    void calls(const char* tool, const char* id, const char* input) {
        line(push_strf(&arena, R"({"type":"assistant","message":{"content":[{"type":"tool_use","id":"%s","name":"%s","input":%s}],"stop_reason":"tool_use"},"timestamp":"2026-12-28T10:02:00.000Z"})", id, tool, input));
    }
    void answers(const char* id, bool error, const char* result) {
        line(push_strf(&arena, R"({"type":"user","message":{"content":[{"tool_use_id":"%s","type":"tool_result","content":"x","is_error":%s}]},"toolUseResult":%s,"timestamp":"2026-12-28T10:03:00.000Z"})", id, error ? "true" : "false", result));
    }
    const Step& step(u32 turn, u32 i) const { return s.steps[s.turns[turn].first + i]; }
};

} // namespace

TEST(story_has_the_turns_and_their_steps) {
    Read r;
    r.asks("Metti i secondi\\nnell'orologio.");
    r.says("Guardo com'\u00E8 fatto.", false);
    r.calls("Read", "a", R"({"file_path":"D:\\x\\orologio.cpp"})");
    r.calls("Grep", "b", R"({"pattern":"ora"})");
    r.calls("Edit", "c", R"({"file_path":"D:\\x\\orologio.cpp"})");
    CHECK(r.s.turn_count == 1 && r.s.turns[0].count == 3 && r.step(0, 2).open);
    r.answers("c", false, R"({"filePath":"D:\\x\\orologio.cpp","structuredPatch":[{"oldStart":1,"lines":[" a","-b","+c","+\"d\""]},{"lines":["+e"]}]})");
    r.calls("Bash", "d", R"({"command":"prove","description":"Tutte le  prove"})");
    r.answers("d", true, R"("Error: 2")");
    r.calls("Write", "e", R"({"file_path":"D:\\x\\nuovo.h"})");
    r.answers("e", false, R"({"type":"create","filePath":"D:\\x\\nuovo.h","content":"uno\ndue\ntre","structuredPatch":[]})");
    r.calls("Edit", "f", R"({"file_path":"D:\\x\\orologio.cpp"})");
    r.answers("f", false, R"({"structuredPatch":[{"lines":["-c"]}]})");
    r.says("# Fatto\\n\\nCi sono i **secondi**.", true, "2026-12-28T10:12:00.000Z");
    r.asks("Grazie", "2026-12-28T10:20:00.000Z");
    CHECK(r.s.turn_count == 2 && r.s.turns[1].count == 0);
    const Turn& t = r.s.turns[0];
    CHECK(str_eq(t.asked, "Metti i secondi\nnell'orologio.") && t.ended - t.began == 12 * 60 && t.count == 7);
    CHECK(r.step(0, 1).kind == StepKind::Looked && r.step(0, 1).times == 2);
    CHECK(r.step(0, 2).kind == StepKind::Wrote && !r.step(0, 2).open && r.step(0, 2).added == 3 && r.step(0, 2).removed == 1);
    CHECK(r.step(0, 3).kind == StepKind::Ran && r.step(0, 3).failed && str_eq(r.step(0, 3).text, "Tutte le prove"));
    CHECK(r.step(0, 4).added == 3 && r.step(0, 4).removed == 0);
    const TurnWork work = story_work(r.s, t, &r.arena);
    CHECK(work.file_count == 2 && str_eq(work.files[0].path, "D:\\x\\orologio.cpp") && work.files[0].added == 3 && work.files[0].removed == 2);
    CHECK(work.added == 6 && work.removed == 2 && work.commands == 1 && work.commands_failed == 1);
    CHECK(work.answer && str_eq(work.answer->text, "# Fatto\n\nCi sono i **secondi**."));
}

TEST(story_has_what_the_user_chose_and_wrote_meanwhile) {
    Read r;
    r.asks("Un'icona");
    r.calls("AskUserQuestion", "a", R"({"questions":[{"question":"Quale \"icona\"?","options":[{"label":"Il satellite"}]}]})");
    r.answers("a", false, R"({"questions":[{"question":"Quale \"icona\"?"}],"answers":{"Quale \"icona\"?":"Il satellite"}})");
    r.line(R"({"type":"attachment","attachment":{"type":"queued_command","prompt":"Pi\u00F9 grande","commandMode":"prompt"},"timestamp":"2026-12-28T10:04:00.000Z"})");
    r.line(R"({"type":"attachment","attachment":{"type":"queued_command","prompt":"Un avviso","commandMode":"prompt","origin":{"kind":"task-notification"}}})");
    r.line(R"({"type":"attachment","attachment":{"type":"queued_command","prompt":"<task>","commandMode":"task-notification"}})");
    r.line(R"({"type":"attachment","attachment":{"type":"queued_command","prompt":[{"type":"image","source":{}},{"type":"text","text":"Cos\u00EC"}],"commandMode":"prompt"}})");
    CHECK(r.s.turn_count == 1 && r.s.turns[0].count == 3 && str_eq(r.step(0, 2).text, "Cos\u00EC"));
    CHECK(r.step(0, 0).kind == StepKind::Chose && str_eq(r.step(0, 0).text, "Quale \"icona\"?") && str_eq(r.step(0, 0).reply, "Il satellite"));
    CHECK(r.step(0, 1).kind == StepKind::Heard && str_eq(r.step(0, 1).text, "Pi\u00F9 grande"));
}

TEST(story_has_what_a_command_wrote_and_how_a_turn_was_stopped) {
    Read r;
    r.says("Prima di tutto", false); // what is known begins half way
    CHECK(r.s.turn_count == 1 && r.s.turns[0].asked.len == 0);
    r.asks("Vai");
    r.calls("PowerShell", "a", R"({"command":"genera"})");
    r.answers("a", false, R"({"stdout":"","bashEditDiff":{"files":[{"filePath":"D:\\x\\a.txt","hunks":[{"lines":["+1","+2","-0"]}]},{"filePath":"D:\\x\\b.txt","hunks":[]}],"moreFiles":0}})");
    r.calls("Bash", "b", R"({"command":"aspetta"})");
    CHECK(r.step(1, 3).open);
    r.line(R"({"type":"user","message":{"content":[{"type":"text","text":"[Request interrupted by user]"}]}})");
    CHECK(r.s.turn_count == 2 && r.s.turns[1].stopped && !r.step(1, 3).open);
    const TurnWork work = story_work(r.s, r.s.turns[1], &r.arena);
    CHECK(work.file_count == 2 && work.added == 2 && work.removed == 1 && work.commands == 2 && !work.answer);
    r.line(R"({"type":"assistant","isApiErrorMessage":true,"message":{"content":[{"type":"text","text":"Limite raggiunto"}]}})");
    CHECK(r.s.turns[1].failed);
    const u32 steps = r.s.step_count; // what Claude Code puts there by itself, as it takes up a turn that was cut
    r.line(R"({"type":"assistant","message":{"model":"<synthetic>","content":[{"type":"text","text":"No response requested."}],"stop_reason":"stop_sequence"}})");
    CHECK(r.s.step_count == steps);
}

TEST(story_reads_whatever_there_is) {
    Read r;
    constexpr const char* k_lines[] = {"", "{", R"({"type":"user"})", R"({"type":"user","message":{"content":[}})", R"({"type":"assistant","message":{"content":[{"type":"tool_use"}]}})",
                                       R"({"type":"assistant","message":{"content":[{"type":"tool_use","name":"Edit","input":{}}]}})", R"({"type":"user","toolUseResult":[],"message":{"content":[{"type":"tool_result"}]}})",
                                       R"({"type":"user","toolUseResult":{"bashEditDiff":{"files":[{},3,"x"]}},"message":{"content":[{"type":"tool_result","tool_use_id":""}]}})",
                                       R"({"type":"attachment","attachment":{"type":"queued_command","prompt":[{"type":"text"}],"commandMode":"prompt"}})", R"({"type":"user","isMeta":true,"message":{"content":"Nota"}})",
                                       R"({"type":"user","message":{"content":"<command-name>/model</command-name>"}})", R"({"type":"assistant","message":{"content":[{"type":"text","text":"  "}]}})"};
    for (const char* line : k_lines) r.line(line);
    CHECK(r.s.turn_count == 0 && r.s.step_count == 0);
}
