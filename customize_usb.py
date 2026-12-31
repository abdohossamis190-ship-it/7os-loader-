
#!/usr/bin/env python3
"""7OSML: USB .asi/.dll mods join "Your mods" by themselves, with tidy names. Run after customize.py."""

PATH = "payload/manage/manage.cpp"

AUTO = r"""Why accept(const Order& order);

std::set<std::string> added;

// Added by 7OSML: automatically queue real USB code mods.
void auto_add() {
    if (busy()) return;

    std::lock_guard<std::mutex> hold(g->lock);
    if (g->has_order) return;

    for (const Row& row : g->board.usb) {
        if (row.unit.kind != Kind::Code || row.unit.why || !row.have.empty())
            continue;

        const std::string key = row.unit.home + "/" + row.unit.name;
        if (added.count(key)) continue;

        Order order;
        order.verb = Verb::Install;
        order.id = row.unit.id;

        // Only remember the mod when the order was actually accepted.
        if (!accept(order))
            added.insert(key);

        return;
    }
}

std::string tidy_name(std::string name) {
    bool start = true;
    for (char& c : name) {
        if (c == '_' || c == '-') c = ' ';
        else if (start && c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
        start = c == ' ';
    }
    return name;
}

"""

s = open(PATH, encoding="utf-8").read()

def swap(a, b):
    global s
    if s.count(a) != 1:
        raise SystemExit("customize_usb.py: not found exactly once: " + a)
    s = s.replace(a, b)

swap("#include <mutex>\n", "#include <mutex>\n#include <set>\n")
swap("void publish() {\n", "std::string tidy_name(std::string name);\n\nvoid publish() {\n")

swap(
    "    const uint64_t free = room();\n    std::lock_guard<std::mutex> hold(g->lock);\n",
    "    for (std::vector<Row>* list : {&mods, &usb})\n"
    "        for (Row& r : *list)\n"
    "            if (r.unit.kind == Kind::Code)\n"
    "                r.unit.name = tidy_name(r.unit.name);\n"
    "    const uint64_t free = room();\n"
    "    std::lock_guard<std::mutex> hold(g->lock);\n"
)

swap("void run() {\n", AUTO + "void run() {\n")

swap(
    "        Order order;\n        bool has;\n",
    "        if (tidied) auto_add();\n"
    "        Order order;\n        bool has;\n"
)

open(PATH, "w", encoding="utf-8").write(s)
print("USB auto-add ready")

# Preserve future USB timestamps to prevent repeated copying.
PATH = "payload/usbsync.h"
s = open(PATH, encoding="utf-8").read()

def swap_sync(a, b):
    global s
    if s.count(a) != 1:
        raise SystemExit("customize_usb.py: not found exactly once: " + a)
    s = s.replace(a, b)

swap_sync("#include <time.h>\n", "#include <time.h>\n#include <sys/time.h>\n")

swap_sync(
    "    if (bad || rename(part, to)) { unlink(part); return -1; }\n",
    "    if (bad || rename(part, to)) { unlink(part); return -1; }\n"
    "    if (src->st_mtime > time(NULL)) {\n"
    "        const struct timeval when[2] = {\n"
    "            {src->st_mtime, 0}, {src->st_mtime, 0}\n"
    "        };\n"
    "        utimes(to, when);\n"
    "    }\n"
)

open(PATH, "w", encoding="utf-8").write(s)
print("USB date fix ready")
