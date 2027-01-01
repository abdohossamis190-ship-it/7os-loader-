#pragma once
#include <stdio.h>
#include <string.h>

#define CHOICES_NAME "vimodloader+choices.dat"

struct Choices { int logo, notices; };

static inline int choices_text(char out[32], struct Choices c) { return snprintf(out, 32, "logo %d\nnotices %d\n", !!c.logo, !!c.notices); }
static inline struct Choices choices_read(const char* path) {
    const struct Choices usual = {1, 1};
    char got[32] = "", want[32];
    FILE* const f = fopen(path, "rb");
    if (!f) return usual;
    const size_t n = fread(got, 1, sizeof got, f);
    fclose(f);
    for (int i = 0; i < 4; i++) {
        const struct Choices c = {i & 1, i >> 1};
        if ((size_t)choices_text(want, c) == n && !memcmp(got, want, n)) return c;
    }
    return usual;
}
static inline int choices_save(const char* path, struct Choices c) {
    char aside[512], text[32];
    const int n = choices_text(text, c);
    if ((size_t)snprintf(aside, sizeof aside, "%s.new", path) >= sizeof aside) return -1;
    FILE* const f = fopen(aside, "wb");
    if (!f) return -1;
    const int bad = fwrite(text, 1, (size_t)n, f) != (size_t)n;
    if (!(fclose(f) || bad) && !rename(aside, path)) return 0;
    remove(aside);
    return -1;
}
