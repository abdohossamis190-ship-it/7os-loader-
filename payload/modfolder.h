#pragma once
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "diskfiles.h"
#include "modimages.h"
#include "modloose.h"
#include "saves.h"

#ifndef MODS_HOME
#define MODS_HOME "/data/7osloader/mods"
#endif

#define MOD_IMAGES 16384
#define MOD_NAME 96
#define MOD_BYTES (192u << 20)
#define MOD_DEPTH 8
#define DLL_PAGE 0x1000u

enum { MOD_KEEP, MOD_DISK, MOD_BIG_DLL, MOD_OUT };
struct ModFile { char *name, *path; uint64_t size, time; int order, where, asks, game; struct DiskView view; int loose, ours; struct stat source_was; };
struct ModSet {
    struct ModFile* list;
    int count, room_count;
    uint8_t* pack;
    size_t size, room;
    uint64_t dll_room;
    int mods, files, on_disk, skipped;
    int wants_images;
    int long_names;
    char names[256];
    struct ModPicture { char* name; char* path; int w, h; }* pictures;
    int picture_count;
    int loose;
};

static void mod_forget(struct ModFile* f) { free(f->name), free(f->path), view_free(&f->view); }
static void mods_free(struct ModSet* s) {
    for (int i = 0; i < s->count; i++) mod_forget(&s->list[i]);
    free(s->list), free(s->pack), free(s->pictures);
    *s = (struct ModSet){0};
}

static int name_ends(const char* s, const char* end) {
    const size_t n = strlen(s), m = strlen(end);
    return n >= m && !strcasecmp(s + n - m, end);
}
static int name_in(const char* s, const char* const* ends, size_t count) {
    for (size_t i = 0; i < count; i++) if (name_ends(s, ends[i])) return 1;
    return 0;
}
static int is_picture(const char* s) {
    static const char* const kEnds[] = {".png", ".jpg", ".jpeg"};
    return name_in(s, kEnds, 3);
}
static int is_pack_part(const char* s) {
    static const char* const kEnds[] = {".o6tail", ".o6meta", "opensix-lite.txt"};
    return name_in(s, kEnds, 3) || strstr(s, ".o6tail.part");
}
static int is_pc_tool(const char* path) {
    static const char* const kNames[] = {"ViceHook.dll", "vise_core.dll", "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll", "dinput8.dll", "winmm.dll", "version.dll"};
    const char* const slash = strrchr(path, '/');
    const char* const name = slash ? slash + 1 : path;
    for (size_t i = 0; i < sizeof kNames / sizeof kNames[0]; i++) if (!strcasecmp(name, kNames[i])) return 1;
    return 0;
}
static int is_useless(const char* s) {
    static const char* const kEnds[] = {".exe", ".zip", ".rar", ".7z", ".pdb", ".lib", ".log", ".md"};
    return name_in(s, kEnds, sizeof kEnds / sizeof kEnds[0]) || is_pack_part(s) || is_pc_tool(s);
}
static int is_dll_name(const char* name) { return (name_ends(name, ".asi") || name_ends(name, ".dll")) && !is_pc_tool(name); }
static const char* package_dll(const char* name) {
    const char* const id = !strncasecmp(name, "packages/", 9) ? strchr(name + 9, '/') : 0;
    return id && !strncasecmp(id, "/plugins/", 9) ? id + 9 : 0;
}
static int is_mod_file(const char* name) {
    const char* leaf = 0;
    if (!strncasecmp(name, "mods/", 5) || !strncasecmp(name, "plugins/", 8)) leaf = strrchr(name, '/') + 1;
    else leaf = package_dll(name);
    return leaf && is_dll_name(leaf);
}
static uint32_t dll_size(const uint8_t* d, size_t len, uint64_t file_size) {
    struct PeLayout layout;
    if (len > UINT32_MAX || pe_layout(d, (uint32_t)len, file_size, &layout) ||
        layout.image_size > UINT32_MAX - DLL_PAGE) return 0;
    return (layout.image_size + DLL_PAGE - 1) & ~(DLL_PAGE - 1);
}
static void mods_note(struct ModSet* s, const char* path, const char* name, const struct stat* st) {
    /* Only regular files are valid mod inputs. Never queue devices, FIFOs or sockets. */
    if (!st || !S_ISREG(st->st_mode) || st->st_size < 0) { s->skipped++; return; }
    if (s->count == s->room_count) {
        const int room = s->room_count * 2 + 256;
        struct ModFile* const more = realloc(s->list, sizeof *more * (size_t)room);
        if (!more) { s->skipped++; return; }
        s->list = more, s->room_count = room;
    }
    struct ModFile* const f = &s->list[s->count];
    *f = (struct ModFile){
        .name = strdup(name), .path = strdup(path), .size = (uint64_t)st->st_size,
        .time = windows_time(st), .order = s->count, .where = MOD_KEEP, .source_was = *st
    };
    if ((!s->long_names && strlen(name) >= MOD_NAME) || strlen(name) >= MOD_NAME * 2 || !f->name || !f->path) { printf("mods: %s se queda fuera\n", name); s->skipped++, free(f->name), free(f->path); return; }
    s->count++;
}

