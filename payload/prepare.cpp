#include "prepare.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <chrono>
#include <exception>
#include <list>
#include <set>
#include <string>
#include <vector>

#include "convert/all.h"
#include "convert/find.h"
#include "convert/store.h"

#ifndef CONVERT_RULES
#define CONVERT_RULES 0
#endif

namespace {
using namespace convert;
using Clock = std::chrono::steady_clock;

std::string autoload_lower(std::string value) {
    for (char& c : value) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return value;
}
struct AutoLoadSettings {
    bool read = false, enabled = false;
    std::set<std::string> names;
} g_autoload;
void autoload_read() {
    if (g_autoload.read) return;
    g_autoload.read = true;
    FILE* f = fopen("/data/7osloader/mods-autoload.cfg", "r");
    if (!f) return;
    char line[256];
    if (fgets(line, sizeof line, f)) g_autoload.enabled = line[0] == '1';
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (*line) g_autoload.names.insert(autoload_lower(line));
    }
    fclose(f);
}
bool autoload_enabled() {
    autoload_read();
    return g_autoload.enabled;
}
std::string autoload_model_name(const Source& source) {
    const File* file = !source.tail_files.empty() ? &source.tail_files.front() :
                       !source.loose.empty() ? &source.loose.front() : nullptr;
    std::string top, path;
    if (file) top = file->top, path = file->path;
    else path = source.zip;
    if (!top.empty()) {
        std::string root = autoload_lower(base_name(top));
        if (root != "mods" && root != "plugins" && root != "packages" && root != "scripts")
            return root;
        if (path.size() > top.size() && path.compare(0, top.size(), top) == 0)
            path = path.substr(top.size() + 1);
        else path.clear();
    } else if (!path.empty()) {
        size_t at = std::string::npos, length = 0;
        const char* const markers[] = {"/mods/", "/plugins/", "/packages/", "/scripts/"};
        const size_t sizes[] = {6, 9, 10, 9};
        for (size_t i = 0; i < 4; i++) {
            const size_t found = path.find(markers[i]);
            if (found != std::string::npos && (at == std::string::npos || found < at))
                at = found, length = sizes[i];
        }
        if (at != std::string::npos) path = path.substr(at + length);
    }
    size_t slash = path.find('/');
    std::string name = slash == std::string::npos ? path : path.substr(0, slash);
    if (name == "mods" || name == "plugins" || name == "packages" || name == "scripts") {
        path = slash == std::string::npos ? "" : path.substr(slash + 1);
        slash = path.find('/');
        name = slash == std::string::npos ? path : path.substr(0, slash);
    }
    return autoload_lower(name.empty() ? source.name : name);
}
bool autoload_selected(const Source& source) {
    autoload_read();
    const std::string name = source.name == "Loose models" ? "/modelos" : autoload_model_name(source);
    return g_autoload.names.count("model:" + name) != 0;
}

constexpr int kThreads = 4;
#ifdef __PROSPERO__
constexpr char kHome[] = "/data/";
#else
constexpr char kHome[] = "";
#endif
constexpr uint64_t kSpare = uint64_t{1} << 30;
constexpr double kGuessAfter = 0.03;
constexpr int kNotices = 4;

struct Ready { std::string folder; bool over; };
struct State {
    PrepareHooks hooks = {};
    std::string store;
    uint64_t last = 0, done = 0;
    bool looked = false, finished = false;
    std::vector<Ready> ready;
    std::set<std::string> refused;
} g;

__attribute__((format(printf, 1, 2))) void say(const char* format, ...) {
    char text[700];
    va_list args;
    va_start(args, format), vsnprintf(text, sizeof text, format, args), va_end(args);
    g.hooks.say(text);
}

struct Task {
    Source source;
    std::string folder;
    Pack pack;
    std::vector<Item> items;
    Note note;
    int broken = 0;
    const char* why = nullptr;
    ~Task() { for (Tail& t : pack.tails) t.close(); }
};

struct Show {
    ScreenState now = {};
    bool screen = false;
    int told = 0;
    double bytes = 0, all = 0;
    Clock::time_point start = Clock::now();

