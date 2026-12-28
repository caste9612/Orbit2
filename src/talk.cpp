#include "talk.h"

#include "celere/core/arena.h"
#include "celere/core/json.h"
#include "celere/core/parse.h"
#include "talk_line.h"

namespace orbit {
namespace {

// Of those that `keep` says nothing of, none is left.
template <class Keep> void running_only(Talk* talk, Keep keep) {
    u32 kept = 0;
    for (u32 i = 0; i < talk->running_count; ++i)
        if (keep(talk->running[i])) talk->running[kept++] = talk->running[i];
    talk->running_count = kept;
}

template <class Keep> void trying_only(Trials* trials, Keep keep) {
    u32 kept = 0;
    for (u32 i = 0; i < trials->trying_count; ++i)
        if (keep(trials->trying[i])) trials->trying[kept++] = trials->trying[i];
    trials->trying_count = kept;
}

// A command is asked for: it may be one that tries what was done.
void tries(Talk* talk, Str block, i64 when) {
    Str input;
    Trials& t = talk->trials;
    if ((!json_is(block, "name", "Bash") && !json_is(block, "name", "PowerShell")) || !json_member(block, "input", &input)) return;
    Scratch scratch;
    const Str call = json_string(block, "id");
    const TrialCommand command = trial_command(json_string(input, "command", scratch.arena));
    if (command.what == Tries::Nothing || !call.len || call.len >= sizeof(Trying::call)) return;
    if (t.trying_count >= k_most_trying) { // of the first nothing was heard any more
        for (u32 i = 1; i < k_most_trying; ++i) t.trying[i - 1] = t.trying[i];
        t.trying_count = k_most_trying - 1;
    }
    Trying& one = t.trying[t.trying_count++];
    one = Trying{};
    format(one.call, sizeof(one.call), "%s", call);
    one.command = command;
    one.since = when ? when : talk->when;
}

void tried(Trials* t, const Trying& one, Outcome how, i64 when) {
    Trial& trial = one.command.what == Tries::Test ? t->test : t->build;
    if (how == Outcome::Unknown || one.since < trial.began) return; // it says nothing, or it began before the one that is known
    trial.how = how;
    trial.began = one.since;
    trial.ended = when;
    format(trial.name, sizeof(trial.name), "%s", one.command.name);
}

i32 code_that_tells(const TrialCommand& c, i32 code) { return (code == 0 ? c.good_tells : c.bad_tells) ? code : -1; }

// The number after `before`; less than zero: there is none.
i32 number_after(Str text, Str before) {
    usize at = str_find(text, before);
    if (at == text.len) return -1;
    i32 value = -1;
    for (at += before.len; at < text.len && text.ptr[at] >= '0' && text.ptr[at] <= '9' && value < 100000000; ++at) value = max_of(value, 0) * 10 + (text.ptr[at] - '0');
    return value;
}

// The answer to a command. True: it was one that tries.
bool trial_answered(Trials* t, Str block, Str line, i64 when) {
    const Str call = json_string(block, "tool_use_id");
    u32 at = 0;
    while (at < t->trying_count && !str_eq(t->trying[at].call, call)) ++at;
    if (at == t->trying_count) return false;
    Str result, content;
    if (json_member(line, "toolUseResult", &result) && result.ptr[0] == '{') {
        if (const Str task = json_string(result, "backgroundTaskId"); task.len && task.len < sizeof(Trying::task)) { // it goes on by itself
            format(t->trying[at].task, sizeof(Trying::task), "%s", task);
            return true;
        }
    }
    const Trying one = t->trying[at];
    trying_only(t, [&](const Trying& other) { return !str_eq(other.call, call); });
    Scratch scratch;
    Str text;
    if (json_member(block, "content", &content) && content.ptr[-1] != '"') { // a list of parts
        for (Str part; json_next(&content, &part);)
            if (const Str words = json_string(part, "text", scratch.arena); words.len) text = words;
    } else {
        text = json_string(block, "content", scratch.arena);
    }
    i32 code = 0;
    if (json_bool(block, "is_error")) {
        if (!str_begins(text, "Exit code ")) return true; // it was not run, or not to its end
        code = number_after(text, "Exit code ");
        text = str_trim(str_part(text, str_find(text, "\n")));
    }
    if (str_begins(text, "<persisted-output>")) text = {}; // too long: only how it begins is here
    tried(t, one, trial_outcome(text, code_that_tells(one.command, code)), when);
    return true;
}

// Whether a file has something to do with what is tried: not a page of documentation, a note, what is thrown away.
bool file_counts(Str path) {
    if (str_same(path_extension(path), ".md")) return false;
    static constexpr const char* k_aside[] = {"/temp/", "\\temp\\", "/tmp/", "/.claude/", "\\.claude\\"};
    for (const char* folder : k_aside)
        if (str_has(path, folder, Case::Any)) return false;
    return true;
}

bool asked(Talk* talk, Str text) {
    usize at = 0;
    while (at < text.len && static_cast<u8>(text.ptr[at]) <= ' ') ++at;
    if (at == text.len || text.ptr[at] == '<') return false; // what Claude Code writes for itself: a command and its output
    if (str_begins(Str(text.ptr + at, text.len - at), "[Request interrupted")) { // that too, when the user stops it
        talk->stopped = talk->ended = true;
        talk->wants[0] = talk->question[0] = talk->call[0] = 0;
        talk->chooses = false;
        for (u32 i = 0; i < talk->count; ++i) talk->files[i].call[0] = 0;
        running_only(talk, [](const Running& r) { return r.task[0] != 0; });
        trying_only(&talk->trials, [](const Trying& t) { return t.task[0] != 0; });
        return true;
    }
    running_only(talk, [](const Running& r) { return r.task[0] != 0; }); // what goes on by itself goes on
    Running going[k_most_running];
    const u32 going_count = talk->running_count;
    std::memcpy(going, talk->running, sizeof(going));
    // The files stay until it touches others: "yes, go on" does not take away what one was looking at.
    Scratch scratch;
    const u32 count = talk->count, others = talk->others;
    const i64 since = talk->since;
    trying_only(&talk->trials, [](const Trying& t) { return t.task[0] != 0; });
    const Trials trials = talk->trials;
    Touched* files = push_array<Touched>(scratch.arena, max_of(count, 1u));
    if (count) std::memcpy(files, talk->files, count * sizeof(Touched));
    new (talk) Talk(); // in its place: it is too large to go by the stack
    if (count) std::memcpy(talk->files, files, count * sizeof(Touched));
    for (u32 i = 0; i < count; ++i) talk->files[i].call[0] = 0;
    talk->count = count;
    std::memcpy(talk->running, going, sizeof(going));
    talk->running_count = going_count;
    talk->others = others;
    talk->since = since;
    talk->before = count > 0;
    talk->trials = trials;
    one_line(text, talk->asked, sizeof(talk->asked));
    return true;
}

void forget(Talk* talk, u32 at) {
    for (u32 i = at; i + 1 < talk->count; ++i) talk->files[i] = talk->files[i + 1];
    --talk->count;
}

void touched(Talk* talk, Str path, Str call) {
    if (!path.len || path.len >= sizeof(Touched::path) || call.len >= sizeof(Touched::call)) return;
    if (talk->before) talk->count = talk->others = 0;
    if (!talk->count) talk->since = talk->began;
    talk->before = false;
    for (u32 i = 0; i < talk->count; ++i)
        if (str_eq(talk->files[i].path, path)) {
            forget(talk, i);
            break;
        }
    if (talk->count == k_most_touched) {
        ++talk->others;
        --talk->count;
    }
    for (u32 i = talk->count; i; --i) talk->files[i] = talk->files[i - 1];
    ++talk->count;
    format(talk->files[0].path, sizeof(Touched::path), "%s", path);
    format(talk->files[0].call, sizeof(Touched::call), "%s", call);
}

// What a command has written while it ran: Claude Code looks for it by itself.
void touched_by_command(Talk* talk, Str line, bool tried, i64 when) {
    Str result, diff, paths, path;
    if (!json_member(line, "toolUseResult", &result) || !json_member(result, "bashEditDiff", &diff) || !json_member(diff, "changedFiles", &paths)) return;
    char text[sizeof(Touched::path) * 2 + 16];
    while (json_next(&paths, &path)) {
        Scratch scratch;
        format(text, sizeof(text), "{\"p\":\"%s\"}", path); // as a member, whose escapes are resolved
        const Str whole = json_string(text, "p", scratch.arena);
        touched(talk, whole, "");
        if (!tried && file_counts(whole)) talk->trials.wrote = max_of(talk->trials.wrote, when);
    }
}

// The answer to what was set going: it has ended, or it goes on by itself and this says by what name.
void running_answered(Talk* talk, Str call, Str line) {
    Str result, name;
    if (json_member(line, "toolUseResult", &result) && result.ptr[0] == '{') {
        name = json_string(result, "backgroundTaskId");
        if (!name.len && json_bool(result, "isAsync")) name = json_string(result, "agentId");
        if (const Str stopped = json_string(result, "task_id"); stopped.len && json_string(result, "task_type").len) // the answer to who asked to stop another
            running_only(talk, [&](const Running& r) { return !str_eq(r.task, stopped); });
    }
    if (name.len && name.len < sizeof(Running::task)) {
        for (u32 i = 0; i < talk->running_count; ++i)
            if (str_eq(talk->running[i].call, call)) format(talk->running[i].task, sizeof(Running::task), "%s", name);
    } else {
        running_only(talk, [&](const Running& r) { return !str_eq(r.call, call); });
    }
}

Str between(Str text, Str open, Str close) {
    for (usize i = 0; i + open.len <= text.len; ++i) {
        if (!str_begins(Str(text.ptr + i, text.len - i), open)) continue;
        const usize from = i + open.len;
        for (usize to = from; to + close.len <= text.len; ++to)
            if (str_begins(Str(text.ptr + to, text.len - to), close)) return Str(text.ptr + from, to - from);
        return {};
    }
    return {};
}

// The notice that something that went on by itself has ended.
void running_ended(Talk* talk, Str notice, i64 when) {
    if (!str_begins(notice, "<task-notification>")) return;
    const Str task = between(notice, "<task-id>", "</task-id>"), call = between(notice, "<tool-use-id>", "</tool-use-id>");
    const Str status = between(notice, "<status>", "</status>");
    if (!status.len) return;
    running_only(talk, [&](const Running& r) { return !str_eq(r.task, task) && !str_eq(r.call, call); });
    Trials& trials = talk->trials;
    for (u32 i = 0; i < trials.trying_count; ++i) {
        const Trying one = trials.trying[i];
        if (!one.task[0] || (!str_eq(one.task, task) && !str_eq(one.call, call))) continue;
        trying_only(&trials, [&](const Trying& other) { return !str_eq(other.call, one.call); });
        const Str summary = between(notice, "<summary>", "</summary>"); // of what it wrote nothing is here
        i32 code = -1;
        for (Str rest = summary; rest.len;) { // the last one: the command itself is there too
            const usize at = str_find(rest, "exit code ");
            if (at == rest.len) break;
            code = number_after(rest, "exit code ");
            rest = str_part(rest, at + 1);
        }
        tried(&trials, one, trial_outcome({}, code_that_tells(one.command, code)), when);
        break;
    }
}

// The request to write a file has its answer.
void written(Talk* talk, Str call, bool refused, i64 when) {
    for (u32 i = 0; i < talk->count; ++i) {
        if (!str_eq(talk->files[i].call, call)) continue;
        talk->files[i].call[0] = 0;
        if (!refused && file_counts(talk->files[i].path)) talk->trials.wrote = max_of(talk->trials.wrote, when);
        if (refused) forget(talk, i);
        return;
    }
}

void answered(Talk* talk, Str call, bool refused, i64 when) {
    if (talk->call[0] && str_eq(talk->call, call)) {
        talk->call[0] = talk->wants[0] = 0;
        if (talk->chooses) talk->question[0] = 0;
        talk->chooses = false;
    }
    written(talk, call, refused, when);
}

// A tool that writes a file is asked for.
void writes(Talk* talk, Str block) {
    Str input;
    const bool notebook = json_is(block, "name", "NotebookEdit");
    if (!notebook && !json_is(block, "name", "Write") && !json_is(block, "name", "Edit") && !json_is(block, "name", "MultiEdit")) return;
    Scratch scratch;
    if (json_member(block, "input", &input)) touched(talk, json_string(input, notebook ? "notebook_path" : "file_path", scratch.arena), json_string(block, "id"));
}

// After a sign that ends a sentence there is a space, or the end: "0.3.0" and "a.cpp" end none. What closes a word may be between them.
bool sentence_ends(Str text, usize at) {
    const char c = text.ptr[at];
    if (c != '.' && c != '!' && c != '?') return false;
    for (++at; at < text.len && !blank(text.ptr[at]); ++at) {
        const u8 next = static_cast<u8>(text.ptr[at]);
        if (next == 0xC2 && at + 1 < text.len && static_cast<u8>(text.ptr[at + 1]) == 0xBB) ++at; // a closing quotation mark
        else if (next != '*' && next != '_' && next != ')' && next != '"' && next != '\'') return false;
    }
    return true;
}

// Whether another sentence begins at `from`, after a space.
bool sentence_begins(Str text, usize from) {
    if (from < 2 || !blank(text.ptr[from - 1])) return false;
    usize at = from - 2;
    while (at && (text.ptr[at] == '*' || text.ptr[at] == ')' || text.ptr[at] == '"')) --at;
    return sentence_ends(text, at);
}

// What a line is made of, past the signs of a list, of a quotation and of a title.
Str words_of(Str line) {
    line = str_trim(line);
    while (line.len && (line.ptr[0] == '>' || line.ptr[0] == '#' || ((line.ptr[0] == '-' || line.ptr[0] == '*') && line.len > 1 && line.ptr[1] == ' '))) line = str_trim(Str(line.ptr + 1, line.len - 1));
    return line;
}

void says(Talk* talk, Str text, bool last) {
    const Str words = first_words(text), question = last ? closing_question(text) : Str();
    if (words.len) one_line(words, talk->said, sizeof(talk->said), true);
    one_line(question, talk->question, sizeof(talk->question), true);
    talk->option_count = 0;
    talk->ended = last;
    talk->stopped = false;
}

// A question with its choices: the first, if there are more. The others come when it is answered, and the terminal has them all.
void chooses(Talk* talk, Str input) {
    Str questions, question, options, option;
    if (!json_member(input, "questions", &questions) || questions.ptr[0] != '[' || !json_next(&questions, &question)) return;
    Scratch scratch;
    one_line(json_string(question, "question", scratch.arena), talk->question, sizeof(talk->question), true);
    talk->chooses = talk->question[0] != 0;
    talk->option_count = 0;
    if (!json_member(question, "options", &options)) return;
    while (talk->option_count < k_most_options && json_next(&options, &option)) one_line(json_string(option, "label", scratch.arena), talk->options[talk->option_count++], sizeof(talk->options[0]), true);
}

// A tool is asked for: what for, as Claude says it itself where it does.
void sets_out(Talk* talk, Str block, i64 when) {
    Scratch scratch;
    Str input;
    if (!json_member(block, "input", &input)) return;
    talk->ended = talk->stopped = talk->chooses = false;
    talk->question[0] = 0;
    talk->option_count = 0;
    format(talk->call, sizeof(talk->call), "%s", json_string(block, "id"));
    const Str name = json_string(block, "name");
    if (str_eq(name, "AskUserQuestion")) {
        chooses(talk, input);
        return;
    }
    if (str_eq(name, "ExitPlanMode")) {
        format(talk->question, sizeof(talk->question), "Ha un piano: va bene?");
        talk->chooses = true;
        return;
    }
    Str what = json_string(input, "description", scratch.arena);
    static constexpr const char* k_members[] = {"file_path", "notebook_path", "command", "url", "query", "pattern"};
    for (const char* member : k_members)
        if (!what.len) what = json_string(input, member, scratch.arena);
    one_line(what.len ? what : name, talk->wants, sizeof(talk->wants));
    Str file;
    if (!when || json_member(input, "file_path", &file) || json_member(input, "notebook_path", &file)) return; // (a file is told in its own place)
    if (talk->running_count == k_most_running) return;
    Running& r = talk->running[talk->running_count++];
    r = Running{};
    format(r.call, sizeof(r.call), "%s", talk->call);
    one_line(talk->wants, r.what, sizeof(r.what));
    r.since = when;
}

i64 number_at(Str text, usize at, usize digits) {
    i64 value = 0;
    for (usize i = 0; i < digits; ++i) {
        const char c = text.ptr[at + i];
        if (c < '0' || c > '9') return -1;
        value = value * 10 + (c - '0');
    }
    return value;
}

} // namespace

Works trials_say(const Trials& t, const Trial** last) {
    const Trial* said = t.test.how != Outcome::Unknown ? &t.test : &t.build; // that it can be built does not say that the tests pass
    if (t.build.how == Outcome::Failed && t.build.began >= t.test.began) said = &t.build;
    if (last) *last = said;
    if (said->how == Outcome::Unknown) return Works::Unsaid;
    return t.wrote > said->began ? Works::Again : said->how == Outcome::Passed ? Works::Yes : Works::No;
}

i64 unix_time(Str text) {
    if (text.len < 20 || text.ptr[4] != '-' || text.ptr[7] != '-' || text.ptr[10] != 'T' || text.ptr[13] != ':' || text.ptr[16] != ':' || text.ptr[text.len - 1] != 'Z') return 0;
    i64 year = number_at(text, 0, 4);
    const i64 month = number_at(text, 5, 2), day = number_at(text, 8, 2), hour = number_at(text, 11, 2), minute = number_at(text, 14, 2), second = number_at(text, 17, 2);
    if (year < 1970 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60) return 0;
    // The days since 1970, with a year that begins in March: the day that is there every four years is then the last one.
    if (month <= 2) --year;
    const i64 era = year / 400, of_era = year - era * 400, of_year = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const i64 days = era * 146097 + of_era * 365 + of_era / 4 - of_era / 100 + of_year - 719468;
    return ((days * 24 + hour) * 60 + minute) * 60 + second;
}

Str first_words(Str text) {
    bool code = false;
    for (Str line; next_line(&text, &line);) {
        const Str whole = str_trim(line);
        if (str_begins(whole, "```")) {
            code = !code;
            continue;
        }
        if (code || !whole.len || whole.ptr[0] == '#' || whole.ptr[0] == '|' || str_begins(whole, "---")) continue;
        const Str words = words_of(whole);
        for (usize i = 0; i < words.len; ++i)
            if (i >= 24 && sentence_ends(words, i)) return Str(words.ptr, i + 1);
        if (words.len) return words;
    }
    return {};
}

Str closing_question(Str text) {
    constexpr usize k_after = 320; // a proposal, the choices it gives: longer, it is not what the text ends with
    text = str_trim(text);
    u32 fences = 0;
    for (usize i = text.len; i-- > 0 && text.len - i <= k_after;) {
        if (i + 3 <= text.len && str_begins(Str(text.ptr + i, text.len - i), "```")) ++fences;
        if (fences % 2 || text.ptr[i] != '?' || !i || blank(text.ptr[i - 1]) || !sentence_ends(text, i)) continue;
        usize from = i;
        while (from && text.ptr[from - 1] != '\n' && !sentence_begins(text, from)) --from;
        usize line = from;
        while (line && text.ptr[line - 1] != '\n') --line;
        if (text.ptr[line] == '|') return {}; // in a table: a name
        usize to = i + 1;
        while (to < text.len && !blank(text.ptr[to])) ++to; // what closes it
        return words_of(Str(text.ptr + from, to - from));
    }
    return {};
}

void talk_line(Talk* talk, Str line) {
    // Many lines say nothing of this, and some are of megabytes: a look at them before they are read.
    const bool of_user = str_has(line, "\"type\":\"user\""), of_claude = !of_user && str_has(line, "\"type\":\"assistant\"");
    if (!of_user && !of_claude && str_has(line, "\"queue-operation\"")) { // what has come while it was at work: a notice too
        Scratch notice;
        if (json_is(line, "type", "queue-operation") && json_is(line, "operation", "enqueue")) running_ended(talk, json_string(line, "content", notice.arena), unix_time(json_string(line, "timestamp")));
        return;
    }
    if (!of_user && !of_claude && !str_has(line, "\"away_summary\"")) return;
    if (json_bool(line, "isSidechain") || json_bool(line, "isMeta") || json_bool(line, "isCompactSummary")) return;
    Scratch scratch;
    const i64 when = unix_time(json_string(line, "timestamp"));
    if (!of_user && !of_claude) {
        if (!json_is(line, "type", "system") || !json_is(line, "subtype", "away_summary")) return;
        Str text = str_trim(json_string(line, "content", scratch.arena));
        const Str advice = "(turn off recaps in /config)"; // it is for the terminal
        if (text.len > advice.len && str_eq(Str(text.ptr + text.len - advice.len, advice.len), advice)) text.len -= advice.len;
        one_line(text, talk->recap, sizeof(talk->recap), true);
        return;
    }
    Str message, content;
    if (!json_member(line, "message", &message) || !json_member(message, "content", &content)) return;
    if (content.ptr[-1] == '"') { // a text, and not a list of blocks
        Str origin;
        if (!of_user) return;
        if (json_member(line, "origin", &origin) && !json_is(origin, "kind", "human")) { // a notice, or another agent
            running_ended(talk, json_string(message, "content", scratch.arena), when);
            return;
        }
        if (asked(talk, json_string(message, "content", scratch.arena)) && when) talk->when = talk->began = when;
        return;
    }
    if (of_claude) talk->recap[0] = 0; // it goes on: that was before
    const i64 at = when ? when : talk->when;
    bool tried = false;
    for (Str block; json_next(&content, &block);) {
        if (of_claude && json_is(block, "type", "tool_use")) {
            sets_out(talk, block, when);
            writes(talk, block);
            tries(talk, block, at);
        } else if (of_claude && json_is(block, "type", "text")) {
            const bool failed = json_bool(line, "isApiErrorMessage");
            says(talk, json_string(block, "text", scratch.arena), failed || json_is(message, "stop_reason", "end_turn"));
            talk->failed = failed;
        } else if (of_user && json_is(block, "type", "tool_result")) {
            answered(talk, json_string(block, "tool_use_id"), json_bool(block, "is_error"), at);
            tried = trial_answered(&talk->trials, block, line, at) || tried;
            running_answered(talk, json_string(block, "tool_use_id"), line);
        } else if (of_user && json_is(block, "type", "text")) {
            if (asked(talk, json_string(block, "text", scratch.arena)) && !talk->stopped) talk->began = when;
            break;
        }
    }
    if (of_user) touched_by_command(talk, line, tried, at);
    if (when) talk->when = when;
}

void helper_line(Talk* talk, Str line) {
    const bool of_user = str_has(line, "\"type\":\"user\""), of_claude = !of_user && str_has(line, "\"type\":\"assistant\"");
    if (!of_user && !of_claude) return;
    const i64 when = unix_time(json_string(line, "timestamp"));
    if (!when || when < talk->began) return; // it was at work already before
    Str message, content;
    if (!json_member(line, "message", &message) || !json_member(message, "content", &content) || content.ptr[-1] == '"') return;
    bool tried = false;
    for (Str block; json_next(&content, &block);) {
        if (of_claude && json_is(block, "type", "tool_use")) {
            writes(talk, block);
            tries(talk, block, when);
        } else if (of_user && json_is(block, "type", "tool_result")) {
            written(talk, json_string(block, "tool_use_id"), json_bool(block, "is_error"), when);
            tried = trial_answered(&talk->trials, block, line, when) || tried;
        }
    }
    if (of_user) touched_by_command(talk, line, tried, when);
}

void past_line(PastChat* chat, Str line) {
    if (line.len > 65536) return;
    Scratch scratch;
    if (json_is(line, "type", "ai-title")) {
        if (!chat->named) one_line(json_string(line, "aiTitle", scratch.arena), chat->title, sizeof(chat->title));
    } else if (json_is(line, "type", "custom-title")) {
        const Str title = json_string(line, "customTitle", scratch.arena);
        chat->named = title.len != 0;
        if (title.len) one_line(title, chat->title, sizeof(chat->title));
    } else if (json_is(line, "type", "last-prompt")) {
        const Str asked = str_trim(json_string(line, "lastPrompt", scratch.arena));
        if (asked.len && asked.ptr[0] != '<') one_line(asked, chat->asked, sizeof(chat->asked));
    }
}

} // namespace orbit
