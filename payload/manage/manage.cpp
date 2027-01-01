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
#include <memory>
#include <mutex>
#include <thread>

#include "../convert/store.h"
#include "../screen/screen_serve.h"
#include "board.h"
#include "ingame.h"
#include "install.h"
#include "keys.h"
#include "saved.h"

namespace {
using namespace manage;
using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

constexpr ManagePaths kConsole = {"/data/GTAVI-MODS", "/data/GTAVI-MODS-apagados", "/mnt/usb%d", 8, "/data/viceport/saves", "/data/viceport/saves-old"};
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
    uint64_t stamp = 0;
    unsigned drives_seen = 0;

    uint64_t noted = 0;
    int noted_count = -1;
};
std::unique_ptr<State> g;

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
struct DriveSnapshot {
    unsigned bits = 0;
    std::vector<std::string> homes;
};
DriveSnapshot drives_now() {
    DriveSnapshot found;
    std::string home;
    for (int i = 0; i < g->drives; i++) {
        if (!drive_there(i, &home)) continue;
        found.bits |= static_cast<unsigned>(1) << i;
        found.homes.push_back(home);
    }
    return found;
}
uint64_t stamp_of(uint64_t sum, const std::vector<std::string>& roots) {
    for (const std::string& root : roots) {
        sum = sum * 31 + change_time(root);
        for (const std::string& name : names_in(root)) if (!rules_is_log(name)) sum = sum * 31 + change_time(root + "/" + name) + std::hash<std::string>()(name);
    }
    return sum;
}
uint64_t mods_stamp(uint64_t sum) { return stamp_of(sum, {g->folders.mods, g->folders.off, g->folders.mods + "/mods", g->folders.off + "/mods"}); }
uint64_t stamp_now() { return mods_stamp(change_time(g->saves) * 31 + keys_stamp(g->saves)); }
uint32_t id_of(const Unit& u) {
    const std::string path = u.folder + "/" + u.pieces[0];
    struct stat st;
    std::string who = "usb " + path;
    if (u.home.empty() && !lstat(path.c_str(), &st)) who = "mod " + std::to_string(st.st_dev) + " " + std::to_string(st.st_ino) + " " + u.key;
    return g->ids.emplace(who, static_cast<uint32_t>(g->ids.size() + 1)).first->second;
}
void look_at_mods(const DriveSnapshot& drives) {
    g->stamp = stamp_now();
    std::vector<Unit> all = units_in(g->folders.mods), off = units_in(g->folders.off);
    std::vector<std::string> used = {g->folders.mods};
    for (const std::string& home : drives.homes) used.push_back(home + "/" + base_of(g->folders.mods));
    mark_needs(&all, used);
    used.push_back(g->folders.off);
    mark_needs(&off, used);
    for (Unit& u : all) u.on = true;
    for (Unit& u : off) all.push_back(std::move(u));
    const std::vector<std::string> saved = names_in(g->saves);
    for (Unit& u : all) u.id = id_of(u), u.saved = u.kind != Kind::Archive && !saved_by(u, saved).empty();
    g->mods = std::move(all);
}
void look_at_mods() { look_at_mods(drives_now()); }
void look_at_usb(const DriveSnapshot& drives) {
    const Clock::time_point began = Clock::now();
    g->drives_seen = drives.bits;
    g->on_usb.clear();
    size_t found = 0;
    for (const std::string& home : drives.homes) {
        for (Unit& u : units_on_drive(home, base_of(g->folders.mods))) {
            u.id = id_of(u);
            g->on_usb.push_back(std::move(u));
            ++found;
        }
    }
    const auto elapsed = std::chrono::duration_cast<milliseconds>(Clock::now() - began).count();
    say("USB scan complete: " + std::to_string(found) + " entries in " + std::to_string(elapsed) + " ms.");
}
uint64_t room() { return g->hooks.room ? g->hooks.room(g->folders.mods.c_str()) : convert::free_bytes(g->folders.mods); }

