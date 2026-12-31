#!/usr/bin/env python3
"""7OSML: USB .asi/.dll mods join "Your mods" by themselves, with tidy names. Run after customize.py."""

PATH = "payload/manage/manage.cpp"

AUTO = r"""Why accept(const Order& order);

std::set<std::string> added;

// Added by 7OSML: a real mod on a USB drive (64-bit .asi / .dll) is added without pressing Install.
void auto_add() {
    if (busy()) return;
    std::lock_guard<std::mutex> hold(g->lock);
    if (g->has_order) return;
    for (const Row& row : g->board.usb) {
        if (row.unit.kind != Kind::Code || row.unit.why || !row.have.empty()) continue;
        const std::string key = row.unit.home + "/" + row.unit.name;
        if (added.count(key)) continue;
        Order order;
        order.verb = Verb::Install, order.id = row.unit.id;
        // Remember it only once accepted; a refused one is retried and does not hold up the rest.
        if (accept(order)) continue;
        added.insert(key);
        return;
    }
}

std::string tidy_name(std::string name) {
    bool start = true;
    for (char& c : name) {
        if (c == '_' || c == '-') c = ' ';
        else if (start && c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        start = c == ' ';
    }
    return name;
}

"""

s = open(PATH, encoding="utf-8").read()

def swap(a, b):
    global s
    if s.count(a) != 1:
        raise SystemExit("customize_usb.py: not found: " + a)
    s = s.replace(a, b)

swap("#include <mutex>\n", "#include <mutex>\n#include <set>\n")
swap("void publish() {\n", "std::string tidy_name(std::string name);\n\nvoid publish() {\n")
swap("    const uint64_t free = room();\n    std::lock_guard<std::mutex> hold(g->lock);\n",
     "    for (std::vector<Row>* list : {&mods, &usb})\n"
     "        for (Row& r : *list) if (r.unit.kind == Kind::Code) r.unit.name = tidy_name(r.unit.name);\n"
     "    const uint64_t free = room();\n    std::lock_guard<std::mutex> hold(g->lock);\n")
swap("void run() {\n", AUTO + "void run() {\n")
swap("        Order order;\n        bool has;\n", "        if (tidied) auto_add();\n        Order order;\n        bool has;\n")
open(PATH, "w", encoding="utf-8").write(s)
print("USB auto-add ready")

# Faster repeat starts: a USB file dated ahead of the console clock was copied again every time
PATH = "payload/usbsync.h"
s = open(PATH, encoding="utf-8").read()
swap("#include <time.h>\n", "#include <time.h>\n#include <sys/time.h>\n")
swap("    if (bad || rename(part, to)) { unlink(part); return -1; }\n",
     "    if (bad || rename(part, to)) { unlink(part); return -1; }\n"
     "    if (src->st_mtime > time(NULL)) {\n"
     "        const struct timeval when[2] = {{src->st_mtime, 0}, {src->st_mtime, 0}};\n"
     "        utimes(to, when);\n"
     "    }\n")
open(PATH, "w", encoding="utf-8").write(s)
print("USB date fix ready")

