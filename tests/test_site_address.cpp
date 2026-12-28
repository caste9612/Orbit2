#include "site_address.h"
#include "test.h"

using namespace celere;
using namespace orbit;

namespace {
const char* here(const char* address) {
    static char out[200];
    return site_here(address, out, sizeof(out)) ? out : "";
}
} // namespace

TEST(sites_of_this_computer) {
    CHECK(str_eq(here("http://localhost:4200"), "http://localhost:4200/") && str_eq(here("http://localhost:4200/temi?x=1#a"), "http://localhost:4200/temi?x=1#a"));
    CHECK(str_eq(here("https://LocalHost:5001/"), "https://LocalHost:5001/") && str_eq(here("http://127.0.0.1:8000/a"), "http://127.0.0.1:8000/a"));
    CHECK(str_eq(here("http://0.0.0.0:8000/"), "http://localhost:8000/") && str_eq(here("http://[::]:8000/"), "http://localhost:8000/") && str_eq(here("http://[::1]:80"), "http://[::1]:80/"));
    CHECK(str_eq(here("http://app.localhost:3000/x"), "http://app.localhost:3000/x"));
}

TEST(sites_that_are_elsewhere) {
    CHECK(!*here("https://example.com/") && !*here("http://localhost.example.com/") && !*here("http://127.0.0.1.example.com/") && !*here("http://192.168.1.5:5173/"));
    CHECK(!*here("http://localhost@example.com/") && !*here("http://localhost:80@example.com/") && !*here("http://localhost\\@example.com/") && !*here("http://localhost:4200x/"));
    CHECK(!*here("file:///C:/a.html") && !*here("localhost:4200") && !*here("http://") && !*here("") && !*here("http://[::1") && !*here("http://localhost:/"));
    CHECK(!site_is("docs/temi.html") && !site_is("https:/x") && site_is("https://example.com"));
}

TEST(sites_have_a_name) {
    CHECK(str_eq(site_name("http://localhost:4200/temi/uno"), "localhost:4200") && str_eq(site_name("https://example.com?a=/b"), "example.com"));
    CHECK(str_eq(site_origin("http://localhost:4200/temi"), "http://localhost:4200") && str_eq(site_origin("http://localhost:4200"), "http://localhost:4200"));
}
