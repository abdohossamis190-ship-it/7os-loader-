#pragma once

#define FIT_PAGE 0x4000u
static uint64_t fit_apart(const struct ModFile* f) { return ((uint64_t)f->room + FIT_PAGE - 1) & ~(uint64_t)(FIT_PAGE - 1); }
static uint64_t fit_used(const struct ModSet* s, int where) {
    uint64_t used = 0;
    for (int i = 0; i < s->count; i++) if (s->list[i].room && s->list[i].where == where) used += where == MOD_KEEP ? s->list[i].room : fit_apart(&s->list[i]);
    return used;
}

struct FitAsked { struct ModSet* s; const struct ModFile* by; };
static void fit_import(void* who, const char* path, const char* dll) {
    const struct FitAsked* const a = who;
    (void)path;
    for (int i = 0; i < a->s->count; i++) {
        struct ModFile* const f = &a->s->list[i];
        if (f->room && f != a->by && !strcasecmp(strrchr(f->name, '/') + 1, dll)) f->needed = 1;
    }
}
static void fit_needed(struct ModSet* s) {
    int asked[NEED_MACHINES] = {0};
    for (int i = 0; i < s->count; i++) {
        const int k = need_machine(s->list[i].name);
        if (k >= 0) asked[k] = 1;
    }
    for (int i = 0; i < s->count; i++) {
        struct ModFile* const f = &s->list[i];
        if (!f->room) continue;
        struct FitAsked who = {s, f};
        imports_of_dll(f->path, &who, fit_import);
        for (int k = 0; k < NEED_MACHINES; k++) if (asked[k] && file_says(f->path, kLuaInside) && file_says(f->path, kMachines[k].says)) f->needed = 1;
    }
}
static int fit_order(const void* a, const void* b) {
    const struct ModFile *x = *(struct ModFile* const*)a, *y = *(struct ModFile* const*)b;
    if (x->needed != y->needed) return y->needed - x->needed;
    return x->room != y->room ? (x->room < y->room ? -1 : 1) : vp_disk_compare(x->name, y->name);
}

static const char* fit_name(const struct ModFile* f) { return strrchr(f->name, '/') + 1; }
static unsigned fit_mb(uint64_t n) { return (unsigned)((n + (1u << 20) - 1) >> 20); }
static const struct ModFile* fit_rival(const struct ModSet* s, const struct ModFile* out) {
    const struct ModFile* best = 0;
    const uint64_t block = fit_used(s, MOD_KEEP), apart = fit_used(s, MOD_BIG_DLL);
    for (int i = 0; i < s->count; i++) {
        const struct ModFile* const f = &s->list[i];
        if (!f->room || f->needed || (f->where != MOD_KEEP && f->where != MOD_BIG_DLL)) continue;
        const int frees = f->where == MOD_KEEP ? out->room <= VP_DLL_APART && block - f->room + out->room <= s->room_block : apart - fit_apart(f) + fit_apart(out) <= s->room_apart;
        if (frees && (!best || fit_order(&f, &best) < 0)) best = f;
    }
    return best;
}
static void fit_tell(struct ModSet* s, const struct ModFile* f) {
    const struct ModFile* const rival = fit_rival(s, f);
    const size_t used = strlen(s->left_text);
    char line[200];
    if (fit_apart(f) > s->room_apart) snprintf(line, sizeof line, "%.60s is too big for the PS5: %u MB, and only %u fit.", fit_name(f), fit_mb(f->room), fit_mb(s->room_apart));
    else if (rival) snprintf(line, sizeof line, "%.60s (%u MB) was not loaded. To use it, turn off %.60s.", fit_name(f), fit_mb(f->room), fit_name(rival));
    else snprintf(line, sizeof line, "%.60s (%u MB) was not loaded. To use it, turn off your other big mods.", fit_name(f), fit_mb(f->room));
    printf("mods: no caben todos: %s\n", line);
    if (used + strlen(line) + 2 < sizeof s->left_text) snprintf(s->left_text + used, sizeof s->left_text - used, "%s%s", used ? "\n" : "", line);
}

static void mods_fit(struct ModSet* s) {
    if (fit_used(s, MOD_KEEP) <= s->room_block && fit_used(s, MOD_BIG_DLL) <= s->room_apart) return;
    struct ModFile** const line = malloc(sizeof *line * (size_t)(s->count + 1));
    uint64_t block = 0, apart = 0;
    int n = 0;
    if (!line) return;
    fit_needed(s);
    for (int i = 0; i < s->count; i++) if (s->list[i].room) line[n++] = &s->list[i];
    qsort(line, (size_t)n, sizeof *line, fit_order);
    for (int i = 0; i < n; i++) {
        struct ModFile* const f = line[i];
        if (f->where == MOD_KEEP && block + f->room <= s->room_block) { block += f->room; continue; }
        if (apart + fit_apart(f) <= s->room_apart) { apart += fit_apart(f), f->where = MOD_BIG_DLL; continue; }
        f->where = MOD_OUT, s->left++;
    }
    for (int i = 0; i < n; i++) if (line[i]->where == MOD_OUT) fit_tell(s, line[i]);
    free(line);
}
