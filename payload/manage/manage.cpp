// VIModLoader. Copyright (C) 2026 flashierpeak. GPL-3.0: see LICENSE.
// https://github.com/flashierpeak/VIModLoader
#include "manage.h"

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <thread>

#include "../convert/store.h"
#include "../prepare.h"
#include "../screen/screen_serve.h"
#include "board.h"
#include "install.h"
#include "saved.h"
#include "rules.h"

namespace {
using namespace manage;
using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

constexpr ManagePaths kConsole = {"/data/7osloader/mods", "/data/7osloader/.system/disabled-mods", "/mnt/usb%d/7osloader", 8, "/data/viceport/saves", "/data/viceport/saves-old"};
constexpr milliseconds kTurn{50}, kLookEvery{2000}, kPatience{3000};
constexpr size_t kStack = 1 << 20;
constexpr uint64_t kSpare = uint64_t{1} << 30;

struct State {
    ManageHooks hooks = {};
    Folders folders;
    std::string usb, saves, aside;
    int drives = 0;

    std::mutex lock;
    Board board;
    Order order;
    bool has_order = false;
    std::atomic<unsigned long long> changes{1};

    std::mutex quiet;
    std::atomic<bool> stopping{false};
    Meter meter;
    pthread_t worker = {};

    std::vector<Unit> mods, on_usb;
    std::map<std::string, uint32_t> ids;
    std::set<std::string> auto_mods;
    bool auto_enabled = false;
    uint64_t stamp = 0;
    unsigned drives_seen = 0;
};
std::unique_ptr<State> g;

std::string auto_path() { return g->folders.mods + "-autoload.cfg"; }
std::vector<std::string> auto_keys(const Unit& u) {
    // Save exact DLL basenames plus model-source names so one mod toggle
    // controls both its code and its prepared model packs.
    std::vector<std::string> keys;
    for (const std::string& module : u.modules)
        if (rules_is_code(module.c_str())) keys.push_back(lower(base_of(module)));
    for (const std::string& piece : u.pieces)
        if (rules_is_code(piece.c_str())) keys.push_back(lower(base_of(piece)));
    if (!u.key.empty()) keys.push_back("model:" + lower(u.key));
    if (!u.name.empty()) keys.push_back("model:" + lower(u.name));
    if (keys.empty() && !u.key.empty()) keys.push_back(lower(u.key));
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    return keys;
}
bool auto_selected(const Unit& u) {
    const std::vector<std::string> keys = auto_keys(u);
    if (keys.empty()) return false;
    for (const std::string& key : keys) if (!g->auto_mods.count(key)) return false;
    return true;
}
void auto_load_read() {
    FILE* f = fopen(auto_path().c_str(), "r");
    if (!f) return;
    char line[256];
    if (fgets(line, sizeof line, f)) g->auto_enabled = line[0] == '1';
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (*line) {
            std::string key(line);
            for (char& c : key) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            g->auto_mods.insert(key);
        }
    }
    fclose(f);
}
bool auto_load_save() {
    const std::string path = auto_path(), temp = path + ".tmp";
    FILE* f = fopen(temp.c_str(), "w");
    if (!f) return false;
    bool bad = fprintf(f, "%d\n", g->auto_enabled ? 1 : 0) < 0;
    for (const std::string& key : g->auto_mods) if (fprintf(f, "%s\n", key.c_str()) < 0) bad = true;
    if (fflush(f)) bad = true;
    if (fsync(fileno(f))) bad = true;
    if (fclose(f)) bad = true;
    if (bad || rename(temp.c_str(), path.c_str())) { unlink(temp.c_str()); return false; }
    return true;
}
void auto_set(const Unit& u, bool selected) {
    for (const std::string& key : auto_keys(u)) {
        if (selected) g->auto_mods.insert(key);
        else g->auto_mods.erase(key);
    }
}

void reset_prepare_autoload() {
    std::lock_guard<std::mutex> hold(g->quiet);
    prepare_autoload_reload();
}

