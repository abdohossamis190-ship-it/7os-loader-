#pragma once
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

#ifndef STARTS_PATH
#define STARTS_PATH "/data/viceport/arranques"
#endif
#define STARTS_GOOD_MS 90000
#define STARTS_TELL 2

static int g_starts_before = -1;
static uint64_t g_starts_from;
static uint64_t g_starts_counted;

static void starts_write(int n) {
    FILE* const f = fopen(STARTS_PATH, "w");
    if (!f) return;
    fprintf(f, "%d\n", n), fflush(f), fsync(fileno(f)), fclose(f);
}
static void starts_begin(uint64_t born) {
    if (g_starts_counted == born) return;
    g_starts_counted = born, g_starts_from = 0;
    int n = 0;
    FILE* const f = fopen(STARTS_PATH, "r");
    if (f) { if (fscanf(f, "%d", &n) != 1 || n < 0) n = 0; fclose(f); }
    g_starts_before = n;
    if (n < STARTS_TELL) return;
    printf("las ultimas %d veces el juego no llego a durar\n", n);
    notice("VIModLoader: the game closed early the last %d times.\nClose it, open VIModLoader and turn off or reset your mods.", n);
}
static void starts_mods(uint64_t now) {
    if (g_starts_before < 0 || g_starts_from) return;
    g_starts_from = now ? now : 1;
    starts_write(g_starts_before + 1);
}
static void starts_look(uint64_t now) {
    if (!g_starts_from || now - g_starts_from < STARTS_GOOD_MS) return;
    g_starts_from = 0, g_starts_before = -1;
    starts_write(0);
}
