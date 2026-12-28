#include "stages.h"

#include "talk.h"
#include "talk_line.h"

namespace orbit {
namespace {

void file_in(Stage* stage, TurnFile* room, const Step& step) {
    TurnFile* files = room;
    u32 at = 0;
    while (at < stage->file_count && !str_eq(files[at].path, step.text)) ++at;
    if (at == stage->file_count) new (&files[stage->file_count++]) TurnFile{step.text};
    files[at].added += step.added;
    files[at].removed += step.removed;
    stage->files = files;
}

// Those of the steps from `first` to `end` that are commands.
Str commands_in(const Step* steps, u32 first, u32 end, u32 count, Arena* arena) {
    constexpr u32 k_most = 8;
    u32 skip = count > k_most ? count - k_most : 0;
    const usize room = k_most * 160 + 40;
    char* out = static_cast<char*>(arena_push(arena, room, 1));
    usize at = skip ? format(out, room, "\xE2\x80\xA6") : 0;
    for (u32 i = first; i < end; ++i) {
        if (steps[i].kind != StepKind::Ran || (skip && skip--)) continue;
        char line[150];
        one_line(steps[i].text, line, sizeof(line));
        at += format(out + at, room - at, "%s%s", at ? "\n" : "", line);
    }
    return Str(out, at);
}

} // namespace

Stages stages_of(const Story& s, const Turn& turn, Arena* arena) {
    Stages out;
    // What it said last is the answer, if nothing came after it.
    u32 count = turn.count;
    if (count) {
        const Step& last = s.steps[turn.first + count - 1];
        if (last.kind == StepKind::Said && last.last) {
            --count;
            out.answer = str_trim(last.text);
            const Str asks = closing_question(out.answer);
            if (asks.len && asks.ptr + asks.len == out.answer.ptr + out.answer.len) {
                const Str before = str_trim(Str(out.answer.ptr, static_cast<usize>(asks.ptr - out.answer.ptr)));
                usize line = before.len;
                while (line && before.ptr[line - 1] != '\n') --line;
                // A question that is a line of its own; in the middle of one, or in a list, it stays where it was written.
                if (!before.len || (asks.ptr > out.answer.ptr && asks.ptr[-1] == '\n')) {
                    out.question = asks;
                    out.answer = before;
                }
            }
        }
    }
    out.items = push_array<Stage>(arena, count + 1);
    u32 most_files = 0;
    for (u32 i = 0; i < count; ++i) most_files += s.steps[turn.first + i].kind == StepKind::Wrote;
    TurnFile* room = push_array<TurnFile>(arena, most_files + 1);
    Stage* now = nullptr; // the one that what is done goes to
    u32 since = 0;        // its first step
    const auto end = [&](u32 step) {
        if (!now) return;
        room += now->file_count;
        if (now->commands) now->did = commands_in(s.steps, turn.first + since, turn.first + step, now->commands, arena);
    };
    const auto begin = [&](u32 step, StageKind kind, Str said) -> Stage* {
        end(step);
        since = step;
        now = new (&out.items[out.count++]) Stage();
        now->kind = kind;
        now->said = str_trim(said);
        return now;
    };
    for (u32 i = 0; i < count; ++i) {
        const Step& step = s.steps[turn.first + i];
        const bool speaks = step.kind == StepKind::Said || step.kind == StepKind::Heard || step.kind == StepKind::Chose;
        if (speaks) {
            begin(i, step.kind == StepKind::Said ? StageKind::Work : step.kind == StepKind::Heard ? StageKind::Heard : StageKind::Choice, step.text)->reply = step.reply;
            continue;
        }
        Stage* const to = now && now->kind == StageKind::Work ? now : begin(i, StageKind::Work, {});
        if (step.kind == StepKind::Looked) to->looked += step.times;
        if (step.kind == StepKind::Wrote && !step.failed) file_in(to, room, step);
        if (step.kind != StepKind::Ran) continue;
        ++to->commands;
        if (step.failed) {
            ++to->failed;
            to->failure = step.text;
        }
        to->ends_badly = step.failed;
        if (step.open) to->running = step.text;
    }
    end(count);
    // To have only looked around, without a word, is nothing to read.
    u32 kept = 0;
    for (u32 i = 0; i < out.count; ++i) {
        const Stage& stage = out.items[i];
        if (stage.said.len || stage.file_count || stage.commands) out.items[kept++] = stage;
    }
    out.count = kept;
    return out;
}

} // namespace orbit
