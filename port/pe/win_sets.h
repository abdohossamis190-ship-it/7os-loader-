// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <string.h>
#include <strings.h>

namespace vp {
namespace pe {
inline const char* home_of_set(const char* name) {
    static const struct { const char *set, *home; } kSets[] = {{"crt-", "ucrtbase"}, {"core-com-", "ole32"}, {"core-winrt-", "combase"}, {"core-", "kernelbase"}, {"security-", "advapi32"},
        {"rtcore-ntuser-", "user32"}, {"ntuser-", "user32"}, {"gdi-", "gdi32"}, {"shell-", "shell32"}, {"mm-", "winmm"}};
    constexpr size_t kBefore = 11;
    if (strncasecmp(name, "api-ms-win-", kBefore) && strncasecmp(name, "ext-ms-win-", kBefore)) return name;
    for (const auto& s : kSets)
        if (!strncasecmp(name + kBefore, s.set, strlen(s.set))) return s.home;
    return name;
}
}
}