std::vector<Unit> rivals(const std::string& name, const std::vector<std::string>& modules) {
    std::vector<Unit> out;
    for (const Unit& u : g->mods) if (same_mod(u, lower(name), modules)) out.push_back(u);
    return out;
}
bool one_mod(const std::string& id) {
    int n = 0;
    for (const Unit& u : g->mods) n += !id.empty() && keys_id(u) == id;
    for (const Unit& u : g->on_usb) n += !id.empty() && u.live && keys_id(u) == id;
    return n == 1;
}
void add_keys(std::vector<Row>* rows, const std::string& mine, const std::string& asked) {
    for (Row& r : *rows) {
        const std::string id = r.unit.home.empty() || r.unit.live ? keys_id(r.unit) : "";
        if (one_mod(id)) r.keys_id = id, r.keys = keys_of(mine, id), r.asked = keys_of(asked, id);
    }
}
std::string choices_path() { return join(g->saves, CHOICES_NAME); }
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
    std::string mine, asked;
    if (keys_read(g->saves, false, &mine)) keys_read(g->saves, true, &asked), add_keys(&mods, mine, asked), add_keys(&usb, mine, asked);
    const std::string common = keys_common(g->saves);
    const Choices choices = choices_read(choices_path().c_str());
    const uint64_t free = room();
    std::lock_guard<std::mutex> hold(g->lock);
    g->board.keys = common, g->board.choices = choices;
    g->board.mods = std::move(mods), g->board.usb = std::move(usb);
    g->board.drives = __builtin_popcount(g->drives_seen), g->board.free = free, g->board.ready = true;
    changed();
}
void look_at_all() {
    const DriveSnapshot drives = drives_now();
    look_at_mods(drives);
    look_at_usb(drives);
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
    const auto explain_conflict = [&](const std::vector<Unit>& matches) {
        if (matches.empty()) return;
        *what = matches.front().name.empty() ? matches.front().key : matches.front().name;
        *what += " at " + matches.front().folder;
        if (matches.size() > 1) *what += " (+" + std::to_string(matches.size() - 1) + " more matches)";
    };
    if (!olds.empty() && !replace) { explain_conflict(olds); return "exists"; }
    const uint64_t free = room();
    if (free < plan.size + kSpare) {
        *what = std::to_string(plan.size + kSpare - free);
        return "room";
    }
    g->meter.done = 0, g->meter.total = plan.size;
    stage_is("run");
    const unsigned n = free_number(g->folders);
    if (Why why = stage(u, plan, g->folders, n, &g->meter)) return why;
    // Staging is cancellable; once finalization starts, do not interrupt the commit.
    if (g->meter.stop) return "stopped";
    sync();
    return with_mods(true, [&]() -> Why {
        if (g->meter.stop) return "stopped";
        look_at_mods();
        const std::vector<Unit> now = inside.empty() ? rivals(plan.name, plan.modules) : std::vector<Unit>();
        if (!now.empty() && !replace) { explain_conflict(now); return "exists"; }
        stage_is("finalizing");
        // Close the race with a stop request arriving just before the boundary above.
        if (g->meter.stop) return "stopped";
        return place(plan, inside, now, g->folders, n);
    });
}

Why obey(const Order& order, std::string* what) {
    if (order.verb == Verb::AllKeys) return with_mods(false, [&] { return keys_save_common(g->saves, order.before, order.after); });
    if (order.verb == Verb::Keys) return with_mods(false, [&]() -> Why { return one_mod(order.mod) ? keys_save(g->saves, order.mod, order.before, order.after) : "gone"; });
    if (order.verb == Verb::Logo || order.verb == Verb::Notices) return with_mods(false, [&]() -> Why {
        const Choices now = choices_read(choices_path().c_str());
        const int on = static_cast<int>(order.id);
        const Choices next = order.verb == Verb::Logo ? Choices{on, now.notices} : Choices{now.logo, on};
        return make_folders(g->saves) && !choices_save(choices_path().c_str(), next) ? nullptr : "savechoice";
    });
    look_at_mods();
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
    return with_mods(false, [&] { return switch_unit(u, g->folders, what); });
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
    g->hooks.notice((why ? name + " could not be installed." : name + " is installed.").c_str());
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
        const DriveSnapshot drives = drives_now();
        const bool usb = drives.bits != g->drives_seen, mods = stamp_now() != g->stamp;
        if (usb) look_at_usb(drives);
        if (mods || usb) look_at_mods(drives);
        if (mods || usb) publish();
    }
}

