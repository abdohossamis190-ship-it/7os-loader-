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
        if (!added.insert(row.unit.home + "/" + row.unit.name).second) continue;
        Order order;
        order.verb = Verb::Install, order.id = row.unit.id;
        accept(order);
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