    void set() { if (screen) g.hooks.set(&now); }
    void mod(const std::string& name) { snprintf(now.mod, sizeof now.mod, "%s", name.c_str()); }
    void step(const Item& item, const std::string& name, bool failed, uint64_t written) {
        now.done++, now.failed += failed, now.bytes_done += written, bytes += static_cast<double>(item.size);
        now.seconds = std::chrono::duration<double>(Clock::now() - start).count();
        now.seconds_left = bytes > all * kGuessAfter ? now.seconds * (all - bytes) / bytes : -1;
        snprintf(now.item, sizeof now.item, "%s", name.c_str());
        set();
        const int quarter = static_cast<int>(now.done * kNotices / std::max(now.total, 1u));
        if (screen || quarter <= told || quarter == kNotices) return;
        char text[160];
        told = quarter, snprintf(text, sizeof text, "Preparing mods: %u of %u.\nDo not open the game yet.", now.done, now.total);
        g.hooks.notice(text);
    }
    void end(bool good, const std::string& text) {
        now.phase = good ? SCREEN_DONE : SCREEN_FAILED, now.seconds_left = 0;
        snprintf(now.message, sizeof now.message, "%s", text.c_str());
        set();
        g.hooks.notice(text.c_str());
    }
};
struct Teller { Task* task; Show* show; };

void told(void* who, const Item& item, const std::string& name, Did did, uint64_t bytes, Why why) {
    Teller& t = *static_cast<Teller*>(who);
    if (did == Did::Written) t.task->note.files.push_back({name + ".pft", bytes});
    if (did == Did::Broken) t.task->broken++, t.task->why = why;
    if (did == Did::Failed) t.task->note.refused.push_back({item.pack ? name : item.path, why});
    if (why) say("[diagnostic] component=models stage=convert mod=%s file=%s code=MODEL_ITEM_REJECTED detail=%s", name.empty() ? "un modelo" : name.c_str(), item.path.c_str(), why);
    t.show->step(item, name, why, bytes);
}

std::string open_task(Task* t) {
    const Source& s = t->source;
    for (const File& f : s.loose) t->items.push_back({nullptr, nullptr, f.path, f.size});
    if (s.index.empty()) return {};
    const std::string hint = s.zip.empty() ? "Check that it was copied completely." : "Extract " + s.zip + " in that folder.";
    if (s.tails.empty()) return s.name + " is missing the file with the models (.o6tail). " + hint;
    if (Why why = open_pack(s.index, s.tails, &t->pack)) return "Could not read the mod " + s.name + ": " + why + ". " + hint;
    t->items = models_of(t->pack);
    const bool none = std::none_of(t->pack.entries.begin(), t->pack.entries.end(), [](const Entry& e) { return e.type == kModel && e.tail >= 0; });
    return none && !t->items.empty() ? s.name + " is missing its models. " + hint : std::string();
}

std::string run_task(Task* t, Show* show) {
    Teller teller = {t, show};
    Job job;
    job.folder = t->folder, job.home = kHome, job.threads = kThreads, job.told = told, job.who = &teller;
    if (!folder_empty(t->folder)) return "Could not write to " + t->folder;
    const Outcome o = convert_all(t->items, job);
    say("preparar: %s, %zu modelos en %.1f s, %zu fuera, %.2f GB", t->source.name.c_str(), o.models, o.seconds, o.failed, o.bytes / 1e9);
    if (t->broken) return std::to_string(t->broken) + " models could not be prepared: " + t->why + ". Launch VIModLoader again.";
    return note_write(t->folder, t->note) ? std::string() : "Could not write to " + t->folder;
}

void accept(const Source& s, const std::string& folder, const Note& note) {
    const bool loose = s.index.empty();
    for (const Refused& r : note.refused) if (loose) g.refused.insert(r.name);
    if (!note.files.empty()) g.ready.push_back({folder, loose});
}
void refuse(const Source& s) { for (const File& f : s.loose) g.refused.insert(f.path); }