static int is_folder(const char* path) { struct stat st; return !stat(path, &st) && S_ISDIR(st.st_mode); }
static int is_root_name(const char* s) { return !strcasecmp(s, "mods") || !strcasecmp(s, "plugins") || !strcasecmp(s, "scripts") || !strcasecmp(s, "packages"); }

static const char* root_as(const char* s) { return !strcasecmp(s, "asi") ? "mods" : s; }

static int mods_any(const char* folder) {
    char inner[1100];
    DIR* const d = opendir(folder);
    int any = 0;
    for (const struct dirent* e; d && !any && (e = readdir(d));) {
        if (e->d_name[0] == '.') continue;
        snprintf(inner, sizeof inner, "%s/%s", folder, e->d_name);
        any = strcasecmp(e->d_name, "mods") || mods_any(inner);
    }
    if (d) closedir(d);
    return any;
}

static int by_name(const void* a, const void* b) { return strcmp(*(char* const*)a, *(char* const*)b); }

static char** folder_names(const char* path, int* count) {
    DIR* const d = opendir(path);
    char** list = 0;
    int n = 0, room = 0, failed = !d;
    while (d && !failed) {
        errno = 0;
        struct dirent* const e = readdir(d);
        if (!e) { failed = errno != 0; break; }
        if (e->d_name[0] == '.') continue;
        if (n == room) {
            const int next = room * 2 + 32;
            char** const more = realloc(list, sizeof *more * (size_t)next);
            if (!more) { failed = 1; break; }
            list = more, room = next;
        }
        if (!(list[n] = strdup(e->d_name))) { failed = 1; break; }
        n++;
    }
    if (d) closedir(d);
    if (failed) {
        for (int i = 0; i < n; i++) free(list[i]);
        free(list);
        *count = -1;
        return 0;
    }
    if (n) qsort(list, (size_t)n, sizeof *list, by_name);
    *count = n;
    return list;
}
static void mods_walk(struct ModSet* s, const char* path, const char* as, int depth) {
    int n = 0;
    char** const names = folder_names(path, &n);
    if (n < 0) { s->skipped++; return; }
    for (int i = 0; i < n; i++) {
        char full[512], name[MOD_NAME * 2], below[MOD_NAME * 2 + 1];
        struct stat st;
        const int path_len = snprintf(full, sizeof full, "%s/%s", path, names[i]);
        const int name_len = snprintf(name, sizeof name, "%s%s", as, *as ? names[i] : root_as(names[i]));
        const int long_path = path_len < 0 || path_len >= (int)sizeof full;
        const int long_name = name_len < 0 || name_len >= (int)sizeof name;
        if (long_path || long_name || lstat(full, &st) || S_ISLNK(st.st_mode)) { s->skipped++; continue; }
        if (S_ISDIR(st.st_mode)) {
            if (depth < MOD_DEPTH) {
                const int below_len = snprintf(below, sizeof below, "%s/", name);
                if (below_len < 0 || below_len >= (int)sizeof below) s->skipped++;
                else mods_walk(s, full, below, depth + 1);
            } else {
                /* Report depth-limited folders instead of silently pretending they were scanned. */
                s->skipped++;
            }
        } else if (S_ISREG(st.st_mode) && !is_useless(name)) mods_note(s, full, name, &st);
        else if (is_pc_tool(name)) printf("mods: %s es del PC, aqui sobra: no se carga\n", name);
        else if (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode)) s->skipped++;
    }
    for (int i = 0; i < n; i++) free(names[i]);
    free(names);
}

