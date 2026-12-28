#include "site_address.h"

namespace orbit {

namespace {
char low(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
bool begins(Str s, Str with) {
    if (s.len < with.len) return false;
    for (usize i = 0; i < with.len; ++i)
        if (low(s.ptr[i]) != with.ptr[i]) return false;
    return true;
}
usize after_scheme(Str s) { return begins(s, "http://") ? 7 : begins(s, "https://") ? 8 : 0; }
} // namespace

bool site_is(Str address) { return after_scheme(address) != 0; }

Str site_origin(Str address) {
    const usize from = after_scheme(address);
    usize end = from;
    while (from && end < address.len && address.ptr[end] != '/' && address.ptr[end] != '?' && address.ptr[end] != '#') ++end;
    return Str(address.ptr, end);
}

Str site_name(Str address) {
    const Str origin = site_origin(address);
    const usize from = after_scheme(address);
    return Str(origin.ptr + from, origin.len - from);
}

bool site_here(Str address, char* out, usize capacity) {
    const usize from = after_scheme(address);
    const Str name = site_name(address);
    if (!from || !name.len || address.len + 16 >= capacity) return false;
    for (usize i = 0; i < address.len; ++i)
        if (static_cast<u8>(address.ptr[i]) <= ' ' || address.ptr[i] == '\\') return false;
    usize host = 0; // how long it is; the rest is the port
    if (name.ptr[0] == '[') {
        while (host < name.len && name.ptr[host] != ']') ++host;
        if (host == name.len) return false;
        ++host;
    } else {
        while (host < name.len && name.ptr[host] != ':') ++host;
    }
    if (host < name.len && (name.ptr[host] != ':' || name.len - host > 6 || name.len - host < 2)) return false;
    for (usize i = host + 1; i < name.len; ++i)
        if (name.ptr[i] < '0' || name.ptr[i] > '9') return false; // (also "localhost:80@somewhere.else")
    const Str its(name.ptr, host);
    const bool everywhere = str_eq(its, "0.0.0.0") || str_eq(its, "[::]"); // a server listens there, and nobody goes there
    bool here = everywhere || str_eq(its, "[::1]") || (its.len == 9 && begins(its, "localhost")) || (its.len > 10 && begins(Str(its.ptr + its.len - 10, 10), ".localhost"));
    if (!here && begins(its, "127.")) {
        u32 dots = 0;
        here = true;
        for (usize i = 0; i < its.len; ++i) {
            dots += its.ptr[i] == '.';
            here = here && (its.ptr[i] == '.' || (its.ptr[i] >= '0' && its.ptr[i] <= '9'));
        }
        here = here && dots == 3;
    }
    if (!here) return false;
    const Str rest(address.ptr + from + host, address.len - from - host);
    format(out, capacity, "%s%s%s%s", Str(address.ptr, from), everywhere ? Str("localhost") : its, rest, address.len == from + name.len ? "/" : "");
    return true;
}

} // namespace orbit