const char* busy() { return g->hooks.busy ? g->hooks.busy() : nullptr; }
void say(const std::string& text) { g->hooks.say(("mods: " + text).c_str()); }
void changed() { g->changes++; }

bool drive_there(int i, std::string* home) {
    char path[128];
    snprintf(path, sizeof path, g->usb.c_str(), i);
    struct stat in, over;
    *home = path;
    return !lstat(path, &in) && S_ISDIR(in.st_mode) && ((!stat((*home + "/..").c_str(), &over) && in.st_dev != over.st_dev) || !names_in(*home).empty());
}
unsigned drives_now() {
    unsigned bits = 0;
    std::string home;
    for (int i = 0; i < g->drives; i++) bits |= static_cast<unsigned>(drive_there(i, &home)) << i;
    return bits;
}
uint64_t stamp_now() {
    uint64_t sum = change_time(g->saves);
    for (const std::string& root : {g->folders.mods, g->folders.off, g->folders.mods + "/mods", g->folders.off + "/mods"}) {
        sum = sum * 31 + change_time(root);
        for (const std::string& name : names_in(root)) if (!rules_is_log(name)) sum = sum * 31 + change_time(root + "/" + name) + std::hash<std::string>()(name);
    }
    return sum;
}
uint32_t id_of(const Unit& u) {
    const std::string path = u.folder + "/" + u.pieces[0];
    struct stat st;
    std::string who = "usb " + path;
    if (u.home.empty() && !lstat(path.c_str(), &st)) who = "mod " + std::to_string(st.st_dev) + " " + std::to_string(st.st_ino) + " " + u.key;
    return g->ids.emplace(who, static_cast<uint32_t>(g->ids.size() + 1)).first->second;
}
void look_at_mods() {
    g->stamp = stamp_now();
    std::vector<Unit> all = units_in(g->folders.mods), off = units_in(g->folders.off);
    std::vector<std::string> used = {g->folders.mods};
    std::string home;
    for (int i = 0; i < g->drives; i++) if (drive_there(i, &home)) used.push_back(home + "/" + base_of(g->folders.mods));
    mark_needs(&all, used);
    used.push_back(g->folders.off);
    mark_needs(&off, used);
    for (Unit& u : all) u.on = true, u.autoload = auto_selected(u);
    for (Unit& u : off) u.autoload = auto_selected(u), all.push_back(std::move(u));
    const std::vector<std::string> saved = names_in(g->saves);
    for (Unit& u : all) u.id = id_of(u), u.saved = u.kind != Kind::Archive && !saved_by(u, saved).empty();
    g->mods = std::move(all);
}
void look_at_usb() {
    g->drives_seen = drives_now();
    g->on_usb.clear();
    std::string home;
    for (int i = 0; i < g->drives; i++) {
        if (!drive_there(i, &home)) continue;
        for (Unit& u : units_on_drive(home, base_of(g->folders.mods))) u.id = id_of(u), g->on_usb.push_back(std::move(u));
    }
}
uint64_t room() { return g->hooks.room ? g->hooks.room(g->folders.mods.c_str()) : convert::free_bytes(g->folders.mods); }

std::vector<Unit> rivals(const std::string& name, const std::vector<std::string>& modules) {
    std::vector<Unit> out;
    for (const Unit& u : g->mods) if (same_mod(u, lower(name), modules)) out.push_back(u);
    return out;
}
std::string diagnostic_tail() {
    const char* const paths[] = {"/data/7osloader-report.txt", "/data/7osloader/7OSML.log"};
    for (const char* path : paths) {
        FILE* f = fopen(path, "r");
        if (!f) continue;
        if (fseek(f, 0, SEEK_END)) { fclose(f); continue; }
        const long size = ftell(f);
        const long from = size > (64 << 10) ? size - (64 << 10) : 0;
        if (fseek(f, from, SEEK_SET)) { fclose(f); continue; }
        char line[512];
        if (from) (void)fgets(line, sizeof line, f);
        std::vector<std::string> found;
        while (fgets(line, sizeof line, f)) {
            if (!strstr(line, "[pe][error]") && !strstr(line, "[diagnostic]") &&
                !strstr(line, "NEEDS ") && !strstr(line, "MISSING") &&
                !strstr(line, "no tiene") && !strstr(line, "FALTA")) continue;
            line[strcspn(line, "\r\n")] = 0;
            found.emplace_back(line);
            if (found.size() > 24) found.erase(found.begin());
        }
        fclose(f);
        if (!found.empty()) {
            std::string out;
            for (const std::string& item : found) out += (out.empty() ? "" : "\n") + item;
            return out;
        }
    }
    return "No runtime error events recorded in the latest report.";
}