static int is_script_of(const char* scripts, const char* name) {
    char inner[700];
    struct stat st;
    snprintf(inner, sizeof inner, "%s/%s/main.lua", scripts, name);
    return name_ends(name, ".luau") || !stat(inner, &st);
}

static int is_mod_folder(const char* path) {
    char inner[600];
    int found = 0;
    snprintf(inner, sizeof inner, "%s/mods", path);
    if (is_folder(inner)) return 1;
    snprintf(inner, sizeof inner, "%s/packages", path);
    if (is_folder(inner)) return 1;
    for (int k = 0; k < 3; k++) {
        static const char* const kFolders[] = {"plugins", "scripts", "asi"};
        int n = 0;
        snprintf(inner, sizeof inner, "%s/%s", path, kFolders[k]);
        char** const names = folder_names(inner, &n);
        for (int i = 0; i < n; i++) found |= k == 1 ? is_script_of(inner, names[i]) : is_dll_name(names[i]), free(names[i]);
        free(names);
    }
    return found;
}


// Folder anchoring: infer the game-relative root from a plugin or script and
// remap its neighbouring data files with it. Long provisional paths are kept
// only during this bounded scan; final paths still obey MOD_NAME.
struct FolderSeen { const struct ModSet* s; int from; size_t skip; };
static const char* seen_name(const void* who, int i) {
    const struct FolderSeen* const w = who;
    return w->s->list[w->from + i].name + w->skip;
}
static int is_data_of(const char* folder, size_t n, const char* code) {
    const char* const dot = strrchr(code, '.');
    if (!dot) return 0;
    const size_t home = folder_letters(code, strlen(code)), start = home ? home + 1 : 0;
    if (n <= start || (home && (strncmp(folder, code, home) || folder[home] != '/'))) return 0;
    const char* const to = memchr(folder + start, '/', n - start);
    return same_plain(folder + start, to ? (size_t)(to - folder) - start : n - start,
                      code + start, (size_t)(dot - code) - start);
}
static void mods_folder(struct ModSet* s, const char* path, const char* folder) {
    char as[MOD_NAME * 2 + 8], name[ANCHOR_PATH];
    const int before = s->count;
    int kept = before;
    const int as_len = snprintf(as, sizeof as, "mods/%s/", folder);
    if (as_len < 0 || as_len >= (int)sizeof as) { s->skipped++; return; }
    const int was_long = s->long_names;
    s->long_names = 1;
    mods_walk(s, path, as, 1);
    s->long_names = was_long;
    const struct FolderSeen seen = {s, before, strlen(as)};
    const struct Anchor a = anchor_find(&seen, s->count - before, seen_name);
    if (a.is == ANCHOR_MANY) {
        printf("mods: %s contains multiple possible mod roots; keeping original folder layout\n", folder);
    }
    if (a.is == ANCHOR_GAME || a.is == ANCHOR_LOOSE)
        printf("mods: %s anchored at %s/%s\n", folder, folder, a.folder);
    for (int i = before; i < s->count; i++) {
        struct ModFile f = s->list[i];
        char* better = (a.is == ANCHOR_GAME || a.is == ANCHOR_LOOSE) &&
            anchor_place(&a, f.name + seen.skip, name, sizeof name) ? strdup(name) : 0;
        if (better) { free(f.name); f.name = better; }
        if (strlen(f.name) < MOD_NAME) { s->list[kept++] = f; continue; }
        printf("mods: %s exceeds the final path limit and was skipped\n", f.name);
        s->skipped++;
        mod_forget(&f);
    }
    s->count = kept;
}

