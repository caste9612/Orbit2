#include "disk.h"

namespace orbit {
namespace {

bool is_there(Str path) { // written just so: asked for by its name, the disk also gives one with other capitals
    Scratch scratch;
    char folder[1200];
    format(folder, sizeof(folder), "%s", path_folder(path));
    const os::DirList list = os::dir_list(folder, scratch.arena);
    for (u32 i = 0; i < list.count; ++i)
        if (str_eq(list.entries[i].name, path_name(path))) return true;
    return false;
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
    const bool only_letters = what == DiskWork::Rename && str_same(from, to); // "Tema" for "tema": it is there, and it is that one
    if (only_letters ? is_there(to) : os::path_kind(to) != os::PathKind::None) return "C'\xC3\xA8 gi\xC3\xA0 qualcosa con quel nome";
    switch (what) {
    case DiskWork::NewFile: return os::file_write(to, "", 0) ? nullptr : "Il file non si crea";
    case DiskWork::NewFolder: return os::dir_create(to) ? nullptr : "La cartella non si crea";
    default: return os::file_rename(from, to) ? nullptr : "Il nome non cambia: qualcuno lo sta usando";
    }
}

} // namespace orbit