void publish() {
    std::vector<Row> mods, usb;
    const auto have = [](const Unit& u) {
        if (u.target.empty()) return "";
        const std::vector<Unit> same = rivals(u.target, u.modules);
        for (const Unit& s : same) if (s.on) return "on";
        return same.empty() ? "" : "off";
    };
    for (const Unit& u : g->mods) mods.push_back({u, u.kind == Kind::Archive ? have(u) : ""});
    for (const Unit& u : g->on_usb) usb.push_back({u, have(u)});
    const uint64_t free = room();
    const std::string diagnostics = diagnostic_tail();
    std::lock_guard<std::mutex> hold(g->lock);
    g->board.mods = std::move(mods), g->board.usb = std::move(usb);
    g->board.drives = __builtin_popcount(g->drives_seen), g->board.free = free, g->board.ready = true, g->board.auto_enabled = g->auto_enabled, g->board.diagnostics = diagnostics;
    changed();
}
void look_at_all() {
    look_at_mods();
    look_at_usb();
    publish();
}

void stage_is(const char* stage, Why why = nullptr, const std::string& what = {}, bool over = false) {
    std::lock_guard<std::mutex> hold(g->lock);
    if (over) g->has_order = false;
    g->board.op.stage = stage, g->board.op.why = why ? why : "", g->board.op.what = what;
    changed();
}
bool leaving() { return g->stopping || g->meter.stop; }

template <class Change>
Why with_mods(bool patient, const Change& change) {
    const Clock::time_point until = Clock::now() + kPatience;
    for (bool told = false;; std::this_thread::sleep_for(kTurn)) {
        if (leaving()) return "stopped";
        std::unique_lock<std::mutex> alone(g->quiet, std::try_to_lock);
        if (alone.owns_lock() && !busy()) return change();
        if (!patient && Clock::now() > until) return "busy";
        if (patient && !told) stage_is("wait"), told = true;
    }
}

const Unit* find(uint32_t id) {
    for (const std::vector<Unit>* const list : {&g->mods, &g->on_usb}) for (const Unit& u : *list) if (u.id == id) return &u;
    return nullptr;
}

Why install(const Unit& u, bool replace, std::string* what) {
    Plan plan;
    if (Why why = plan_unit(u, &plan)) return why;
    const std::string inside = u.kind != Kind::Archive && !u.zip.empty() ? u.zip.substr(0, u.zip.rfind('/')) : "";
    const std::vector<Unit> olds = inside.empty() ? rivals(plan.name, plan.modules) : std::vector<Unit>();
    if (!olds.empty() && !replace) return "exists";
    const uint64_t free = room();
    if (free < plan.size + kSpare) {
        *what = std::to_string(plan.size + kSpare - free);
        return "room";
    }
    g->meter.done = 0, g->meter.total = plan.size;
    stage_is("run");
    const unsigned n = free_number(g->folders);
    if (Why why = stage(u, plan, g->folders, n, &g->meter)) return why;
    // A cancellation received during staging must never proceed to the commit step.
    if (g->meter.stop) return "stopped";
    sync();
    return with_mods(true, [&]() -> Why {
        if (g->meter.stop) return "stopped";
        // Once finalization begins, the staged files are being committed into the mods folder.
        stage_is("finalizing");
        look_at_mods();
        const std::vector<Unit> now = inside.empty() ? rivals(plan.name, plan.modules) : std::vector<Unit>();
        return !now.empty() && !replace ? "exists" : place(plan, inside, now, g->folders, n);
    });
}

