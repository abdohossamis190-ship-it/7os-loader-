#include "plan.h"

#include <string.h>
#include <strings.h>

#include <algorithm>

#include "rules.h"

namespace manage {
namespace {

constexpr size_t kMostLetters = 80;

bool below(const std::string& name, const std::string& folder) {
    return folder.empty() || (name.size() > folder.size() && !name.compare(0, folder.size(), folder) && name[folder.size()] == '/');
}
bool is_junk(const std::string& name) { return rules_is_junk(name.c_str()); }

std::string common_folder(const std::vector<Leaf>& leaves) {
    std::string common;
    bool first = true;
    for (const Leaf& l : leaves) {
        if (l.folder || is_junk(l.name)) continue;
        std::string folder = folder_of(l.name);
        if (first) { common = folder, first = false; continue; }
        while (!common.empty() && folder != common && !below(folder, common)) common = folder_of(common);
    }
    return common;
}

struct Anchor { int is; std::string folder; };
Anchor find_anchor(const std::vector<Leaf>& leaves) {
    std::vector<const char*> names;
    char folder[RULES_PATH];
    for (const Leaf& l : leaves) if (!l.folder) names.push_back(l.name.c_str());
    const int is = rules_anchor(names.data(), static_cast<int>(names.size()), folder);
    return {is, folder};
}

void count_up(const std::vector<Leaf>& leaves, Plan* p) {
    std::string to;
    for (const Leaf& l : leaves) if (!l.folder && plan_place(*p, l.name, &to)) p->size += l.size, p->files++;
}
std::string best_name(const Plan& p, const std::string& fallback) {
    std::vector<std::string> asi, all;
    const auto pick = [&](const char* start) {
        for (const std::string& m : p.placed) {
            if (strncasecmp(m.c_str(), start, strlen(start))) continue;
            all.push_back(m);
            if (rules_ends(m.c_str(), ".asi")) asi.push_back(m);
        }
    };
    pick("mods/");
    if (all.empty()) pick("");
    const std::vector<std::string>& from = asi.empty() ? all : asi;
    if (from.size() == 1) return safe_folder(stem_of(base_of(from[0])));
    return safe_folder(p.strip.empty() ? fallback : base_of(p.strip));
}

}

std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A'; return s; }
std::string base_of(const std::string& path) { return path.substr(path.rfind('/') + 1); }
std::string folder_of(const std::string& path) { const size_t at = path.rfind('/'); return at == std::string::npos ? std::string() : path.substr(0, at); }
std::string stem_of(const std::string& name) { const size_t at = name.rfind('.'); return at == std::string::npos || !at ? name : name.substr(0, at); }

std::string safe_folder(const std::string& name) {
    std::string out;
    for (const char c : name) out += static_cast<unsigned char>(c) < ' ' || c == '/' || c == 0x7f ? '_' : c;
    out.erase(0, out.find_first_not_of(". "));
    while (out.size() > kMostLetters || (!out.empty() && (out.back() == ' ' || out.back() == '.'))) out.pop_back();
    while (!out.empty() && out.size() + 4 > kMostLetters && (static_cast<unsigned char>(out.back()) & 0x80)) out.pop_back();
    if (out.empty()) out = "mod";
    return rules_is_root(out.c_str()) ? out + "-mod" : out;
}

bool plan_place(const Plan& p, const std::string& name, std::string* to) {
    char out[RULES_PATH * 2];
    if (is_junk(name) || !below(name, p.strip)) return false;
    if (!p.is) return *to = p.strip.empty() ? name : name.substr(p.strip.size() + 1), true;
    if (!rules_place(p.is, p.strip.c_str(), name.c_str(), out, sizeof out)) return false;
    return *to = out, true;
}

Plan plan_of(const std::vector<Leaf>& leaves, const std::string& fallback) {
    Plan p;
    const Anchor a = find_anchor(leaves);
    const bool models = std::any_of(leaves.begin(), leaves.end(), [](const Leaf& l) { return !l.folder && !is_junk(l.name) && rules_is_model(l.name.c_str()); });
    const Why why = a.is == RULES_NOWHERE ? "none" : a.is == RULES_MANY ? "many" : nullptr;
    if (why && !models) { p.why = why; return p; }
    if (why) {
        const std::string common = common_folder(leaves);
        p.models = true, p.strip = common.substr(0, common.find('/'));
        p.name = safe_folder(p.strip.empty() ? fallback : base_of(p.strip));
        count_up(leaves, &p);
        return p;
    }
    p.strip = a.folder, p.is = a.is;
    std::string to;
    for (const Leaf& l : leaves)
        if (!l.folder && plan_place(p, l.name, &to) && rules_starts(to.c_str())) p.placed.push_back(to), p.modules.push_back(lower(base_of(to)));
    p.name = best_name(p, fallback);
    count_up(leaves, &p);
    return p;
}

}
