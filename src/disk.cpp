#include "disk.h"

namespace orbit {
namespace {

char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

bool same_name(Str a, Str b) { // as Windows sees it, for the letters without accents
    if (a.len != b.len) return false;
    for (usize i = 0; i < a.len; ++i)
        if (lower(a.ptr[i]) != lower(b.ptr[i])) return false;
    return true;
}

} // namespace

const char* name_problem(Str name) {
    if (!name.len) return "manca il nome";
    if (name.len > 200) return "troppo lungo";
    for (usize i = 0; i < name.len; ++i)
        if (static_cast<u8>(name.ptr[i]) < 32 || std::memchr("<>:\"/\\|?*", name.ptr[i], 9)) return "segno non ammesso";
    if (name.ptr[name.len - 1] == '.' || name.ptr[name.len - 1] == ' ' || name.ptr[0] == ' ') return "nome non ammesso"; // Windows takes them away
    usize stem = 0;
    while (stem < name.len && name.ptr[stem] != '.') ++stem;
    const Str first(name.ptr, stem);
    static const char* const devices[] = {"con", "prn", "aux", "nul"};
    for (const char* d : devices)
        if (same_name(first, d)) return "nome di Windows";
    if (stem == 4 && (same_name(Str(name.ptr, 3), "com") || same_name(Str(name.ptr, 3), "lpt")) && name.ptr[3] >= '1' && name.ptr[3] <= '9') return "nome di Windows";
    if (same_name(name, ".git")) return "nome di git";
    return nullptr;
}

const char* disk_do(DiskWork what, const char* from, const char* to) {
    if (what == DiskWork::Trash) {
        if (os::path_kind(from) == os::PathKind::None) return nullptr; // somebody else has done it
        return os::file_trash(from) ? nullptr : "Non va nel Cestino: \xC3\xA8 rimasto dov'\xC3\xA8";
    }
    const bool only_letters = what == DiskWork::Rename && same_name(from, to); // "Tema" for "tema": it is there, and it is that one
    if (!only_letters && os::path_kind(to) != os::PathKind::None) return "C'\xC3\xA8 gi\xC3\xA0 qualcosa con quel nome";
    switch (what) {
    case DiskWork::NewFile: return os::file_write(to, "", 0) ? nullptr : "Il file non si crea";
    case DiskWork::NewFolder: return os::dir_create(to) ? nullptr : "La cartella non si crea";
    default: return os::file_rename(from, to) ? nullptr : "Il nome non cambia: qualcuno lo sta usando";
    }
}

} // namespace orbit