bool read_text(const char* path, std::string* out) {
    constexpr size_t kMost = 1 << 20;
    FILE* const f = fopen(path, "rb");
    char part[4096];
    for (size_t n; f && out->size() < kMost && (n = fread(part, 1, sizeof part, f)) > 0;) out->append(part, n);
    if (f) fclose(f);
    return f;
}
int note(const char* path) {
    std::vector<std::string> drives, used = {g->folders.mods};
    std::string home;
    for (int i = 0; i < g->drives; i++) if (drive_there(i, &home) && is_real_folder(home + "/" + base_of(g->folders.mods))) drives.push_back(home + "/" + base_of(g->folders.mods));
    const uint64_t now = stamp_of(mods_stamp(1), drives);
    if (g->noted_count >= 0 && now == g->noted && is_there(path)) return g->noted_count;
    std::vector<Unit> on = units_in(g->folders.mods), usb;
    for (const std::string& d : drives) { used.push_back(d); for (Unit& u : units_in(d)) usb.push_back(std::move(u)); }
    mark_needs(&on, used), mark_needs(&usb, used);
    const std::string text = list_text(on, units_in(g->folders.off), usb);
    FILE* const f = fopen(path, "wb");
    const bool good = f && fwrite(text.data(), 1, text.size(), f) == text.size();
    if ((f && fclose(f)) || !good) return -1;
    g->noted = now;
    return g->noted_count = static_cast<int>(std::count(text.begin(), text.end(), '\n'));
}
int grant_file(const char* path) {
    std::string wishes;
    if (!read_text(path, &wishes)) return 0;
    const int done = grant(wishes, g->folders, [](const std::string& key, bool on, Why why) { say(std::string(on ? "encender " : "apagar ") + key + ", pedido en el juego: " + (why ? why : "hecho")); });
    remove(path);
    return done;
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
        // Cancellation is accepted only while staging can still be safely abandoned.
        if (g->board.op.verb != "install" || (g->board.op.stage != "run" && g->board.op.stage != "wait")) return "late";
        g->meter.stop = true;
        return nullptr;
    }
    if (g->has_order) return order.verb == Verb::Look ? nullptr : "working";
    if (order.verb == Verb::Keys || order.verb == Verb::AllKeys) {
        if (busy()) return "busy";
        g->board.op = {g->board.op.number + 1, verb_name(order.verb), "botones", 0, "run", "", ""};
    } else if (order.verb == Verb::Logo || order.verb == Verb::Notices) {
        if (busy()) return "busy";
        g->board.op = {g->board.op.number + 1, verb_name(order.verb), order.id ? "encendido" : "apagado", 0, "run", "", ""};
    } else if (order.verb != Verb::Look) {
        const Row* const row = g->board.find(order.id);
        if (!row) return "gone";
        if (busy()) return "busy";
        g->board.op = {g->board.op.number + 1, verb_name(order.verb), row->unit.name, order.id, "run", "", ""};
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
        if (!make_folders(p.mods) || !make_folders(p.off)) { g.reset(); return -1; }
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
int manage_grant(const char* wishes) {
    try { return g ? grant_file(wishes) : 0; } catch (const std::exception& e) { return say(std::string("lo pedido en el juego: ") + e.what()), 0; }
}
int manage_note(const char* list) {
    try { return g ? note(list) : -1; } catch (const std::exception& e) { return say(std::string("la lista para el juego: ") + e.what()), -1; }
}
void manage_stop(void) {
    if (!g) return;
    g->stopping = true, g->meter.stop = true;
    pthread_join(g->worker, nullptr);
    screen_unserve();
    g.reset();
}
