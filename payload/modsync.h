#pragma once

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SEVENOS_SYNC_PATH 4096
#define SEVENOS_SYNC_DEPTH 16

static int sevenos_sync_mkdirs(const char* path) {
    char copy[SEVENOS_SYNC_PATH];
    if (snprintf(copy, sizeof copy, "%s", path) >= (int)sizeof copy) return -1;
    for (char* p = copy + 1; *p; p++) if (*p == '/') {
        *p = 0;
        if (mkdir(copy, 0777) && errno != EEXIST) return -1;
        *p = '/';
    }
    return !mkdir(copy, 0777) || errno == EEXIST ? 0 : -1;
}

static void sevenos_sync_remove_tree(const char* path) {
    struct stat st;
    if (lstat(path, &st)) return;
    if (S_ISDIR(st.st_mode)) {
        DIR* d = opendir(path);
        if (d) {
            struct dirent* e;
            while ((e = readdir(d))) {
                if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
                char child[SEVENOS_SYNC_PATH];
                if (snprintf(child, sizeof child, "%s/%s", path, e->d_name) < (int)sizeof child)
                    sevenos_sync_remove_tree(child);
            }
            closedir(d);
        }
        rmdir(path);
    } else unlink(path);
}

static int sevenos_sync_copy_file(const char* from, const char* to) {
    int in = open(from, O_RDONLY | O_NOFOLLOW);
    if (in < 0) return -1;
    struct stat st;
    if (fstat(in, &st) || !S_ISREG(st.st_mode)) { close(in); return -1; }
    int out = open(to, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0666);
    if (out < 0) { close(in); return -1; }
    char buf[65536];
    int bad = 0;
    for (;;) {
        ssize_t n = read(in, buf, sizeof buf);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) { bad = 1; break; }
        if (!n) break;
        for (ssize_t at = 0; at < n;) {
            ssize_t put = write(out, buf + at, (size_t)(n - at));
            if (put < 0 && errno == EINTR) continue;
            if (put <= 0) { bad = 1; break; }
            at += put;
        }
        if (bad) break;
    }
    if (fsync(out)) bad = 1;
    if (close(out)) bad = 1;
    close(in);
    if (bad) unlink(to);
    return bad ? -1 : 0;
}