static void mods_add(struct ModSet* s, const char* folder, int prepared) {
    int n = 0;
    char** const names = folder_names(folder, &n);
    if (n < 0) { s->skipped++; return; }
    for (int i = 0; i < n; i++) {
        char path[512], name[MOD_NAME * 2];
        struct stat st;
        const int path_len = snprintf(path, sizeof path, "%s/%s", folder, names[i]);
        /* Only inspect entries physically contained in this mods root. Do not follow symlinks. */
        if (path_len < 0 || path_len >= (int)sizeof path ||
            lstat(path, &st) || S_ISLNK(st.st_mode)) { s->skipped++; continue; }
        if (S_ISDIR(st.st_mode) && !is_root_name(names[i]) && is_mod_folder(path)) { mods_walk(s, path, "", 1); continue; }
        if (S_ISDIR(st.st_mode) && !is_root_name(names[i])) { mods_folder(s, path, names[i]); continue; }
        if (S_ISDIR(st.st_mode)) {
            const char* const as = root_as(names[i]);
            const int name_len = snprintf(name, sizeof name, "%s%s/", is_root_name(as) ? "" : "mods/", as);
            if (name_len < 0 || name_len >= (int)sizeof name) s->skipped++;
            else mods_walk(s, path, name, 1);
        } else if (is_picture(names[i]) || is_useless(names[i])) {
            if (name_ends(names[i], ".zip") || name_ends(names[i], ".rar") || name_ends(names[i], ".7z")) printf("mods: %s hay que descomprimirlo\n", names[i]);
            if (is_pc_tool(names[i])) printf("mods: %s es del PC, aqui sobra: no se carga\n", names[i]);
        } else if (S_ISREG(st.st_mode) &&
                   (is_dll_name(names[i]) ||
                    (prepared && loose_prepared_model_file(names[i], path, (uint64_t)st.st_size)))) {
            /* Ordinary mods may expose only root-level DLL/ASI files. The
               converter's private output folder is different: validated
               RSC8 .pft resources must reach mods_loose() for game mounting. */
            if (prepared && loose_prepared_model_name(names[i]))
                snprintf(name, sizeof name, "%s", names[i]);
            else
                snprintf(name, sizeof name, "mods/%s", names[i]);
            mods_note(s, path, name, &st);
        } else {
            /* Ignore unrelated root files; put a mod's data/config files inside its own folder. */
            s->skipped++;
        }
    }
    for (int i = 0; i < n; i++) free(names[i]);
    free(names);
}

static int by_place(const void* a, const void* b) {
    const struct ModFile *x = a, *y = b;
    const int order = vp_disk_compare(x->name, y->name);
    return order ? order : x->order - y->order;
}
static int by_size(const void* a, const void* b) {
    const struct ModFile *x = *(struct ModFile* const*)a, *y = *(struct ModFile* const*)b;
    return x->size != y->size ? (x->size < y->size ? -1 : 1) : vp_disk_compare(x->name, y->name);
}

