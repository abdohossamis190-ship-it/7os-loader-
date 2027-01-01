// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "head.h"

#ifndef CULPRIT_PATH
#define CULPRIT_PATH "/data/viceport/sin-culpable"
#endif
#define CULPRIT_LIVES_MS 10000
#define CULPRIT_EARLY_MS 90000
#define CULPRIT_REST 2

enum CulpritIs { CULPRIT_NOBODY, CULPRIT_OFF, CULPRIT_NAMED, CULPRIT_UNKNOWN, CULPRIT_RESTS };

static struct {
    uint64_t at, began, noted, frames;
    char file[96], note[160];
} g_culprit;

static void culprit_begin(uint64_t now) { memset(&g_culprit, 0, sizeof g_culprit), g_culprit.began = now; }

static uint64_t culprit_frames(int pid, uint64_t head) {
    uint64_t n = 0;
    return mem_read(pid, head + offsetof(struct VpHead, dbg) + 8, &n, 8) ? 0 : n;
}
static void culprit_look(int pid, uint64_t head, uint64_t now) {
    uint32_t said[2];
    if (!head || (!g_culprit.at && (mem_read(pid, head + offsetof(struct VpHead, guard), &g_culprit.at, 8) || !g_culprit.at))) return;
    if (g_culprit.noted) {
        if (now - g_culprit.noted < CULPRIT_LIVES_MS || culprit_frames(pid, head) <= g_culprit.frames + 1) return;
        const uint32_t none = VP_CRASH_NONE;
        printf("cierre: el juego sigue despues del fallo de %s, no cuenta\n", g_culprit.file[0] ? g_culprit.file : "nadie en concreto");
        g_culprit.noted = 0;
        mem_write(pid, g_culprit.at + offsetof(struct VpGuard, crash), &none, sizeof none);
        return;
    }
    if (mem_read(pid, g_culprit.at + offsetof(struct VpGuard, crash), said, sizeof said) || said[0] != VP_CRASH_NOTED) return;
    g_culprit.file[0] = g_culprit.note[0] = 0;
    if (mem_read(pid, g_culprit.at + offsetof(struct VpGuard, note), g_culprit.note, sizeof g_culprit.note)) g_culprit.note[0] = 0;
    if (said[1] && said[1] <= VP_MODS &&
        mem_read(pid, g_culprit.at + offsetof(struct VpGuard, mod) + (said[1] - 1) * sizeof(struct VpMod), g_culprit.file, sizeof g_culprit.file)) g_culprit.file[0] = 0;
    g_culprit.file[sizeof g_culprit.file - 1] = g_culprit.note[sizeof g_culprit.note - 1] = 0;
    g_culprit.frames = culprit_frames(pid, head), g_culprit.noted = now ? now : 1;
    const uint32_t taken = VP_CRASH_TAKEN;
    mem_write(pid, g_culprit.at + offsetof(struct VpGuard, crash), &taken, sizeof taken);
}

static int culprit_count(void) {
    int n = 0;
    FILE* const f = fopen(CULPRIT_PATH, "r");
    if (f) { if (fscanf(f, "%d", &n) != 1 || n < 0) n = 0; fclose(f); }
    return n;
}
static void culprit_write(int n) {
    if (!n) { unlink(CULPRIT_PATH); return; }
    FILE* const f = fopen(CULPRIT_PATH, "w");
    if (!f) return;
    fprintf(f, "%d\n", n), fflush(f), fsync(fileno(f)), fclose(f);
}

static int culprit_same(const char* a, size_t n, const char* b) {
    for (; n && *b; n--, a++, b++)
        if ((*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) != (*b >= 'A' && *b <= 'Z' ? *b + 32 : *b)) return 0;
    return !n && !*b;
}
static int culprit_find(const char* list, const char* file, char state[8], char key[256], char name[128]) {
    const char* const slash = strrchr(file, '/');
    const char* const mine = slash ? slash + 1 : file;
    char line[4096];
    int found = 0;
    FILE* const f = fopen(list, "r");
    if (!f) return 0;
    while (!found && fgets(line, sizeof line, f)) {
        char* part[6] = {line};
        int n = 1;
        line[strcspn(line, "\r\n")] = 0;
        for (char* p = line; n < 6 && (p = strchr(p, '\t')); n++) *p++ = 0, part[n] = p;
        if (n < 6 || !strcmp(part[0], "off")) continue;
        for (const char* m = part[5]; *m && !found; m += strcspn(m, ","), m += *m == ',') found = culprit_same(m, strcspn(m, ","), mine);
        if (!found) continue;
        if (strlen(part[0]) > 7 || strlen(part[1]) > 255) { found = 0; continue; }
        strcpy(state, part[0]), strcpy(key, part[1]), snprintf(name, 128, "%s", part[2]);
    }
    fclose(f);
    return found;
}
static int culprit_wish(const char* wishes, const char* key) {
    FILE* const f = fopen(wishes, "a+");
    if (!f) return 0;
    const int glued = !fseek(f, -1, SEEK_END) && fgetc(f) != '\n';
    fseek(f, 0, SEEK_END);
    const int put = fprintf(f, "%soff\t%s\n", glued ? "\n" : "", key) > 0, kept = !fflush(f) && !fsync(fileno(f));
    return !fclose(f) && put && kept;
}

static enum CulpritIs culprit_gone(const char* list, const char* wishes) {
    char state[8], key[256], name[128];
    const uint64_t noted = g_culprit.noted, lived = noted - g_culprit.began;
    g_culprit.noted = g_culprit.at = 0;
    if (!noted) return CULPRIT_NOBODY;
    printf("cierre: %s, %s\n", g_culprit.file[0] ? g_culprit.file : "sin saber que mod", g_culprit.note);
    if (g_culprit.file[0]) {
        culprit_write(0);
        const int known = culprit_find(list, g_culprit.file, state, key, name);
        const char* const slash = strrchr(g_culprit.file, '/');
        if (known && !strcmp(state, "on") && culprit_wish(wishes, key)) {
            notice("VIModLoader: the game closed while running %s, so that mod is now off.\nYou can turn it on again in VIModLoader or in the pause menu.", name);
            return CULPRIT_OFF;
        }
        notice("VIModLoader: the game closed while running %s.\nIf it happens again, take that mod out.", known ? name : slash ? slash + 1 : g_culprit.file);
        return CULPRIT_NAMED;
    }
    if (lived >= CULPRIT_EARLY_MS) return CULPRIT_UNKNOWN;
    const int times = culprit_count() + 1;
    culprit_write(times);
    if (times < CULPRIT_REST) return CULPRIT_UNKNOWN;
    notice("VIModLoader: the game closed %d times while starting, and it is not clear which mod did it.\nNext time it will open without mods, once.", times);
    return CULPRIT_RESTS;
}
static int culprit_rests(void) {
    if (culprit_count() < CULPRIT_REST) return 0;
    culprit_write(0);
    printf("cierre: este juego se abre sin mods\n");
    notice("VIModLoader: this time the game opens without mods.\nTurn off the last mod you added, then open the game again.");
    return 1;
}
