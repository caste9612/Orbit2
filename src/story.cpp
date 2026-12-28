#include "story.h"

#include "celere/core/json.h"
#include "talk.h"
#include "talk_line.h"

namespace orbit {
namespace {

Turn* turn_begin(Story* s, Str asked, i64 when) {
    Turn* t = new (arena_extend(&s->turn_memory, sizeof(Turn))) Turn(); // (one after the other, as an array)
    if (!s->turn_count++) s->turns = t;
    t->asked = asked;
    t->began = t->ended = when;
    t->first = s->step_count;
    return t;
}

Step* step_add(Story* s, StepKind kind, i64 when) {
    if (!s->turn_count) turn_begin(s, {}, when);
    Step* step = new (arena_extend(&s->step_memory, sizeof(Step))) Step();
    if (!s->step_count++) s->steps = step;
    step->kind = kind;
    step->when = when;
    ++s->turns[s->turn_count - 1].count;
    return step;
}

Step* last_step(Story* s) {
    if (!s->turn_count) return nullptr;
    const Turn& t = s->turns[s->turn_count - 1];
    return t.count ? &s->steps[t.first + t.count - 1] : nullptr;
}

// The request a line answers: one of the last, since nothing is asked of a tool and answered a turn later.
Step* step_of(Story* s, Str call) {
    if (!s->turn_count || !call.len) return nullptr;
    const Turn& t = s->turns[s->turn_count - 1];
    for (u32 i = t.count; i-- > 0;)
        if (str_eq(s->steps[t.first + i].call, call)) return &s->steps[t.first + i];
    return nullptr;
}

void nothing_open(Story* s) {
    if (!s->turn_count) return;
    const Turn& t = s->turns[s->turn_count - 1];
    for (u32 i = 0; i < t.count; ++i) s->steps[t.first + i].open = false;
}

// The user's words, of which Claude Code writes some by itself.
void user_says(Story* s, Str text, i64 when, bool meanwhile) {
    text = str_trim(text);
    if (!text.len || text.ptr[0] == '<') return;
    if (str_begins(text, "[Request interrupted")) {
        nothing_open(s);
        if (s->turn_count) s->turns[s->turn_count - 1].stopped = true;
        return;
    }
    const Str kept = push_str_copy(&s->words, text);
    if (meanwhile && s->turn_count) {
        step_add(s, StepKind::Heard, when)->text = kept;
        return;
    }
    nothing_open(s);
    turn_begin(s, kept, when);
}

Str on_one_line(Story* s, Str text) {
    char line[400];
    one_line(text, line, sizeof(line));
    return push_str_copy(&s->words, line);
}

void sets_out(Story* s, Str block, i64 when) {
    Scratch scratch;
    Str input;
    if (!json_member(block, "input", &input)) return;
    const Str name = json_string(block, "name"), call = json_string(block, "id");
    static constexpr const char *k_write[] = {"Write", "Edit", "MultiEdit", "NotebookEdit"}, *k_look[] = {"Read", "Grep", "Glob", "LS", "WebFetch", "WebSearch"};
    for (const char* tool : k_write)
        if (str_eq(name, tool)) {
            Str path = json_string(input, "file_path", scratch.arena);
            if (!path.len) path = json_string(input, "notebook_path", scratch.arena);
            if (!path.len) return;
            Step* step = step_add(s, StepKind::Wrote, when);
            step->text = push_str_copy(&s->words, path);
            step->call = push_str_copy(&s->words, call);
            step->open = true;
            return;
        }
    for (const char* tool : k_look)
        if (str_eq(name, tool)) {
            Step* step = last_step(s);
            if (!step || step->kind != StepKind::Looked) step = step_add(s, StepKind::Looked, when);
            ++step->times;
            return;
        }
    Str what;
    StepKind kind = StepKind::Ran;
    if (str_eq(name, "AskUserQuestion")) {
        Str questions, question;
        if (!json_member(input, "questions", &questions)) return;
        while (json_next(&questions, &question)) { // each is a step, all of the same request
            Step* step = step_add(s, StepKind::Chose, when);
            step->text = push_str_copy(&s->words, str_trim(json_string(question, "question", scratch.arena)));
            step->call = push_str_copy(&s->words, call);
            step->open = true;
        }
        return;
    } else if (str_eq(name, "ExitPlanMode")) {
        kind = StepKind::Chose;
        what = json_string(input, "plan", scratch.arena);
    } else if (str_eq(name, "Bash") || str_eq(name, "PowerShell") || str_eq(name, "Task") || str_eq(name, "Agent")) {
        what = json_string(input, "description", scratch.arena);
        if (!what.len) what = json_string(input, "command", scratch.arena);
    } else {
        return; // what it does for itself: its list of things to do, the tools it looks for
    }
    Step* step = step_add(s, kind, when);
    step->text = kind == StepKind::Chose ? push_str_copy(&s->words, str_trim(what)) : on_one_line(s, what.len ? what : name);
    step->call = push_str_copy(&s->words, call);
    step->open = true;
}

// The lines a change has put in and taken away: they begin with their sign.
void count_lines(Str hunks, Step* step) {
    for (Str hunk; json_next(&hunks, &hunk);) {
        Str lines, line;
        if (!json_member(hunk, "lines", &lines)) continue;
        while (json_next(&lines, &line)) {
            step->added += line.len && line.ptr[0] == '+';
            step->removed += line.len && line.ptr[0] == '-';
        }
    }
}

// What a command has written while it ran, file by file: Claude Code looks for it by itself.
void command_wrote(Story* s, Str result, i64 when) {
    Str diff, files, file, names, name;
    if (!json_member(result, "bashEditDiff", &diff)) return;
    const u32 before = s->step_count;
    bool some = json_member(diff, "files", &files);
    while (some && json_next(&files, &file)) {
        Scratch scratch;
        const Str path = json_string(file, "filePath", scratch.arena);
        Str hunks;
        if (!path.len) continue;
        Step* step = step_add(s, StepKind::Wrote, when);
        step->text = push_str_copy(&s->words, path);
        if (json_member(file, "hunks", &hunks)) count_lines(hunks, step);
    }
    some = json_member(diff, "changedFiles", &names); // of some it says only which they are
    while (some && json_next(&names, &name)) {
        Scratch scratch;
        const Str path = json_string(push_strf(scratch.arena, "{\"p\":\"%s\"}", name), "p", scratch.arena); // as a member, whose escapes are resolved
        bool there = !path.len;
        for (u32 i = before; i < s->step_count && !there; ++i) there = str_eq(s->steps[i].text, path);
        if (!there) step_add(s, StepKind::Wrote, when)->text = push_str_copy(&s->words, path);
    }
}

void answered(Story* s, Str line, Str block, i64 when) {
    Str result;
    const bool known = json_member(line, "toolUseResult", &result) && result.ptr[0] == '{';
    if (Step* step = step_of(s, json_string(block, "tool_use_id"))) {
        Scratch scratch;
        step->open = false;
        step->failed = json_bool(block, "is_error");
        if (step->kind == StepKind::Wrote && known && !step->failed) {
            Str hunks, first;
            if (json_member(result, "structuredPatch", &hunks)) count_lines(hunks, step);
            if (json_is(result, "type", "create")) { // a new one: all of its lines
                const Str content = json_string(result, "content", scratch.arena);
                for (usize i = 0; i < content.len; ++i) step->added += content.ptr[i] == '\n' || i + 1 == content.len;
            }
        } else if (step->kind == StepKind::Chose) {
            const Step* const end = s->steps + s->step_count;
            Str answers, questions, question; // an answer goes by the question, written as it is there
            const bool replied = known && json_member(result, "answers", &answers) && json_member(result, "questions", &questions);
            const Str of = step->call; // a step for each question: from the first of them
            while (step > s->steps + s->turns[s->turn_count - 1].first && str_eq(step[-1].call, of)) --step;
            for (; step < end && str_eq(step->call, of); ++step) {
                step->open = false;
                if (replied && json_next(&questions, &question)) step->reply = on_one_line(s, json_string(answers, json_string(question, "question"), scratch.arena));
            }
        }
    }
    if (known) command_wrote(s, result, when);
}

} // namespace

void story_open(Story* s) {
    *s = {};
    s->words = arena_create(CELERE_MB(512));
    s->step_memory = arena_create(CELERE_MB(256));
    s->turn_memory = arena_create(CELERE_MB(64));
}

void story_close(Story* s) {
    arena_destroy(&s->words);
    arena_destroy(&s->step_memory);
    arena_destroy(&s->turn_memory);
    *s = {};
}

void story_line(Story* s, Str line) {
    // Many lines say nothing of this, and some are of megabytes: a look at them before they are read.
    const bool of_user = str_has(line, "\"type\":\"user\""), of_claude = !of_user && str_has(line, "\"type\":\"assistant\"");
    if (!of_user && !of_claude && !str_has(line, "\"queued_command\"")) return;
    if (json_bool(line, "isSidechain") || json_bool(line, "isMeta") || json_bool(line, "isCompactSummary")) return;
    Scratch scratch;
    const i64 when = unix_time(json_string(line, "timestamp"));
    Str message, content, origin;
    if (!of_user && !of_claude) { // written while it was at work, and given to it then
        if (!json_is(line, "type", "attachment") || !json_member(line, "attachment", &message) || !json_is(message, "type", "queued_command") || !json_is(message, "commandMode", "prompt")) return;
        if (json_member(message, "origin", &origin) && !json_is(origin, "kind", "human")) return;
        if (!json_member(message, "prompt", &content)) return;
        if (content.ptr[0] != '[') {
            user_says(s, json_string(message, "prompt", scratch.arena), when, true);
            return;
        }
        for (Str block; json_next(&content, &block);) // with a picture
            if (json_is(block, "type", "text")) user_says(s, json_string(block, "text", scratch.arena), when, true);
        return;
    }
    if (!json_member(line, "message", &message) || !json_member(message, "content", &content)) return;
    if (content.ptr[-1] == '"') { // a text, and not a list of blocks
        if (!of_user || (json_member(line, "origin", &origin) && !json_is(origin, "kind", "human"))) return;
        user_says(s, json_string(message, "content", scratch.arena), when, false);
        return;
    }
    for (Str block; json_next(&content, &block);) {
        if (of_claude && json_is(block, "type", "tool_use")) {
            sets_out(s, block, when);
        } else if (of_claude && json_is(block, "type", "text")) {
            const Str text = str_trim(json_string(block, "text", scratch.arena));
            if (!text.len) continue;
            Step* step = step_add(s, StepKind::Said, when);
            step->text = push_str_copy(&s->words, text);
            step->failed = json_bool(line, "isApiErrorMessage");
            step->last = step->failed || json_is(message, "stop_reason", "end_turn");
            s->turns[s->turn_count - 1].failed = step->failed;
        } else if (of_user && json_is(block, "type", "tool_result")) {
            answered(s, line, block, when);
        } else if (of_user && json_is(block, "type", "text")) {
            if (json_member(line, "origin", &origin) && !json_is(origin, "kind", "human")) break;
            user_says(s, json_string(block, "text", scratch.arena), when, false);
            break;
        }
    }
    if (when && s->turn_count) s->turns[s->turn_count - 1].ended = when;
}

TurnWork story_work(const Story& s, const Turn& turn, Arena* arena) {
    TurnWork work;
    u32 most = 0;
    for (u32 i = 0; i < turn.count; ++i) most += s.steps[turn.first + i].kind == StepKind::Wrote;
    work.files = push_array<TurnFile>(arena, max_of(most, 1u));
    for (u32 i = 0; i < turn.count; ++i) {
        const Step& step = s.steps[turn.first + i];
        if (step.kind == StepKind::Said && step.last) work.answer = &step;
        if (step.kind == StepKind::Heard) work.answer = nullptr;
        if (step.kind == StepKind::Ran) {
            ++work.commands;
            work.commands_failed += step.failed;
        }
        if (step.kind != StepKind::Wrote || step.failed) continue;
        u32 at = 0;
        while (at < work.file_count && !str_eq(work.files[at].path, step.text)) ++at;
        if (at == work.file_count) new (&work.files[work.file_count++]) TurnFile{step.text};
        work.files[at].added += step.added;
        work.files[at].removed += step.removed;
        work.added += step.added;
        work.removed += step.removed;
    }
    return work;
}

} // namespace orbit
