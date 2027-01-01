#include "rules.h"

#include <stdio.h>

__attribute__((format(printf, 1, 2))) static inline int quiet(const char* format, ...) { (void)format; return 0; }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wundefined-internal"
#ifndef __PROSPERO__
#include "../tests/fake/nogame.h"
#endif
#include "../say.h"
#ifndef MODS_HOME
#define MODS_HOME "/data/7osloader/mods"
#endif
#define printf quiet
#ifndef SAVES_DIR
#define SAVES_DIR ""
#endif
#include "../modfolder.h"
#include "../modneeds.h"
#undef printf
#pragma clang diagnostic pop

enum { PE_MACHINE = 4, PE_X64 = 0x8664, PE_AT = 0x3c };

void rules_look(const char* folder, void* who, RulesFile told) {
    struct ModSet s = {0};
    mods_add(&s, folder, 0, 0);
    for (int i = 0; i < s.count; i++) {
        const char* const name = s.list[i].name;
        told(who, s.list[i].path, is_mod_file(name) ? RULES_CODE : need_machine(name) >= 0 ? RULES_SCRIPT : 0);
    }
    mods_free(&s);
}
void rules_needs(const char* const* folders, int count, void* who, RulesNeed told) {
    struct ModSet s = {0};
    for (int i = 0; i < count; i++) mods_add(&s, folders[i], 0, 0);
    mods_needs(&s, who, told);
    mods_free(&s);
}
int rules_is_root(const char* name) { return is_root_name(name); }
int rules_is_code(const char* name) { return is_dll_name(name); }
int rules_is_model(const char* name) { return is_pack_part(name) || name_ends(name, ".pft"); }
int rules_is_useless(const char* name) { return is_useless(name) || is_picture(name); }
int rules_ends(const char* name, const char* end) { return name_ends(name, end); }

int rules_runs_here(const char* path) {
    uint8_t head[4096];
    struct stat st;
    const int fd = open(path, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return 0;
    int bad = fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 0;
    size_t got = 0;
    while (!bad && got < sizeof head) {
        const ssize_t n = read(fd, head + got, sizeof head - got);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) bad = 1;
        else if (!n) break;
        else got += (size_t)n;
    }
    close(fd);
    uint32_t at = 0;
    uint16_t machine = 0;
    if (bad || !got || !dll_size(head, got, (uint64_t)st.st_size)) return 0;
    memcpy(&at, head + PE_AT, sizeof at);
    if ((uint64_t)at + PE_MACHINE + sizeof machine > got) return 0;
    memcpy(&machine, head + at + PE_MACHINE, sizeof machine);
    return machine == PE_X64;
}
