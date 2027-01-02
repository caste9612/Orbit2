#include "reading.h"

#include "lines_in.h"
#include "talk_line.h"

#include <cstring>

namespace orbit {
namespace {

void read_story(void* user) {
    Reading* r = static_cast<Reading*>(user);
    const u64 before = r->at;
    r->another = file_is_another(r->path, before);
    if (r->another) return;
    const auto take = [r](Str line) {
        if (!r->stop) story_line(&r->story, line);
    };
    lines_in(r->path, &r->at, 0, take, &r->stop);
    r->more = r->at != before;
}

// The questions there were stay as they are, but for the last: what is done now is done for that one.
void make_rows(Reading* r) {
    const u32 same = r->row_count ? r->row_count - 1 : 0;
    if (r->story.turn_count > r->row_count) {
        TurnRow* added = extend_array<TurnRow>(&r->row_memory, r->story.turn_count - r->row_count);
        if (!r->rows) r->rows = added;
    }
    r->row_count = r->story.turn_count;
    for (u32 i = same; i < r->row_count; ++i) {
        Scratch scratch;
        const Turn& turn = r->story.turns[i];
        const TurnWork work = story_work(r->story, turn, scratch.arena);
        TurnRow row;
        one_line(turn.asked, row.asked, sizeof(row.asked), true);
        row.began = turn.began;
        row.files = work.file_count;
        row.added = work.added;
        row.removed = work.removed;
        row.stopped = turn.stopped;
        row.failed = turn.failed;
        r->rows[i] = row;
    }
}

// All that is shown of the question that is open is taken out of the story here, when no job is writing in it. The words stay where
// they are: a story only adds.
void make_open(Reading* r) {
    if (r->last && r->row_count) r->open = static_cast<i32>(r->row_count) - 1;
    r->turned = false;
    arena_reset(&r->open_memory);
    r->stages = {};
    if (r->open < 0 || r->open >= static_cast<i32>(r->row_count)) return;
    const Turn& turn = r->story.turns[r->open];
    r->asked = turn.asked;
    r->began = turn.began;
    r->stopped = turn.stopped;
    r->stages = stages_of(r->story, turn, &r->open_memory);
    if (r->open != r->made) {
        r->from = r->stages.count > k_stages_shown ? r->stages.count - k_stages_shown : 0;
        r->whole = -1;
        r->made = r->open;
    }
    const u64 is = hash_bytes(r->stages.answer.ptr, r->stages.answer.len, static_cast<u64>(r->open) + 1);
    if (is != r->answer_is) ui::reader_set(&r->answer, r->stages.answer);
    r->answer_is = is;
}

void start_over(Reading* r) {
    if (r->story.words.base) story_close(&r->story);
    story_open(&r->story);
    arena_reset(&r->row_memory);
    arena_reset(&r->open_memory);
    r->rows = nullptr;
    r->row_count = 0;
    r->stages = {};
    r->open = r->made = r->whole = -1;
    r->last = r->at_end = true;
    r->known = false;
    r->at = 0;
}

} // namespace

Reading* reading_make() {
    Arena own = arena_create(CELERE_KB(64));
    Reading* r = push_new<Reading>(&own);
    r->own = own;
    r->row_memory = arena_create(CELERE_MB(64));
    r->open_memory = arena_create(CELERE_MB(64));
    ui::reader_init(&r->answer);
    return r;
}

void reading_free(Reading* r) {
    if (!r) return;
    r->stop = true;
    if (r->going) job_wait(r->job);
    if (r->story.words.base) story_close(&r->story);
    ui::reader_destroy(&r->answer);
    arena_destroy(&r->row_memory);
    arena_destroy(&r->open_memory);
    Arena own = r->own;
    arena_destroy(&own);
}

void reading_update(Reading* r, const char* path, u32 grown) {
    if (r->going) {
        if (!job_done(r->job)) return; // (its end makes a frame)
        r->going = false;
        if (r->another) {
            start_over(r);
            sent_over(&r->sent);
            r->wanted = true;
            r->more = r->another = false;
        }
        if (r->more || !r->known) {
            make_rows(r);
            if (r->last || !r->known) make_open(r);
            sent_look(&r->sent, r->story);
        }
        r->known = true;
    }
    if (path && !str_eq(r->path, path)) {
        if (r->path[0]) sent_over(&r->sent); // what was said in the one before is there
        format(r->path, sizeof(r->path), "%s", path);
        start_over(r);
        r->wanted = true;
    }
    if (r->turned) make_open(r);
    if (!path) return;
    if (grown != r->grown) r->wanted = true;
    r->grown = grown;
    if (!r->wanted) return;
    r->wanted = false;
    r->going = true;
    r->job = job_start(read_story, r);
}

void reading_open(Reading* r, i32 which) {
    r->open = which == r->open ? -1 : which;
    r->last = r->open >= 0 && r->open == static_cast<i32>(r->row_count) - 1;
    r->turned = true;
    r->made = -1;
    r->at_end = r->last;
    r->stages = {};
    app::request_frame();
}

void reading_said(Reading* r, bool at_work) {
    reading_sends(r, Str(r->draft), at_work);
    r->draft[0] = 0;
    r->draft_kept_at = 0;
}

void reading_sends(Reading* r, Str words, bool at_work) {
    sent_add(&r->sent, words, at_work, ui::now());
    r->turned = !r->last; // one was reading a question of before
    r->last = r->at_end = true;
    r->bring_for = 0;
    app::request_frame();
}

void reading_invent(Reading* r, Str lines) {
    start_over(r);
    for (Str line; next_line(&lines, &line);) story_line(&r->story, line);
    make_rows(r);
    make_open(r);
    sent_look(&r->sent, r->story);
    r->known = true;
}

} // namespace orbit