static int sevenos_sync_copy_tree(const char* from, const char* to, int depth) {
    if (depth > SEVENOS_SYNC_DEPTH) return -1;
    struct stat st;
    if (lstat(from, &st) || !S_ISDIR(st.st_mode) || S_ISLNK(st.st_mode) || mkdir(to, 0777)) return -1;
    DIR* d = opendir(from);
    if (!d) return -1;
    int bad = 0;
    struct dirent* e;
    while (!bad && (e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char src[SEVENOS_SYNC_PATH], dst[SEVENOS_SYNC_PATH];
        if (snprintf(src, sizeof src, "%s/%s", from, e->d_name) >= (int)sizeof src ||
            snprintf(dst, sizeof dst, "%s/%s", to, e->d_name) >= (int)sizeof dst) { bad = 1; break; }
        if (lstat(src, &st)) { bad = 1; break; }
        if (S_ISDIR(st.st_mode)) bad = sevenos_sync_copy_tree(src, dst, depth + 1);
        else if (S_ISREG(st.st_mode)) bad = sevenos_sync_copy_file(src, dst);
        else { printf("[modsync] skipped non-regular USB entry: %s\n", src); }
    }
    closedir(d);
    return bad ? -1 : 0;
}

static int sevenos_sync_files_equal(const char* a, const char* b) {
    int x = open(a, O_RDONLY | O_NOFOLLOW), y = open(b, O_RDONLY | O_NOFOLLOW);
    if (x < 0 || y < 0) { if (x >= 0) close(x); if (y >= 0) close(y); return 0; }
    struct stat sx, sy;
    int same = !fstat(x, &sx) && !fstat(y, &sy) && S_ISREG(sx.st_mode) && S_ISREG(sy.st_mode) && sx.st_size == sy.st_size;
    char left[32768], right[32768];
    while (same) {
        ssize_t nx, ny;
        do { nx = read(x, left, sizeof left); } while (nx < 0 && errno == EINTR);
        do { ny = read(y, right, sizeof right); } while (ny < 0 && errno == EINTR);
        if (nx < 0 || ny < 0 || nx != ny || (nx && memcmp(left, right, (size_t)nx))) { same = 0; break; }
        if (!nx) break;
    }
    close(x); close(y);
    return same;
}

static int sevenos_sync_tree_equal(const char* a, const char* b, int depth) {
    if (depth > SEVENOS_SYNC_DEPTH) return 0;
    struct stat sa, sb;
    if (lstat(a, &sa) || lstat(b, &sb) || !S_ISDIR(sa.st_mode) || !S_ISDIR(sb.st_mode)) return 0;
    DIR* da = opendir(a);
    if (!da) return 0;
    int same = 1;
    struct dirent* e;
    while (same && (e = readdir(da))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char ca[SEVENOS_SYNC_PATH], cb[SEVENOS_SYNC_PATH];
        if (snprintf(ca, sizeof ca, "%s/%s", a, e->d_name) >= (int)sizeof ca ||
            snprintf(cb, sizeof cb, "%s/%s", b, e->d_name) >= (int)sizeof cb || lstat(ca, &sa) || lstat(cb, &sb)) { same = 0; break; }
        if (S_ISDIR(sa.st_mode)) same = S_ISDIR(sb.st_mode) && sevenos_sync_tree_equal(ca, cb, depth + 1);
        else if (S_ISREG(sa.st_mode)) same = S_ISREG(sb.st_mode) && sevenos_sync_files_equal(ca, cb);
        else same = 0;
    }
    closedir(da);
    if (!same) return 0;
    DIR* db = opendir(b);
    if (!db) return 0;
    while ((e = readdir(db))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char ca[SEVENOS_SYNC_PATH];
        if (snprintf(ca, sizeof ca, "%s/%s", a, e->d_name) >= (int)sizeof ca || lstat(ca, &sa)) { same = 0; break; }
    }
    closedir(db);
    return same;
}

/* Import each immediate USB mod folder as one transaction. Internal-only mods
   are never enumerated for deletion, and the active loader log is outside this tree. */
static void sevenos_sync_usb_mods(void) {
    const char* const destination = "/data/7osloader/mods";
    if (sevenos_sync_mkdirs("/data/7osloader") || sevenos_sync_mkdirs(destination)) {
        printf("[modsync] cannot create internal mod directory (errno %d)\n", errno);
        return;
    }
    for (int drive = 0; drive < 8; drive++) {
        char source[SEVENOS_SYNC_PATH];
        snprintf(source, sizeof source, "/mnt/usb%d/7osloader/mods", drive);
        struct stat root;
        if (lstat(source, &root) || !S_ISDIR(root.st_mode)) continue;
        DIR* d = opendir(source);
        if (!d) { printf("[modsync] cannot scan %s (errno %d)\n", source, errno); continue; }
        struct dirent* e;
        while ((e = readdir(d))) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || e->d_name[0] == '.') continue;
            struct stat item;
            char from[SEVENOS_SYNC_PATH], target[SEVENOS_SYNC_PATH];
            if (snprintf(from, sizeof from, "%s/%s", source, e->d_name) >= (int)sizeof from ||
                snprintf(target, sizeof target, "%s/%s", destination, e->d_name) >= (int)sizeof target) continue;
            if (lstat(from, &item) || !S_ISDIR(item.st_mode)) continue;
            char stage[SEVENOS_SYNC_PATH], backup[SEVENOS_SYNC_PATH];
            snprintf(stage, sizeof stage, "%s/.sync-%d-%d", destination, drive, (int)getpid());
            snprintf(backup, sizeof backup, "%s/.old-%d-%d", destination, drive, (int)getpid());
            sevenos_sync_remove_tree(stage);
            sevenos_sync_remove_tree(backup);
            if (sevenos_sync_tree_equal(from, target, 0)) {
                printf("[modsync] %s is already identical; left internal copy untouched\\n", e->d_name);
                continue;
            }
            if (sevenos_sync_copy_tree(from, stage, 0)) {
                printf("[modsync] failed to stage %s (errno %d); internal copy unchanged\n", e->d_name, errno);
                sevenos_sync_remove_tree(stage);
                continue;
            }
            int had_old = !lstat(target, &item);
            if (had_old && rename(target, backup)) {
                printf("[modsync] cannot back up %s (errno %d)\n", e->d_name, errno);
                sevenos_sync_remove_tree(stage);
                continue;
            }
            if (rename(stage, target)) {
                int error = errno;
                if (had_old) rename(backup, target);
                printf("[modsync] cannot activate %s (errno %d); previous copy restored\n", e->d_name, error);
                sevenos_sync_remove_tree(stage);
                continue;
            }
            if (had_old) sevenos_sync_remove_tree(backup);
            printf("[modsync] imported %s from USB%d into %s\n", e->d_name, drive, target);
        }
        closedir(d);
    }
}
