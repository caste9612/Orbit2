#include "telling.h"

namespace orbit {
namespace {

using term::BlockedOn;
using term::ProgramState;
using term::ProgramStatus;

// Who is told, when there are many. Something of before, that has been looked at, only when there is nothing else.
u32 weight(const ProgramStatus& s, bool news) {
    switch (s.state) {
    case ProgramState::Blocked: return 7;
    case ProgramState::Error: return news ? 6 : 2;
    case ProgramState::Working: return s.id.len ? 4 : 5; // the program itself says more than one of its parts
    case ProgramState::Done: return news ? 3 : 2;
    default: return 1;
    }
}

Tells as_told(ProgramState state) {
    switch (state) {
    case ProgramState::Blocked: return Tells::Waits;
    case ProgramState::Error: return Tells::Failed;
    case ProgramState::Working: return Tells::Works;
    case ProgramState::Done: return Tells::Done;
    default: return Tells::Resting;
    }
}

// What it wants, or that it has failed, as Orbit says it; with its own words, if it has some.
void words_of(const ProgramStatus& s, char* out, usize capacity) {
    const Str own = s.message.len ? s.message : s.title;
    const char* wants = "";
    if (s.state == ProgramState::Blocked) {
        if (s.blocked_on == BlockedOn::Permission) wants = "Chiede il permesso";
        else if (s.blocked_on == BlockedOn::Auth) wants = "Chiede di accedere";
        else if (!own.len) wants = "Chiede qualcosa";
    } else if (s.state == ProgramState::Error) {
        wants = "Non riuscito";
    }
    format(out, capacity, "%s%s%s", wants, wants[0] && own.len ? ": " : "", own);
}


} // namespace

void telling_read(Telling* t, term::ProgramStatuses now, bool seen, i64 time) {
    if (seen) t->looked = t->ended;
    const ProgramStatus* who = nullptr;
    u32 most = 0, works = 0;
    bool news = false;
    for (u32 i = 0; i < now.count; ++i) {
        const ProgramStatus& s = now.items[i];
        const bool ends = s.state == ProgramState::Done || s.state == ProgramState::Error, is_news = ends && s.number > t->looked;
        t->last = max_of(t->last, s.number);
        if (ends) t->ended = max_of(t->ended, s.number);
        else if (s.number <= t->gone) continue;
        works += s.state == ProgramState::Working ? 1 : 0;
        const u32 its = weight(s, is_news);
        if (who && (its < most || (its == most && s.number < who->number))) continue; // of two alike, the last that spoke
        who = &s;
        most = its;
        news = is_news;
    }
    const Tells was = t->is;
    const u64 number = t->number;
    t->is = who ? as_told(who->state) : Tells::Nothing;
    t->news = news;
    t->number = who ? who->number : 0;
    t->others = t->is == Tells::Works ? works - 1 : 0;
    t->words[0] = t->at.what[0] = 0;
    t->progress = t->is == Tells::Works ? who->progress : -1;
    if (t->is != was || (t->is != Tells::Works && t->number != number)) t->when = time;
    if (!who) return;
    if (t->is == Tells::Works) format(t->at.what, sizeof(t->at.what), "%s", who->message.len ? who->message : who->title.len ? who->title : who->progress >= 0 ? Str("Lavora") : Str());
    else words_of(*who, t->words, sizeof(t->words));
    t->at.since = t->when;
}

} // namespace orbit