static const char* mod_file_base(const char* path) {
    const char* const slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static int mod_source_same(const struct stat* a, const struct stat* b) {
    /* Seconds-only timestamps can miss rapid USB edits. Compare sub-second mtime
       and ctime too, alongside identity and size, before accepting a read. */
    return a->st_dev == b->st_dev && a->st_ino == b->st_ino &&
        a->st_size == b->st_size &&
        a->st_mtim.tv_sec == b->st_mtim.tv_sec &&
        a->st_mtim.tv_nsec == b->st_mtim.tv_nsec &&
        a->st_ctim.tv_sec == b->st_ctim.tv_sec &&
        a->st_ctim.tv_nsec == b->st_ctim.tv_nsec;
}
static int mod_source_stat(int fd, const struct ModFile* f, struct stat* st) {
    return fstat(fd, st) || !S_ISREG(st->st_mode) || st->st_size < 0 ||
        (uint64_t)st->st_size != f->size || !mod_source_same(&f->source_was, st);
}

static void mods_dll(struct ModSet* s, struct ModFile* f) {
    static uint8_t head[PE_HEAD_MAX];
    struct stat before, after;
    const int fd = open(f->path, O_RDONLY | O_NOFOLLOW);
    const size_t want = f->size < sizeof head ? (size_t)f->size : sizeof head;
    size_t got = 0;
    int stable = fd >= 0 && !mod_source_stat(fd, f, &before);
    while (stable && got < want) {
        const ssize_t n = read(fd, head + got, want - got);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { stable = 0; break; }
        got += (size_t)n;
    }
    if (stable) stable = !mod_source_stat(fd, f, &after) && mod_source_same(&before, &after);
    if (fd >= 0) close(fd);
    const uint32_t room = stable && got == want ? dll_size(head, got, f->size) : 0;
    if (!room) { printf("mods: %s changed or is not a readable 64-bit PE mod\n", f->name); f->where = MOD_OUT, s->skipped++; return; }
    f->where = room > VP_DLL_APART ? MOD_BIG_DLL : MOD_KEEP;
    if (f->where == MOD_KEEP) s->dll_room += room;
    s->mods++;
    const size_t used = strlen(s->names);
    snprintf(s->names + used, sizeof s->names - used, "%s%s", used ? ", " : "", mod_file_base(f->name));
}
static void mods_choose(struct ModSet* s) {
    struct ModFile** const line = malloc(sizeof *line * (size_t)(s->count + 1));
    uint64_t bytes = 0;
    int n = 0, kept = 0;
    for (int i = 0; i < s->count; i++) {
        struct ModFile* const f = &s->list[i];
        if (is_mod_file(f->name)) mods_dll(s, f);
        else if (f->view.front || f->loose || is_picture(f->name) || f->size > VP_KEEP_FILE || !line) f->where = MOD_DISK;
        else line[n++] = f;
        if (is_mod_file(f->name) && f->where == MOD_KEEP) bytes += f->size, kept++;
    }
    if (n) qsort(line, (size_t)n, sizeof *line, by_size);
    for (int i = 0; i < n; i++) {
        if (kept == VP_KEEP_COUNT || bytes + line[i]->size > VP_KEEP_ALL) line[i]->where = MOD_DISK;
        else bytes += line[i]->size, kept++;
    }
    free(line);
}

static int holds(const uint8_t* at, size_t len, const char* text, size_t want) {
    const uint8_t* const end = at + len;
    while ((size_t)(end - at) >= want && (at = memchr(at, text[0], (size_t)(end - at) - want + 1))) {
        if (!memcmp(at, text, want)) return 1;
        at++;
    }
    return 0;
}
static int file_wants_images(const char* path) {
    static uint8_t part[1 << 16];
    static const char* const needles[] = {"createTexture", "vise.ui.draw_image"};
    static const size_t lengths[] = {13, 18};
    struct stat before, after;
    const int fd = open(path, O_RDONLY | O_NOFOLLOW);
    size_t have = 0;
    int found = 0, stable = fd >= 0 && !fstat(fd, &before) &&
        S_ISREG(before.st_mode) && before.st_size >= 0;
    while (stable && !found) {
        ssize_t r = read(fd, part + have, sizeof part - have);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) { stable = 0; break; }
        if (!r) break;
        have += (size_t)r;
        for (size_t i = 0; i < sizeof needles / sizeof needles[0] && !found; i++)
            found = holds(part, have, needles[i], lengths[i]);
        const size_t tail = have < 17 ? have : 17;
        memmove(part, part + have - tail, tail), have = tail;
    }
    if (stable) stable = !fstat(fd, &after) && mod_source_same(&before, &after);
    if (fd >= 0) close(fd);
    return stable && found;
}

