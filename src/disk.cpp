#include "disk.h"

namespace orbit {
namespace {

constexpr const char* k_taken = "C'\xC3\xA8 gi\xC3\xA0 qualcosa con quel nome";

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
        if (str_same(first, d)) return "nome di Windows";
    if (stem == 4 && (str_same(Str(name.ptr, 3), "com") || str_same(Str(name.ptr, 3), "lpt")) && name.ptr[3] >= '1' && name.ptr[3] <= '9') return "nome di Windows";
    if (str_same(name, ".git")) return "nome di git";
    return nullptr;
}

const char* disk_do(DiskWork what, const char* from, const char* to) {
    if (what == DiskWork::Trash) {
        if (os::path_kind(from) == os::PathKind::None) return nullptr; // somebody else has done it
        return os::file_trash(from) ? nullptr : "Non va nel Cestino: \xC3\xA8 rimasto dov'\xC3\xA8";
    }
    if (what == DiskWork::Rename) { // the disk says whether another one has it: "Tema" for "tema" is the same file, and of two names that read alike it may not be so
        if (os::file_rename(from, to, false)) return nullptr;
        return !str_same(from, to) && os::path_kind(to) != os::PathKind::None ? k_taken : "Il nome non cambia: c'\xC3\xA8 gi\xC3\xA0, o qualcuno lo sta usando";
    }
    if (os::path_kind(to) != os::PathKind::None) return k_taken;
    switch (what) {
    case DiskWork::NewFile: return os::file_write(to, "", 0) ? nullptr : "Il file non si crea";
    default: return os::dir_create(to) ? nullptr : "La cartella non si crea";
    }
}

} // namespace orbit
