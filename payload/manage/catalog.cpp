#include "catalog.h"

#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include <algorithm>
#include <map>
#include <set>

#include "../convert/find.h"
#include "rules.h"
#include "unzip.h"
#include "version.h"

namespace manage {
namespace {

constexpr char kLooseKey[] = "/modelos";

bool is_part_folder(const std::string& name) {
    if (name.compare(0, 5, ".part")) return false;
    const std::string number = name.substr(5);
    return !number.empty() && number.find_first_not_of("0123456789") == std::string::npos;
}

bool is_archive(const std::string& name) {
    return rules_ends(name.c_str(), ".zip") || rules_ends(name.c_str(), ".rar") || rules_ends(name.c_str(), ".7z");
}

struct Group { std::vector<std::string> code, others; };

std::string owner_of(std::string name, const std::map<std::string, Group>& groups) {
    for (name = lower(name);;) {
        if (groups.count(name)) return name;
        const std::string less = stem_of(name);
        if (less == name) return {};
        name = less;
    }
}

std::string owner_of_folder(const std::string& name, const std::map<std::string, Group>& groups) {
    if (groups.count(lower(name))) return lower(name);
    std::string found;
    for (const auto& [key, g] : groups) {
        if (g.code.empty() || plain_name(key) != plain_name(name)) continue;
        if (!found.empty()) return {};
        found = key;
    }
    return found;
}

Unit make_unit(const std::string& root, const std::string& inner, const std::string& key, Group g) {
    Unit u;
    u.folder = join(root, inner), u.inner = inner, u.key = key;
    u.pieces = std::move(g.code);
    u.kind = u.pieces.empty() ? Kind::Other : Kind::Code;
    u.name = u.pieces.empty() ? g.others[0] : stem_of(u.pieces[0]);
    for (std::string& other : g.others) {
        if (u.kind == Kind::Code && plain_name(other) == plain_name(key)) u.name = other;
        u.pieces.push_back(std::move(other));
    }
    return u;
}

void group(const std::string& root, const std::string& inner, std::vector<Unit>* out) {
    const std::string folder = join(root, inner);
    std::map<std::string, Group> groups;
    const std::vector<std::string> names = names_in(folder);
    struct Entry { std::string name; bool folder; };
    std::vector<Entry> left;
    for (const std::string& name : names) {
        // One lstat per directory entry. USB packs can contain hundreds of
        // model-part folders, so avoid probing the same entry twice.
        struct stat st;
        if (lstat(join(folder, name).c_str(), &st)) continue;
        const bool is_folder = S_ISDIR(st.st_mode);
        if (!is_folder && !S_ISREG(st.st_mode)) continue;
        if (!is_folder && rules_is_code(name.c_str())) groups[lower(stem_of(name))].code.push_back(name);
        else left.push_back({name, is_folder});
    }
    for (const Entry& entry : left) {
        const std::string& name = entry.name;
        const bool is_folder = entry.folder;
        if (is_folder && inner.empty() && !strcasecmp(name.c_str(), "mods")) { group(root, name, out); continue; }
        // Numbered hidden model-part directories belong to the loose model pack,
        // not to independent mods. Keep them beside opensix-lite.txt so install
        // stages the index and every part together.
        if (is_folder && is_part_folder(name)) {
            groups[kLooseKey].others.push_back(name);
            continue;
        }
        const std::string owner = is_archive(name) ? std::string() : is_folder ? owner_of_folder(name, groups) : owner_of(name, groups);
        if (!owner.empty()) { groups[owner].others.push_back(name); continue; }
        if (!is_folder && rules_is_model(name.c_str())) { groups[kLooseKey].others.push_back(name); continue; }
        if (!is_folder && !is_archive(name) && rules_is_useless(name.c_str())) continue;
        out->push_back(make_unit(root, inner, lower(name), {{}, {name}}));
        if (is_archive(name)) out->back().kind = Kind::Archive, out->back().zip = rules_ends(name.c_str(), ".zip") ? join(folder, name) : "";
    }
    for (auto& [key, g] : groups) out->push_back(make_unit(root, inner, key, std::move(g)));
}

bool in_unit(const Unit& u, const std::string& path) {
    for (const std::string& piece : u.pieces) {
        const std::string whole = join(u.folder, piece);
        if (!path.compare(0, whole.size(), whole) && (path.size() == whole.size() || path[whole.size()] == '/')) return true;
    }
    return false;
}

void look_at_models(Unit* u, const std::vector<convert::File>& all) {
    std::vector<convert::File> mine;
    for (const convert::File& f : all) if (in_unit(*u, f.path)) mine.push_back(f);
    for (const convert::Source& s : convert::sources_of(mine)) {
        if (u->kind == Kind::Other) u->kind = Kind::Models;
        if (s.index.empty() || !s.tails.empty()) continue;
        if (!s.zip.empty()) {
            u->why = "zip_inside", u->what = s.zip;
            for (const convert::File& f : mine) if (convert::base_name(f.path) == s.zip) u->zip = f.path;
        } else u->why = "parts";
    }
}

void add_need(void* who, const char* path, const char* what) {
    for (Unit& u : *static_cast<std::vector<Unit>*>(who))
        if (!u.why && in_unit(u, path)) u.why = "needs", u.what = what;
}

struct Running { std::string path; bool script; };
void add_running(void* who, const char* path, int runs) {
    if (runs) static_cast<std::vector<Running>*>(who)->push_back({path, runs == RULES_SCRIPT});
}

void look_inside(Unit* u) {
    Zip zip;
    if (u->zip.empty()) { u->why = "archive"; return; }
    if ((u->why = zip_look(u->zip, &zip))) return;
    std::vector<Leaf> leaves;
    for (const Zipped& z : zip.files) leaves.push_back({z.name, z.size, z.folder});
    const Plan p = plan_of(leaves, stem_of(u->pieces[0]));
    u->why = p.why ? p.why : "zip", u->modules = p.modules, u->target = p.name;
}

void judge(Unit* u, const std::vector<Running>& running, const std::vector<convert::File>& models) {
    Why lost = nullptr;
    bool any_code = false;
    const std::vector<Leaf> leaves = leaves_of(*u, &lost);
    for (const Leaf& l : leaves) u->size += l.size, any_code |= !l.folder && rules_is_code(l.name.c_str());
    if (lost) u->why = lost;
    if (lost) return;
    if (u->kind == Kind::Archive) { look_inside(u); return; }
    for (const auto& [path, script] : running) {
        if (!in_unit(*u, path)) continue;
        u->kind = Kind::Code;
        if (script) continue;
        u->modules.push_back(lower(base_of(path)));
        if (!rules_runs_here(path.c_str())) u->why = "bits", u->what = base_of(path);
    }
    if (u->key == kLooseKey) u->kind = Kind::Models, u->name.clear();
    look_at_models(u, models);
    // Mirror VIModLoader's planner-first model recognition for installed packs.
    // The converter is still used for actual model preparation and diagnostics,
    // but an unreadable/missing optional index archive must not make an already
    // installed model-only pack disappear from the manager.
    if (u->kind != Kind::Code && u->modules.empty()) {
        const Plan model_plan = plan_of(leaves, u->name.empty() ? "Modelos" : u->name);
        apply_model_plan(u, model_plan);
    }
    // Model-only packs have no executable module names. Give them a stable
    // installed target so the manager can match the USB entry to its installed
    // folder and expose the same On/Off control as code mods.
    if (u->kind == Kind::Models && u->target.empty())
        u->target = u->name.empty() ? u->key : u->name;
    u->version = version_of(*u, leaves);
    if (u->kind == Kind::Other && !u->why) u->why = any_code ? "inside" : "nothing";
}

bool by_name(const Unit& a, const Unit& b) { return lower(a.name) != lower(b.name) ? lower(a.name) < lower(b.name) : a.key < b.key; }

bool is_system(const std::string& name) {
    static const char* const kNames[] = {"System Volume Information", "$RECYCLE.BIN", "PS4", "PS5", "FOUND.000"};
    return std::any_of(std::begin(kNames), std::end(kNames), [&](const char* n) { return !strcasecmp(name.c_str(), n); });
}
bool is_model_scan_file(const Leaf& leaf) {
    return !leaf.folder && (rules_is_model(leaf.name.c_str()) || rules_ends(leaf.name.c_str(), ".zip"));
}

std::vector<std::string> model_scan_roots(const Unit& u, const std::vector<Leaf>& leaves) {
    std::vector<std::string> roots;
    for (const std::string& piece : u.pieces) {
        const auto root_leaf = std::find_if(leaves.begin(), leaves.end(), [&](const Leaf& leaf) {
            return leaf.name == piece && leaf.folder;
        });
        if (root_leaf != leaves.end()) {
            const std::string prefix = piece + "/";
            const bool candidate = std::any_of(leaves.begin(), leaves.end(), [&](const Leaf& leaf) {
                return leaf.name.compare(0, prefix.size(), prefix) == 0 && is_model_scan_file(leaf);
            });
            if (candidate) roots.push_back(join(u.folder, piece));
        } else if (rules_is_model(piece.c_str()) || rules_ends(piece.c_str(), ".zip")) {
            roots.push_back(u.folder);
        }
    }
    std::sort(roots.begin(), roots.end());
    roots.erase(std::unique(roots.begin(), roots.end()), roots.end());

    // A scan of a parent already covers every nested candidate. Avoid scanning
    // the same USB subtree more than once when loose files and folders overlap.
    std::vector<std::string> minimal;
    for (const std::string& root : roots) {
        const bool covered = std::any_of(minimal.begin(), minimal.end(), [&](const std::string& parent) {
            return root.size() > parent.size() && root.compare(0, parent.size(), parent) == 0 && root[parent.size()] == '/';
        });
        if (!covered) minimal.push_back(root);
    }
    return minimal;
}

bool judge_on_drive(Unit* u, const std::vector<Leaf>& leaves, Why why,
                    const std::vector<convert::File>& models) {
    if (why) return false;

    // Use the same model-pack recognizer as the installed-mod catalogue.
    // The planner alone can mistake loose .o6tail fragments for complete packs.
    look_at_models(u, models);
    const Why model_why = u->why;
    const std::string model_what = u->what;
    const Plan p = plan_of(leaves, u->key == kLooseKey ? "Modelos" : u->name);
    if (p.why && !strcmp(p.why, "none")) return false;

    // Match VIModLoader's USB catalogue behaviour: the install planner is
    // authoritative for whether a folder contains a model pack. Converter
    // discovery is useful for diagnostics, but must not hide a pack when its
    // index/tail layout is a valid planner candidate that the scanner does not
    // recognise (for example, a pack copied with an extra directory layer).
    u->why = p.why ? p.why : model_why;
    if (model_why) u->what = model_what;
    u->size = p.size, u->modules = p.modules;
    if (!p.why) u->name = p.name;
    if (p.models) u->kind = Kind::Models;
    else if (!p.why && u->kind != Kind::Models) u->kind = Kind::Code;

    // Match the installed catalogue's stable identity for model-only packs.
    // The loose root pack uses its reserved key; named packs use their folder
    // name. Do not use the planner's display label ("Modelos") as an ID.
    if (u->kind == Kind::Models && u->modules.empty()) {
        if (u->key == kLooseKey) u->name.clear();
        u->target = u->name.empty() ? u->key : u->name;
    } else {
        u->target = p.name.empty() ? (u->name.empty() ? u->key : u->name) : p.name;
    }
    u->version = version_of(*u, leaves);
    return true;
}

}

std::vector<Leaf> leaves_of(const Unit& u, Why* why) {
    std::vector<Leaf> out;
    *why = nullptr;
    for (const std::string& piece : u.pieces) {
        const std::string path = join(u.folder, piece);
        struct stat st;
        if (lstat(path.c_str(), &st)) { *why = "lost"; continue; }
        out.push_back({piece, S_ISREG(st.st_mode) ? static_cast<uint64_t>(st.st_size) : 0, S_ISDIR(st.st_mode)});
        if (!S_ISDIR(st.st_mode)) continue;
        std::vector<Leaf> inside;
        if (Why bad = walk(path, &inside)) *why = bad;
        for (Leaf& l : inside) out.push_back({piece + "/" + l.name, l.size, l.folder});
    }
    return out;
}

bool same_mod(const Unit& u, const std::string& key, const std::vector<std::string>& modules) {
    if (u.kind == Kind::Archive) return false;
    if (u.key == key || lower(u.name) == key || lower(u.target) == key) return true;
    return std::any_of(modules.begin(), modules.end(), [&](const std::string& m) { return std::count(u.modules.begin(), u.modules.end(), m) > 0; });
}

std::vector<Unit> units_in(const std::string& root) {
    std::vector<Unit> out;
    std::vector<Running> running;
    group(root, "", &out);
    rules_look(root.c_str(), &running, add_running);
    const std::vector<convert::File> models = convert::look({root});
    for (Unit& u : out) judge(&u, running, models);
    std::sort(out.begin(), out.end(), by_name);
    return out;
}

void mark_needs(std::vector<Unit>* units, const std::vector<std::string>& folders) {
    std::vector<const char*> list;
    for (const std::string& f : folders) list.push_back(f.c_str());
    rules_needs(list.data(), static_cast<int>(list.size()), units, add_need);
}

std::vector<Unit> units_on_drive(const std::string& home, const std::string& mods) {
    // The USB catalogue is intentionally restricted to:
    // <USB> / 7osloader / mods
    // Never inspect the USB root or sibling folders.
    std::vector<Unit> out;
    const std::string root = join(home, mods);
    std::vector<Unit> found;
    group(root, "", &found);

    // Read each catalogue unit once, then run the expensive model converter
    // discovery only inside units that actually contain model-part or ZIP
    // candidates. Ordinary DLL/ASI folders no longer trigger a second walk of
    // the entire USB mods tree.
    std::vector<std::vector<Leaf>> leaves(found.size());
    std::vector<Why> errors(found.size(), nullptr);
    std::vector<std::string> scan_roots;
    for (size_t i = 0; i < found.size(); i++) {
        leaves[i] = leaves_of(found[i], &errors[i]);
        if (errors[i]) continue;
        const std::vector<std::string> roots = model_scan_roots(found[i], leaves[i]);
        scan_roots.insert(scan_roots.end(), roots.begin(), roots.end());
    }
    std::sort(scan_roots.begin(), scan_roots.end());
    scan_roots.erase(std::unique(scan_roots.begin(), scan_roots.end()), scan_roots.end());
    std::vector<std::string> minimal_roots;
    for (const std::string& candidate : scan_roots) {
        const bool covered = std::any_of(minimal_roots.begin(), minimal_roots.end(), [&](const std::string& parent) {
            return candidate.size() > parent.size() && candidate.compare(0, parent.size(), parent) == 0 && candidate[parent.size()] == '/';
        });
        if (!covered) minimal_roots.push_back(candidate);
    }
    std::vector<convert::File> models;
    for (const std::string& scan_root : minimal_roots) {
        const std::vector<convert::File> scanned = convert::look({scan_root});
        models.insert(models.end(), scanned.begin(), scanned.end());
    }

    for (size_t i = 0; i < found.size(); i++) {
        Unit& u = found[i];
        u.home = home;
        u.live = u.kind != Kind::Archive;
        if (judge_on_drive(&u, leaves[i], errors[i], models)) out.push_back(std::move(u));
    }
    std::sort(out.begin(), out.end(), by_name);
    return out;
}

}
