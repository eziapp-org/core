#include "policy.hpp"
#include <iostream>
#include <limits>

#define CHECK(expr)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(expr))                                                                                                   \
        {                                                                                                              \
            std::cerr << #expr << " failed at " << __LINE__;                                                           \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (false)
int main()
{
    using namespace ezi;
    CHECK(ValidInstance(L"{1234ABCD-1234-1234-1234-123456789ABC}"));
    CHECK(!ValidInstance(L"--------------------------------------"));
    CHECK(!ValidInstance(L".."));
    CHECK(ValidPackage("com.example.notes-2"));
    for (auto s : {"", "example", "org..example", "org.a-", "a.b.", "com.123", "com.APP", "../bad"})
        CHECK(!ValidPackage(s));
    CHECK(ValidDevOrigin("http://127.0.0.1:5173/"));
    CHECK(ValidDevOrigin("http://localhost:65535/"));
    for (auto s : {"https://site/", "http://localhost:/", "http://localhost:65536/", "http://localhost:5173/path/",
                   "http://localhost:0/"})
        CHECK(!ValidDevOrigin(s));
    CHECK(IsLocalEntry("index.html"));
    CHECK(!IsLocalEntry("//example.org"));
    CHECK(!IsLocalEntry("https://example.org"));
    CHECK(FitsResource(120, 110, 10));
    CHECK(!FitsResource(120, 110, 11));
    CHECK(!FitsResource(120, std::numeric_limits<uint64_t>::max(), 3));
    return 0;
}