static int mods_pack(struct ModSet* s, const struct ModFile* f) {
    const uint32_t letters = (uint32_t)strlen(f->name), head[2] = {letters | PACK_TIMED, (uint32_t)f->size};
    const size_t before = sizeof head + sizeof f->time + letters, more = before + f->size;
    if (s->size + more > MOD_BYTES) return -1;
    if (s->size + more > s->room) {
        const size_t room = (s->size + more) * 3 / 2;
        uint8_t* const p = realloc(s->pack, room);
        if (!p) return -1;
        s->pack = p, s->room = room;
    }
    uint8_t* const at = s->pack + s->size;
    struct stat first, last;
    const int fd = open(f->path, O_RDONLY | O_NOFOLLOW);
    int bad = fd < 0 || mod_source_stat(fd, f, &first);
    if (!bad) bad = read_at(fd, at + before, (size_t)f->size, 0);
    if (!bad) bad = mod_source_stat(fd, f, &last) || !mod_source_same(&first, &last);
    if (fd >= 0) close(fd);
    if (bad) return -1;
    memcpy(at, head, sizeof head), memcpy(at + sizeof head, &f->time, sizeof f->time), memcpy(at + sizeof head + sizeof f->time, f->name, letters);
    s->size += more, s->files++;
    return 0;
}

static void mods_index(struct ModSet* s) {
    uint32_t count = 0, letters = 0, row = 0, at = 0;
    for (int i = 0; i < s->count; i++)
        if (s->list[i].where == MOD_DISK || s->list[i].where == MOD_BIG_DLL) count++, letters += (uint32_t)strlen(s->list[i].name) + 1;
    disk_clear();
    if (!count) return;
    if (disk_room(count, letters)) { printf("mods: sin memoria para el indice de %u ficheros\n", count); s->skipped += (int)count; return; }
    char* const names = (char*)(disk_rows() + count);
    for (int i = 0; i < s->count; i++) {
        struct ModFile* const f = &s->list[i];
        if (f->where != MOD_DISK && f->where != MOD_BIG_DLL) continue;
        disk_rows()[row] = (struct VpDiskFile){.size = f->size, .time = f->time, .name = at, .flags = (f->where == MOD_BIG_DLL ? VP_DISK_DLL : 0) | (f->game ? VP_DISK_GAME : 0)};
        struct DiskSource* const from = &g_disk.from[row];
        from->path = strdup(f->path);
        if (!from->path) {
            /* Never leave a NULL path in the index: disk_read treats NULL as a
               packed-file source. Roll back the whole index on allocation failure. */
            printf("mods: sin memoria para la ruta de %s\n", f->name);
            disk_clear();
            s->skipped += (int)count;
            return;
        }
        from->view = f->view, from->source_was = f->source_was, f->view = (struct DiskView){0};
        row++;
        const size_t name_len = strlen(f->name) + 1;
        memcpy(names + at, f->name, name_len), at += (uint32_t)name_len;
    }
    s->on_disk = (int)count;
}

static int picture_wanted(const struct ModSet* s, const char* picture) {
    for (int i = 0; i < s->count; i++) {
        const struct ModFile* const m = &s->list[i];
        if (!is_mod_file(m->name) || m->where == MOD_OUT) continue;
        const size_t len = (size_t)(strrchr(m->name, '.') - m->name);
        if (!strncasecmp(picture, m->name, len) && picture[len] == '/') return m->asks;
    }
    return 1;
}

static int (*g_loose_refused)(const char* path);

