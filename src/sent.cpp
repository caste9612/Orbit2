#include "sent.h"

#include "celere/core/text.h"
#include "celere/core/utf8.h"

#include <cstring>

namespace orbit {
namespace {

constexpr f64 k_quiet = 6, k_quiet_command = 1.5; // seconds at rest, with nothing that comes; "/model" and those like it are in no conversation

bool blank(char c) { return static_cast<u8>(c) <= ' '; }

// `words` are in `*whole`, however the lines are broken: `*whole` is then what comes after them.
bool take_words(Str* whole, Str words) {
    usize first = 0;
    while (first < words.len && blank(words.ptr[first])) ++first;
    if (first == words.len) return false;
    for (usize from = 0; from < whole->len; ++from) {
        if (whole->ptr[from] != words.ptr[first]) continue;
        usize a = from, b = first;
        while (true) {
            while (b < words.len && blank(words.ptr[b])) ++b;
            if (b == words.len) {
                *whole = Str(whole->ptr + a, whole->len - a);
                return true;
            }
            while (a < whole->len && blank(whole->ptr[a])) ++a;
            if (a == whole->len || whole->ptr[a] != words.ptr[b]) break;
            ++a, ++b;
        }
    }
    return false;
}

// Several that were waiting may come as one. A picture has another name there than the one it was sent with: what is like none of
// them is the first, since they come in their order.
void has_come(Sent* s, Str text) {
    bool found = false;
    for (u32 i = 0; i < s->count;) {
        if (take_words(&text, s->items[i].words)) sent_forget(s, i), found = true;
        else ++i;
    }
    if (!found && s->count) sent_forget(s, 0);
}

} // namespace

void sent_forget(Sent* s, u32 which) {
    if (which >= s->count) return;
    for (u32 i = which + 1; i < s->count; ++i) s->items[i - 1] = s->items[i];
    --s->count;
}

void sent_over(Sent* s) { s->count = s->turns = s->steps = 0; }

void sent_add(Sent* s, Str words, bool at_work, f64 now) {
    for (u32 i = s->count; i-- > 0;)
        if (s->items[i].state == SentState::Quiet) sent_forget(s, i);
    if (s->count == k_most_sent) sent_forget(s, 0);
    const u32 last = min_of(s->count, k_most_sent - 1);
    s->count = last + 1;
    SentItem& item = s->items[last];
    item = {};
    words = str_trim(words);
    usize length = min_of(words.len, sizeof(item.words) - 1);
    while (length < words.len && length && utf8_inside(words.ptr[length])) --length; // a letter is whole or it is not there
    std::memcpy(item.words, words.ptr, length);
    item.words[length] = 0;
    item.at = now;
    item.state = at_work ? SentState::Queue : SentState::Going;
}

void sent_look(Sent* s, const Story& story) {
    if (story.turn_count < s->turns || story.step_count < s->steps) s->turns = s->steps = 0; // another one
    if (s->count) {
        for (u32 i = s->turns; i < story.turn_count && s->count; ++i)
            if (story.turns[i].asked.len) has_come(s, story.turns[i].asked);
        for (u32 i = s->steps; i < story.step_count && s->count; ++i)
            if (story.steps[i].kind == StepKind::Heard) has_come(s, story.steps[i].text);
    }
    s->turns = story.turn_count;
    s->steps = story.step_count;
}

f64 sent_wait(Sent* s, bool at_work, f64 now) {
    f64 wait = 0;
    for (u32 i = 0; i < s->count; ++i) {
        SentItem& item = s->items[i];
        if (item.state == SentState::Quiet) continue;
        if (at_work) {
            item.at = 0;
            continue;
        }
        if (item.at <= 0) item.at = now; // it has just stopped: what was waiting goes now
        const f64 left = item.at + (item.words[0] == '/' ? k_quiet_command : k_quiet) - now;
        if (left <= 0) item.state = SentState::Quiet;
        else if (wait <= 0 || left < wait) wait = left;
    }
    return wait;
}

} // namespace orbit