Why obey(const Order& order, std::string* what) {
    if (order.verb == Verb::AutoOn || order.verb == Verb::AutoOff) {
        const bool old = g->auto_enabled;
        g->auto_enabled = order.verb == Verb::AutoOn;
        if (!auto_load_save()) { g->auto_enabled = old; return "write"; }
        reset_prepare_autoload();
        return nullptr;
    }
    look_at_mods();
    if (order.verb == Verb::Auto) {
        const Unit* const selected = find(order.id);
        if (!selected || !selected->home.empty() || (selected->kind != Kind::Code && selected->kind != Kind::Models)) return "gone";
        const Unit u = *selected;
        const bool old = u.autoload;
        auto_set(u, !old);
        if (!auto_load_save()) { auto_set(u, old); return "write"; }
        reset_prepare_autoload();
        return nullptr;
    }
    const Unit* const found = find(order.id);
    if (!found) return "gone";
    const Unit u = *found;
    const bool ours = u.home.empty();
    if (order.verb == Verb::Install) return !ours || !u.zip.empty() ? install(u, order.replace, what) : "gone";
    if (!ours) return "gone";
    if (order.verb == Verb::Delete) {
        const unsigned n = free_number(g->folders);
        return with_mods(false, [&] { return throw_away({u}, g->folders, n); });
    }
    if (order.verb == Verb::Reset) return with_mods(false, [&] { return set_aside(u, g->saves, g->aside); });
    if (u.kind == Kind::Archive || u.on == (order.verb == Verb::On)) return u.kind == Kind::Archive ? "gone" : nullptr;
    return with_mods(false, [&] { return switch_unit(u, g->folders); });
}

void work_on(const Order& order) {
    std::string what;
    g->meter.done = g->meter.total = 0;
    const Why why = obey(order, &what);
    sweep(g->folders, g->stopping);
    look_at_mods();
    publish();
    std::string name;
    { std::lock_guard<std::mutex> hold(g->lock); name = g->board.op.name; }
    say(std::string(verb_name(order.verb)) + " " + safe_folder(name) + ": " + (why ? why : "hecho") + (what.empty() ? "" : " " + safe_folder(what)));
    stage_is(why ? "failed" : "done", why, what, true);
    if (order.verb != Verb::Install || screen_watched() || g->stopping) return;
    g->hooks.notice((why ? name + " could not be installed." : "Installed successfully: " + name + ".").c_str());
}

void run() {
    bool tidied = false;
    look_at_all();
    for (Clock::time_point next = Clock::now(); !g->stopping; std::this_thread::sleep_for(kTurn)) {
        if (!tidied && !busy()) {
            std::unique_lock<std::mutex> alone(g->quiet, std::try_to_lock);
            if (alone.owns_lock()) tidied = true, tidy(g->folders), alone.unlock(), sweep(g->folders, g->stopping), look_at_all();
        }
        Order order;
        bool has;
        { std::lock_guard<std::mutex> hold(g->lock); has = g->has_order, order = g->order; }
        if (has && order.verb == Verb::Look) {
            look_at_all();
            std::lock_guard<std::mutex> hold(g->lock);
            g->has_order = false;
        } else if (has && tidied) work_on(order);
        if (Clock::now() < next || busy() || !screen_watched()) continue;
        next = Clock::now() + kLookEvery;
        const bool usb = drives_now() != g->drives_seen, mods = stamp_now() != g->stamp;
        if (usb) look_at_usb();
        if (mods || usb) look_at_mods();
        if (mods || usb) publish();
    }
}

