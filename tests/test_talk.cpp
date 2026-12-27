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
    t = Talk{};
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
    talk_line(&t, k_asks); // another turn
    CHECK(t.count == 0);
}

TEST(talk_leaves_out_what_the_user_has_not_said) {
    static Talk t;
    t = Talk{};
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
    t = Talk{};
    for (u32 i = 0; i < k_most_touched + 5; ++i) {
        char path[40];
        format(path, sizeof(path), "C:/f%u", i);
        writes(&t, "Write", path, "x");
        answers(&t, "x", false);
    }
    CHECK(t.count == k_most_touched && t.others == 5 && str_eq(t.files[0].path, "C:/f28"));
}