bool work(std::list<Task>* tasks) {
    Show show;
    std::string trouble;
    show.screen = !g.hooks.open(), show.now.phase = SCREEN_READING, show.now.seconds_left = -1;
    if (!show.screen) g.hooks.notice("Preparing mods. Do not open the game yet.");
    for (auto t = tasks->begin(); t != tasks->end();) {
        show.mod(t->source.name), show.set();
        const std::string why = open_task(&*t);
        for (const Item& i : t->items) show.all += static_cast<double>(i.size);
        if (why.empty()) { show.now.total += static_cast<unsigned>(t->items.size()), ++t; continue; }
        say("[diagnostic] component=models stage=inspect mod=%s code=MODEL_INPUT_INVALID detail=%s", t->source.name.c_str(), why.c_str());
        trouble = why, refuse(t->source), t = tasks->erase(t);
    }
    const uint64_t room = free_bytes(g.store), need = static_cast<uint64_t>(show.all) + kSpare;
    if (!tasks->empty() && room < need) {
        char text[200];
        snprintf(text, sizeof text, "Not enough space on the console: %.0f GB free are needed and there are %.0f. Free up some space and launch VIModLoader again.", static_cast<double>(need) / 1e9, static_cast<double>(room) / 1e9);
        trouble = text;
        for (const Task& t : *tasks) refuse(t.source);
        tasks->clear();
    }
    show.now.phase = SCREEN_CONVERTING, show.start = Clock::now();
    for (Task& t : *tasks) {
        show.mod(t.source.name), show.set();
        const std::string why = run_task(&t, &show);
        if (why.empty()) accept(t.source, t.folder, t.note);
        else say("preparar: %s", why.c_str()), trouble = why, refuse(t.source);
    }
    show.end(trouble.empty(), trouble.empty() ? "Mods ready. You can open the game now." : trouble);
    if (show.screen) g.hooks.close();
    return trouble.empty();
}

PrepareState look_at(const std::vector<File>& files, bool may_work) {
    std::vector<uint64_t> prints;
    std::list<Task> tasks;
    g.ready.clear(), g.refused.clear();
    const bool auto_only = autoload_enabled();
    for (Source& s : sources_of(files)) {
        // Do not prepare model packs while the Auto-Load master switch is OFF.
        // Auto-Load OFF preserves normal enabled model packs; ON filters to selected packs.
        if (auto_only && !autoload_selected(s)) continue;
        const uint64_t print = print_of(s, CONVERT_RULES);
        const std::string folder = store_folder(g.store, print);
        Note note;
        prints.push_back(print);
        if (note_read(folder, &note)) { accept(s, folder, note); continue; }
        tasks.emplace_back();
        tasks.back().source = std::move(s), tasks.back().folder = folder;
    }
    if (!may_work) {
        for (const Task& t : tasks) refuse(t.source);
        return tasks.empty() ? PREPARE_READY : PREPARE_MISSING;
    }
    if (std::find(prints.begin(), prints.end(), 0) == prints.end()) store_clean(g.store, prints);
    if (tasks.empty()) return PREPARE_READY;
    if (!store_ready(g.store)) return g.hooks.notice(("Could not write to " + g.store).c_str()), PREPARE_BAD;
    return work(&tasks) ? PREPARE_READY : PREPARE_BAD;
}

}

void prepare_begin(const PrepareHooks* hooks, const char* store) {
    g = {};
    g_autoload = {};
    g.hooks = *hooks, g.store = store;
}

void prepare_autoload_reload(void) {
    g_autoload = {};
    g.looked = false, g.finished = false, g.last = 0, g.done = 0;
    g.ready.clear(), g.refused.clear();
}

PrepareState prepare_look(const char* const* roots, int count, int may_work) {
    try {
        const std::vector<File> files = look(std::vector<std::string>(roots, roots + count));
        const uint64_t stamp = stamp_of(files);
        if (g.finished && stamp == g.done) return PREPARE_SAME;
        const bool quiet = g.looked && stamp == g.last;
        g.looked = true, g.last = stamp;
        if (may_work && !quiet && !files.empty()) return PREPARE_WAIT;
        const PrepareState state = look_at(files, may_work);
        g.finished = state != PREPARE_MISSING, g.done = stamp;
        return state;
    } catch (const std::exception& e) {
        g.hooks.say((std::string("[diagnostic] component=models stage=prepare code=MODEL_EXCEPTION detail=") + e.what()).c_str());
        return PREPARE_BAD;
    }
}

const char* prepare_folder(int i, int* over) {
    if (i < 0 || static_cast<size_t>(i) >= g.ready.size()) return nullptr;
    return *over = g.ready[static_cast<size_t>(i)].over, g.ready[static_cast<size_t>(i)].folder.c_str();
}
int prepare_refused(const char* path) { return g.refused.count(path) > 0; }
