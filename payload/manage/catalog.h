#pragma once
#include "plan.h"

namespace manage {

enum class Kind { Code, Models, Archive, Other };
struct Unit {
    std::string folder;
    std::string inner;
    std::vector<std::string> pieces;
    std::string name, key;
    Kind kind = Kind::Other;
    std::vector<std::string> modules;
    uint64_t size = 0;
    std::string version;
    Why why = nullptr;
    std::string what;
    std::string zip;
    std::string target;
    bool on = false, live = false;
    bool saved = false;
    std::string home;
    uint32_t id = 0;
};

// The install planner can recognise a model-only pack from its model-part
// files even when the converter cannot read its optional index archive.
// Keep such installed packs manageable instead of classifying them as
// unrelated files with no On/Off or Delete entry.
inline void apply_model_plan(Unit* u, const Plan& plan) {
    if (!u || !plan.models || !u->modules.empty() || u->kind == Kind::Code) return;
    u->kind = Kind::Models;
    if (u->target.empty()) u->target = u->name.empty() ? u->key : u->name;
    if (!u->why && plan.why) u->why = plan.why;
}

std::vector<Unit> units_in(const std::string& root);
std::vector<Unit> units_on_drive(const std::string& home, const std::string& mods);

void mark_needs(std::vector<Unit>* units, const std::vector<std::string>& folders);

std::vector<Leaf> leaves_of(const Unit& u, Why* why);
bool same_mod(const Unit& u, const std::string& key, const std::vector<std::string>& modules);

}