static const char* modfolder_loose_base(const char* path) {
    const char* const slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static void mods_loose(struct ModSet* s) {
    struct ModFile* const found = malloc(sizeof *found * (size_t)(s->count + 1));
    int kept = 0, n = 0;
    for (int i = 0; i < s->count; i++) {
        struct ModFile* const f = &s->list[i];
        struct LooseHead h;
        if (!found || !loose_head(f->path, f->size, &h)) { s->list[kept++] = *f; continue; }
        struct ModFile game = *f, seen = *f;
        seen.loose = 1, seen.name = strdup(game.name), seen.path = strdup(game.path);
        if (seen.name && seen.path && !game.ours) s->list[kept++] = seen;
        else free(seen.name), free(seen.path), s->skipped += !game.ours;
        if (g_loose_refused && g_loose_refused(game.path)) { printf("mods: %s: no se puede usar en la PS5\n", game.path), s->skipped++, free(game.name), free(game.path); continue; }
        int same = 0;
        while (same < n && strcasecmp(modfolder_loose_base(found[same].path), modfolder_loose_base(game.path))) same++;
        const int bad = strncmp(game.path, LOOSE_ROOT, strlen(LOOSE_ROOT)) || strlen(game.path) >= VP_LOOSE_PATH || same == VP_LOOSE_MOST;
        if (bad) printf("mods: %s: el juego no lo puede leer de ahi\n", game.path), s->skipped++;
        struct ModFile* const out = bad ? &game : &found[same];
        if (bad || same < n) free(out->name), free(out->path);
        if (!bad) *out = game, n += same == n;
    }
    s->count = kept, s->loose = n;
    unlink(LOOSE_FILE);
    FILE* const list = n ? fopen(LOOSE_FILE, "wb") : 0;
    for (int i = 0; i < n; i++) {
        struct LooseHead h;
        if (list && loose_head(found[i].path, found[i].size, &h))
            fprintf(list, VP_LOOSE_LINE "\n", h.flags, h.system, h.graphics, (unsigned long long)found[i].size, (unsigned long long)found[i].time, found[i].path);
        free(found[i].name), free(found[i].path);
    }
    free(found);
#ifdef LOOSE_EXTRA
    FILE* const extra = list ? fopen(LOOSE_EXTRA, "rb") : 0;
    for (int c; extra && (c = fgetc(extra)) != EOF;) fputc(c, list);
    if (extra) fclose(extra), printf("mods: con las peticiones de " LOOSE_EXTRA "\n");
#endif
    struct stat st;
    if (list && !fclose(list) && !stat(LOOSE_FILE, &st)) mods_note(s, LOOSE_FILE, VP_LOOSE_LIST, &st);
}

static void mods_add_ours(struct ModSet* s, const char* folder) {
    const int before = s->count;
    mods_add(s, folder, 1);
    for (int i = before; i < s->count; i++) s->list[i].ours = 1;
}

static void mods_share(struct ModSet* s) {
    int kept = 0;
    mods_loose(s);
    if (s->count) qsort(s->list, (size_t)s->count, sizeof *s->list, by_place);
    for (int i = 0; i < s->count; i++) {
        if (i + 1 < s->count && !vp_disk_compare(s->list[i].name, s->list[i + 1].name)) mod_forget(&s->list[i]);
        else s->list[kept++] = s->list[i];
    }
    s->count = kept;
    mods_choose(s);
    for (int i = 0; i < s->count; i++) {
        struct ModFile* const f = &s->list[i];
        if (is_mod_file(f->name) && f->where != MOD_OUT) f->asks = file_wants_images(f->path), s->wants_images |= f->asks;
    }
    for (int i = 0; i < s->count; i++) {
        struct ModFile* const f = &s->list[i];
        if (f->where == MOD_KEEP && mods_pack(s, f)) { printf("mods: %s no se puede leer: se queda fuera\n", f->name); f->where = MOD_OUT, s->skipped++; }
        if (!is_picture(f->name) || !picture_wanted(s, f->name)) continue;
        if (!s->pictures) s->pictures = calloc(MOD_IMAGES, sizeof *s->pictures);
        if (s->pictures && s->picture_count < MOD_IMAGES) s->pictures[s->picture_count++] = (struct ModPicture){f->name, f->path, 0, 0};
    }
    mods_index(s);
}

static uint8_t* read_whole(const char* path, size_t* len) {
    struct stat before, after;
    const int fd = open(path, O_RDONLY | O_NOFOLLOW);
    const int valid = fd >= 0 && !fstat(fd, &before) && S_ISREG(before.st_mode) &&
        before.st_size > 0 && before.st_size <= MOD_BYTES;
    uint8_t* const p = valid ? malloc((size_t)before.st_size) : 0;
    size_t got = 0;
    while (p && got < (size_t)before.st_size) {
        const ssize_t r = read(fd, p + got, (size_t)before.st_size - got);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) break;
        got += (size_t)r;
    }
    const int stable = p && got == (size_t)before.st_size && !fstat(fd, &after) &&
        mod_source_same(&before, &after);
    if (fd >= 0) close(fd);
    if (stable) { *len = got; return p; }
    free(p);
    return 0;
}
static size_t folder_len(const char* name) { const char* const at = strrchr(name, '/'); return at ? (size_t)(at - name) : 0; }