void* run_safe(void*) {
    try { run(); } catch (const std::exception& e) { say(std::string("se para: ") + e.what()); }
    return nullptr;
}
bool start_worker() {
    pthread_attr_t attr;
    if (pthread_attr_init(&attr)) return false;
    pthread_attr_setstacksize(&attr, kStack);
    const bool good = !pthread_create(&g->worker, &attr, run_safe, nullptr);
    pthread_attr_destroy(&attr);
    return good;
}

Why accept(const Order& order) {
    if (order.verb == Verb::Stop) {
        // Only accept cancellation while staging is still interruptible.
        if (g->board.op.verb != "install" || (g->board.op.stage != "run" && g->board.op.stage != "wait")) return "late";
        g->meter.stop = true;
        return nullptr;
    }
    if (g->has_order) return order.verb == Verb::Look ? nullptr : "working";
    if (order.verb != Verb::Look && order.verb != Verb::AutoOn && order.verb != Verb::AutoOff) {
        const Row* const row = g->board.find(order.id);
        if (!row) return "gone";
        if (busy()) return "busy";
        g->board.op = {g->board.op.number + 1, verb_name(order.verb), row->unit.name, order.id, "run", "", ""};
    } else if (order.verb == Verb::AutoOn || order.verb == Verb::AutoOff) {
        if (busy()) return "busy";
        g->board.op = {g->board.op.number + 1, verb_name(order.verb), "Auto-Load", 0, "run", "", ""};
    }
    g->meter.stop = false, g->meter.done = g->meter.total = 0;
    g->order = order, g->has_order = true;
    changed();
    return nullptr;
}
void answer(void*, const char* text, size_t size, ScreenReply* reply) {
    std::string json;
    const char* const why_busy = busy();
    std::lock_guard<std::mutex> hold(g->lock);
    if (text) {
        Order order;
        const Why why = read_order(text, size, &order) ? accept(order) : "order";
        reply->status = why ? 409 : 200;
        json = "{\"why\":" + quoted(why ? why : "") + ",\"op\":" + std::to_string(g->board.op.number) + "}";
    } else json = g->board.json(why_busy, g->meter, g->changes);
    reply->json = static_cast<char*>(malloc(json.size()));
    if (reply->json) memcpy(reply->json, json.data(), json.size()), reply->size = json.size();
}
unsigned long long changes(void*) {
    static thread_local uint64_t told = 0;
    static thread_local const char* was_busy = nullptr;
    const uint64_t done = g->meter.done;
    const char* const why = busy();
    if (done != told || why != was_busy) told = done, was_busy = why, changed();
    return g->changes;
}

}

int manage_start(const ManageHooks* hooks, const ManagePaths* paths) {
    if (g) return -1;
    const ManagePaths& p = paths ? *paths : kConsole;
    try {
        g.reset(new State);
        g->hooks = *hooks, g->folders = {p.mods, p.off}, g->usb = p.usb, g->drives = p.drives, g->saves = p.saves, g->aside = p.aside;
        // Preserve existing disabled mods while moving their storage out of the visible mods root.
        const char* const old_off = "/data/7osloader/mods-apagados";
        if (is_real_folder(old_off) && !is_there(p.off)) rename(old_off, p.off);
        if (!make_folders(p.mods) || !make_folders(p.off)) { g.reset(); return -1; }
        auto_load_read();
        const ScreenApp app = {nullptr, answer, changes, hooks->say};
        if (screen_serve(&app)) { g.reset(); return -1; }
        if (start_worker()) return 0;
        screen_unserve();
    } catch (const std::exception& e) { hooks->say(e.what()); }
    g.reset();
    return -1;
}
int manage_show(void) { return screen_show(); }
int manage_pause(void) { return !g || g->quiet.try_lock(); }
void manage_resume(void) { if (g) g->quiet.unlock(); }
void manage_stop(void) {
    if (!g) return;
    g->stopping = true, g->meter.stop = true;
    pthread_join(g->worker, nullptr);
    screen_unserve();
    g.reset();
}