# Approval for new mods, and a backup of what mods have saved
SAFETY = r"""
/* A new mod is moved to "turned off" until it is turned on in the menu. The first run approves what is there. */
static int ok_listed(const char* list, const char* name) {
    FILE* f = fopen(list, "r");
    if (!f) return 0;
    char line[300];
    int found = 0;
    while (!found && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        found = !strcasecmp(line, name);
    }
    fclose(f);
    return found;
}
static int ok_is_code(const char* path, const char* name, int depth) {
    struct stat st;
    if (stat(path, &st)) return 0;
    if (!S_ISDIR(st.st_mode)) return sync_is_mod(name);
    if (depth > 2) return 0;
    DIR* d = opendir(path);
    if (!d) return 0;
    struct dirent* e;
    int found = 0;
    while (!found && (e = readdir(d))) {
        char sub[1024];
        if (e->d_name[0] == '.') continue;
        snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
        found = ok_is_code(sub, e->d_name, depth + 1);
    }
    closedir(d);
    return found;
}
static int approve_gate(const char* mods, const char* off, const char* list) {
    struct stat st;
    const int first = stat(list, &st) != 0;
    int held = 0;
    for (int turns = 0; turns < 300; turns++) {
        DIR* d = opendir(mods);
        if (!d) return held;
        struct dirent* e;
        char name[256] = "", a[1024], b[1024];
        while ((e = readdir(d))) {
            if (e->d_name[0] == '.' || ok_listed(list, e->d_name)) continue;
            snprintf(a, sizeof a, "%s/%s", mods, e->d_name);
            if (!ok_is_code(a, e->d_name, 0)) continue;
            snprintf(name, sizeof name, "%s", e->d_name);
            break;
        }
        closedir(d);
        if (!name[0]) break;
        FILE* f = fopen(list, "a");
        if (!f) return held;
        fprintf(f, "%s\n", name);
        fclose(f);
        if (first) continue;
        snprintf(a, sizeof a, "%s/%s", mods, name);
        snprintf(b, sizeof b, "%s/%s", off, name);
        mkdir(off, 0777);
        if (!stat(b, &st) || rename(a, b)) continue;
        held++;
        char* dot = strrchr(a, '.');
        char* dot2 = strrchr(b, '.');
        if (sync_is_mod(name) && dot && dot2) {
            *dot = 0, *dot2 = 0; /* its folder of the same name */
            if (!stat(a, &st) && S_ISDIR(st.st_mode) && stat(b, &st)) rename(a, b);
        }
    }
    if (first) { FILE* f = fopen(list, "a"); if (f) fclose(f); }
    return held;
}
static void drop_old(const char* path) {
    DIR* d = opendir(path);
    if (!d) { unlink(path); return; }
    struct dirent* e;
    while ((e = readdir(d))) {
        char sub[1024];
        struct stat st;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(sub, sizeof sub, "%s/%s", path, e->d_name);
        if (!lstat(sub, &st) && S_ISDIR(st.st_mode)) drop_old(sub);
        else unlink(sub);
    }
    closedir(d);
    rmdir(path);
}
/* Keeps the last three copies of the files mods have saved. Not the game's own saves. */
static int backup_saves(const char* saves, const char* root) {
    struct stat st;
    if (stat(saves, &st) || !S_ISDIR(st.st_mode)) return 0;
    mkdir(root, 0777);
    char a[512], b[512];
    snprintf(a, sizeof a, "%s/saves-3", root);
    drop_old(a); /* only the oldest of the three copies */
    snprintf(b, sizeof b, "%s/saves-2", root);
    rename(b, a);
    snprintf(a, sizeof a, "%s/saves-1", root);
    rename(a, b);
    struct SyncJob job;
    memset(&job, 0, sizeof job);
    job.copy = 1;
    return !sync_folder(saves, a, NULL, &job);
}
"""
with open("payload/usbsync.h", "a", encoding="utf-8") as f:
    f.write(SAFETY)
PATH = "payload/loader.c"
s = open(PATH, encoding="utf-8").read()
swap("    int n = 0;\n    out[n++] = MODS_HOME;\n",
     "    int n = 0;\n"
     "    if (approve_gate(MODS_HOME, \"/data/\" MODS_FOLDER \"-apagados\", \"/data/7osloader-approved.txt\"))\n"
     "        notice(\"7OSML: new mod turned off. Turn it on in the menu to approve it.\");\n"
     "    out[n++] = MODS_HOME;\n")
swap("        sync_usb();\n",
     "        if (backup_saves(SAVES_DIR, \"/data/7osloader-backup\")) notice(\"7OSML: mod saves backed up.\");\n"
     "        sync_usb();\n")
open(PATH, "w", encoding="utf-8").write(s)
print("Approval and backup ready")
