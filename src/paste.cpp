#include "paste.h"

#include "celere/gfx/image.h"
#include "clock.h"

namespace orbit {
namespace {

constexpr i64 k_kept_for = 30 * 24 * 3600; // the notes name them too, and a prompt may wait
constexpr const char k_begins[] = "immagine-"; // only what is called so is deleted

struct Picture {
    char folder[700] = "", path[900] = "";
    u32 slot = 0;
    JobHandle job;
    bool going = false, kept = false; // the job's, the second, while it is going
};
Picture g;

void keep_it(void*) {
    Scratch scratch;
    os::ClipboardImage picture;
    g.kept = os::clipboard_get_image(scratch.arena, &picture) && picture_keep(g.folder, picture, time_now(), g.path, sizeof(g.path));
}

bool is_plain(u8 c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80 || c == '\\' || c == '/' || c == ':' || c == '.' || c == '-' || c == '_'; }

} // namespace

usize paths_as_text(const Str* paths, u32 count, bool powershell, char* out, usize capacity) {
    usize at = 0;
    for (u32 i = 0; i < count; ++i) {
        const Str path = paths[i];
        if (!path.len || at + path.len * 2 + 4 > capacity) continue; // all of it, or nothing
        bool plain = true;
        for (usize c = 0; c < path.len; ++c) plain = plain && is_plain(static_cast<u8>(path.ptr[c]));
        const char quote = powershell ? '\'' : '"'; // between double ones PowerShell would look for its variables
        if (!plain) out[at++] = quote;
        for (usize c = 0; c < path.len; ++c) {
            if (path.ptr[c] == quote) out[at++] = quote;
            out[at++] = path.ptr[c];
        }
        if (!plain) out[at++] = quote;
        out[at++] = ' '; // what is written next is another thing
    }
    if (at < capacity) out[at] = 0;
    return at;
}

usize path_as_mention(Str path, char* out, usize capacity) {
    const char* const quote = std::memchr(path.ptr, ' ', path.len) ? "\"" : "";
    if (path.len + 5 > capacity) return 0; // all of it, or nothing
    return format(out, capacity, "@%s%s%s ", quote, path, quote);
}

bool picture_keep(const char* folder, const os::ClipboardImage& picture, i64 now, char* path, usize capacity) {
    if (!os::dir_create(folder)) return false;
    Scratch scratch;
    const os::DirList list = os::dir_list(folder, scratch.arena);
    constexpr usize k_name = sizeof(k_begins) - 1;
    u32 same = 0;
    std::tm when = {};
    const std::time_t seconds = static_cast<std::time_t>(now);
    localtime_s(&when, &seconds);
    char name[64];
    const usize length = format(name, sizeof(name), "%s%04d%02d%02d-%02d%02d%02d", k_begins, when.tm_year + 1900, when.tm_mon + 1, when.tm_mday, when.tm_hour, when.tm_min, when.tm_sec);
    for (u32 i = 0; i < list.count; ++i) {
        const os::DirEntry& e = list.entries[i];
        if (e.is_dir || e.name.len < k_name || !str_eq(Str(e.name.ptr, k_name), k_begins)) continue;
        if (e.name.len >= length && str_eq(Str(e.name.ptr, length), Str(name, length))) ++same; // two in a second
        if (e.modified + k_kept_for >= now) continue;
        format(path, capacity, "%s\\%s", folder, e.name);
        os::file_delete(path);
    }
    if (same) format(path, capacity, "%s\\%s-%u.png", folder, name, same + 1);
    else format(path, capacity, "%s\\%s.png", folder, name);
    for (char* c = path; *c; ++c)
        if (*c == '/') *c = '\\'; // as whoever reads it expects
    gfx::Image image;
    image.pixels = const_cast<u8*>(picture.bgra); // (they are only read)
    image.width = picture.width;
    image.height = picture.height;
    image.pitch = picture.pitch;
    return gfx::image_save_png(path, image);
}

void paste_init(const char* folder) { format(g.folder, sizeof(g.folder), "%s", folder); }

bool paste_picture(u32 slot) {
    if (g.going || !g.folder[0] || !os::clipboard_has_image()) return false;
    g.slot = slot;
    g.going = true;
    g.kept = false;
    g.job = job_start(keep_it, nullptr);
    return true;
}

bool paste_ready(u32* slot, Str* path) {
    if (!g.going || !job_done(g.job)) return false;
    g.going = false;
    *slot = g.slot;
    *path = g.kept ? Str(g.path) : Str();
    return true;
}

void paste_close() {
    if (g.going) job_wait(g.job);
    g.going = false;
}

} // namespace orbit
