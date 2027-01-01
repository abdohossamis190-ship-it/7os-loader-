#pragma once
/*
 * Adapted from VIModLoader beta-0.36.2 modanchor.h.
 * Copyright (C) 2026 flashierpeak. GPL-3.0.
 * Adaptations for 7OS Loader: use 7OS file filters and bounded scan rules.
 */
#include <ctype.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define ANCHOR_PATH 512
enum AnchorIs { ANCHOR_NONE, ANCHOR_GAME, ANCHOR_LOOSE, ANCHOR_MANY };
struct Anchor { enum AnchorIs is; char folder[ANCHOR_PATH]; };
typedef const char* (*AnchorName)(const void* who, int i);

static size_t folder_letters(const char* path, size_t n) {
    while (n && path[n - 1] != '/') n--;
    return n ? n - 1 : 0;
}
static int last_is(const char* path, size_t n, const char* name) {
    const size_t from = n ? folder_letters(path, n) + (memchr(path, '/', n) != 0) : 0, len = strlen(name);
    return n - from == len && !strncasecmp(path + from, name, len);
}
static int same_plain(const char* a, size_t n, const char* b, size_t m) {
    size_t i = 0, k = 0;
    int any = 0;
    for (;; i++, k++, any = 1) {
        while (i < n && !isalnum((unsigned char)a[i])) i++;
        while (k < m && !isalnum((unsigned char)b[k])) k++;
        if (i == n || k == m) return any && i == n && k == m;
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[k])) return 0;
    }
}
static int is_data_of(const char* folder, size_t n, const char* code) {
    const char* const dot = strrchr(code, '.');
    const size_t home = folder_letters(code, strlen(code)), start = home ? home + 1 : 0;
    if (n <= start || (home && (strncmp(folder, code, home) || folder[home] != '/'))) return 0;
    const char* const to = memchr(folder + start, '/', n - start);
    return same_plain(folder + start, to ? (size_t)(to - folder) - start : n - start, code + start, (size_t)(dot - code) - start);
}

static enum AnchorIs anchor_of_code(const char* name, size_t* n) {
    *n = folder_letters(name, strlen(name));
    if (!last_is(name, *n, "mods") && !last_is(name, *n, "asi") && !last_is(name, *n, "plugins")) return ANCHOR_LOOSE;
    return *n = folder_letters(name, *n), ANCHOR_GAME;
}
static int anchor_of_script(const char* name, size_t* n) {
    *n = folder_letters(name, strlen(name));
    if (!strcasecmp(name + *n + (*n != 0), "main.lua")) *n = folder_letters(name, *n);
    else if (!name_ends(name, ".luau")) return 0;
    if (!last_is(name, *n, "scripts")) return 0;
    return *n = folder_letters(name, *n), 1;
}
static size_t anchor_package(const char* name, size_t n, int* is) {
    const size_t up = folder_letters(name, n);
    if (!(*is = n && last_is(name, up, "packages"))) return n;
    return folder_letters(name, up);
}

struct AnchorBest { const char* at; size_t n; int depth, many; };
static void anchor_take(struct AnchorBest* b, const char* name, size_t n) {
    int depth = n != 0;
    for (size_t i = 0; i < n; i++) depth += name[i] == '/';
    if (b->at && depth > b->depth) return;
    if (b->at && depth == b->depth) { b->many |= n != b->n || strncasecmp(b->at, name, n); return; }
    *b = (struct AnchorBest){name, n, depth, 0};
}
static struct Anchor anchor_find(const void* who, int count, AnchorName name_of) {
    enum { GAME, LOOSE, SCRIPTS, KINDS };
    struct AnchorBest best[KINDS] = {{0}};
    struct Anchor out = {ANCHOR_NONE, ""};
    const char** const code = malloc(sizeof *code * (size_t)(count + 1));
    int codes = 0;
    if (!code) return out;
    for (int i = 0; i < count; i++) {
        const char* const name = name_of(who, i);
        if (name && !is_useless(name) && is_dll_name(name)) code[codes++] = name;
    }
    for (int i = 0; i < count; i++) {
        const char* const name = name_of(who, i);
        size_t n = 0;
        int package = 0, theirs = 0;
        if (!name || is_junk_name(name)) continue;
        const int is_code = is_dll_name(name);
        enum AnchorIs is = is_code ? anchor_of_code(name, &n) : ANCHOR_NONE;
        if (!is_code && !anchor_of_script(name, &n)) continue;
        if (is_code && is == ANCHOR_LOOSE && n >= ANCHOR_PATH) continue;
        if (is != ANCHOR_LOOSE) n = anchor_package(name, n, &package);
        if (n >= ANCHOR_PATH) continue;
        const size_t whole = folder_letters(name, strlen(name));
        for (int k = 0; k < codes && !theirs; k++) theirs = code[k] != name && is_data_of(name, whole, code[k]);
        if (!theirs) anchor_take(&best[is_code ? is == ANCHOR_GAME ? GAME : LOOSE : package ? GAME : SCRIPTS], name, n);
    }
    free(code);
    for (int k = 0; k < KINDS; k++) {
        if (!best[k].at) continue;
        out.is = best[k].many ? ANCHOR_MANY : k == LOOSE ? ANCHOR_LOOSE : ANCHOR_GAME;
        memcpy(out.folder, best[k].at, best[k].n), out.folder[best[k].n] = 0;
        break;
    }
    return out;
}

static int anchor_place(const struct Anchor* a, const char* name, char* out, size_t room) {
    const size_t n = strlen(a->folder);
    if (n && (strncmp(name, a->folder, n) || name[n] != '/')) return 0;
    const char* const rest = name + n + (n != 0);
    const int asi = a->is == ANCHOR_GAME && !strncasecmp(rest, "asi/", 4), mods = asi || (a->is == ANCHOR_GAME && !strncasecmp(rest, "mods/", 5));
    const int len = snprintf(out, room, "%s%s", a->is == ANCHOR_LOOSE || mods ? "mods/" : "", mods ? rest + (asi ? 4 : 5) : rest);
    return len >= 0 && (size_t)len < room;
}