static int same_folder(const struct ModSet* s, int from, int* letters) {
    const size_t len = folder_len(s->pictures[from].name);
    int n = 0, widths = 0, pngs = 0, even = 1, seen[64];
    for (int i = from; i < s->picture_count && folder_len(s->pictures[i].name) == len && !strncmp(s->pictures[i].name, s->pictures[from].name, len); i++, n++) {
        const struct ModPicture* const p = &s->pictures[i];
        int k = 0;
        if (!name_ends(p->name, ".png")) continue;
        pngs++, even = even && p->h == s->pictures[from].h;
        while (k < widths && seen[k] != p->w) k++;
        if (k == widths && widths < 64) seen[widths++] = p->w;
    }
    *letters = pngs >= IMG_LETTERS_MIN && even && widths >= IMG_LETTER_WIDTHS;
    return n;
}

struct PakRow { uint64_t name; uint32_t offset, size; uint16_t w, h; uint32_t kind; };
struct PakImage { struct PakRow row; uint8_t* body; int order; };
static int by_hash(const void* a, const void* b) {
    const struct PakImage *x = a, *y = b;
    return x->row.name != y->row.name ? (x->row.name < y->row.name ? -1 : 1) : x->order - y->order;
}

static int write_all(int fd, const void* data, size_t size) {
    const uint8_t* at = (const uint8_t*)data;
    while (size) {
        const ssize_t wrote = write(fd, at, size);
        if (wrote < 0 && errno == EINTR) continue;
        if (wrote <= 0) return -1;
        at += (size_t)wrote;
        size -= (size_t)wrote;
    }
    return 0;
}

static int mods_images(struct ModSet* s, const char* out) {
    if (!s->wants_images) { unlink(out); return 0; }
    struct PakImage* const list = s->picture_count ? calloc((size_t)s->picture_count, sizeof *list) : 0;
    int n = 0, letters = 0, left = 0;
    unlink(out);
    for (int i = 0; list && i < s->picture_count; i++) {
        size_t len = 0;
        uint8_t* const file = read_whole(s->pictures[i].path, &len);
        int c = 0;
        if (file) stbi_info_from_memory(file, (int)len, &s->pictures[i].w, &s->pictures[i].h, &c);
        free(file);
    }
    for (int i = 0; list && i < s->picture_count; i++) {
        if (!left) left = same_folder(s, i, &letters);
        left--;
        size_t len = 0;
        struct ModImage im = {0};
        uint8_t* const file = read_whole(s->pictures[i].path, &len);
        if (file && !img_encode(file, len, letters ? IMG_LETTER_SIDE : IMG_CUTOUT_SIDE, &im)) {
            list[n] = (struct PakImage){{img_path_hash(s->pictures[i].name), 0, im.size, im.w, im.h, im.kind}, im.body, i};
            n++;
        } else printf("mods: imagen sin nada que ver o rota: %s\n", s->pictures[i].name);
        free(file);
    }
    if (n) qsort(list, (size_t)n, sizeof *list, by_hash);
    const int kept = n;
    const uint32_t head[4] = {0x4b415056u, 1u, (uint32_t)kept, 0};
    uint32_t at = (uint32_t)(sizeof head + (size_t)kept * sizeof(struct PakRow));
    const int fd = kept ? open(out, O_WRONLY | O_CREAT | O_TRUNC, 0666) : -1;
    int ok = fd >= 0 && !write_all(fd, head, sizeof head);
    for (int i = 0; i < kept; at += list[i++].row.size) {
        list[i].row.offset = at;
        ok = ok && !write_all(fd, &list[i].row, sizeof list[i].row);
    }
    for (int i = 0; i < kept; i++) {
        ok = ok && !write_all(fd, list[i].body, list[i].row.size);
        free(list[i].body);
    }
    if (fd >= 0) close(fd);
    if (!ok && fd >= 0) unlink(out);
    free(list);
    return ok ? kept : 0;
}
