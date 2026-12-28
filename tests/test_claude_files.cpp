#include "claude_files.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {
constexpr const char* k_id = "5f0c1a2b-3c4d-4e5f-8a9b-0c1d2e3f4a5b";
ClaudeNote read(const char* status) {
    char json[400];
    format(json, sizeof(json), "{\"pid\":18868,\"sessionId\":\"%s\",\"cwd\":\"D:\\\\Progetti\\\\Citt\\u00e0\",\"startedAt\":1798495200123,\"peerFeatures\":[\"status\",\"x\"],\"status\":\"%s\"}", k_id, status);
    ClaudeNote note;
    CHECK(claude_note_read(json, &note));
    return note;
}
} // namespace

TEST(note_says_what_a_chat_does) {
    CHECK(str_eq(read("busy").session, k_id));
    CHECK(read("busy").doing == Doing::Working);
    CHECK(read("shell").doing == Doing::Working);
    CHECK(read("idle").doing == Doing::Resting);
    CHECK(read("waiting").doing == Doing::Asking);
    CHECK(read("").doing == Doing::Unknown);
}

TEST(note_says_where_and_since_when) {
    const ClaudeNote note = read("busy");
    CHECK(str_eq(note.folder, "D:\\Progetti\\Citt\xC3\xA0") && note.started == 1798495200);
    ClaudeNote bare;
    CHECK(claude_note_read("{\"sessionId\":\"5f0c1a2b-3c4d-4e5f-8a9b-0c1d2e3f4a5b\"}", &bare) && !bare.folder[0] && !bare.started);
}

TEST(note_half_written_is_not_read) {
    const char* whole = "{\"sessionId\":\"5f0c1a2b-3c4d-4e5f-8a9b-0c1d2e3f4a5b\",\"status\":\"busy\"}";
    ClaudeNote note;
    CHECK(claude_note_read(whole, &note));
    for (usize cut = 0; cut < 50; ++cut) CHECK(!claude_note_read(Str(whole, cut), &note)); // up to the end of the id
    CHECK(!claude_note_read("{\"sessionId\":\"--resume & calc.exe\",\"status\":\"busy\"}", &note));
}

TEST(json_text_looks_at_the_outermost_names) {
    Str value;
    CHECK(json_text("{\"a\":{\"status\":\"in\"},\"status\" : \"out\"}", "status", &value) && str_eq(value, "out"));
    CHECK(json_text("{\"x\":\"a \\\"status\\\": b\",\"status\":\"c\"}", "status", &value) && str_eq(value, "c"));
    CHECK(json_text("{\"x\":\"status\",\"status\":\"d\"}", "status", &value) && str_eq(value, "d"));
    CHECK(!json_text("{\"status\":12}", "status", &value));
    CHECK(!json_text("{\"status\":\"\\", "status", &value));
    CHECK(!json_text("", "status", &value));
}

TEST(folder_of_the_conversations) {
    char name[256];
    CHECK(claude_folder_name("D:\\Progetti\\Github\\Celere", name, sizeof(name)) && str_eq(name, "D--Progetti-Github-Celere"));
    CHECK(claude_folder_name("C:/a_b.c", name, sizeof(name)) && str_eq(name, "C--a-b-c"));
    CHECK(!claude_folder_name("", name, sizeof(name)));
    CHECK(!claude_folder_name("D:\\Progetti\\Citt\xC3\xA0", name, sizeof(name)));
}

TEST(title_without_its_sign) {
    CHECK(str_eq(title_name("\xE2\x9C\xB3 Tema chiaro"), "Tema chiaro"));
    CHECK(str_eq(title_name("\xE2\xA0\x82 Tema chiaro "), "Tema chiaro"));
    CHECK(str_eq(title_name("Tema chiaro"), "Tema chiaro"));
    CHECK(str_eq(title_name("\xC3\x89 ora"), "\xC3\x89 ora")); // a letter is not a sign
    CHECK(str_eq(title_name("Togliere claude.exe dal PATH"), "Togliere claude.exe dal PATH"));
    CHECK(title_name("\xE2\x9C\xB3 Claude Code").len == 0);
    CHECK(title_name("C:\\bin\\claude.exe").len == 0);
    CHECK(title_name("").len == 0);
    CHECK(title_name("\xE2").len != 0); // cut in the middle: whatever it is, it is not read past its end
}
