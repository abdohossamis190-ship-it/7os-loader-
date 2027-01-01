// VIModLoader. Copyright (C) 2026 flashierpeak. GPL-3.0: see LICENSE.
// https://github.com/flashierpeak/VIModLoader
#include "loader.h"

#include <stdlib.h>

#include "except.h"
#include "folders.h"
#include "guard.h"
#include "pc_code.h"
#include "pc_script.h"
#include "pcimage.h"
#include "vfs.h"
#include "vfs_disk.h"
#include "vise_core.h"
#include "vise_menu.h"
#include "win.h"

namespace vp {
namespace pe {
namespace {

constexpr int kDlls = 32;
constexpr uint32_t kProcessAttach = 1, kPage = 0x1000;
#ifndef VP_DLL_ROOM
#define VP_DLL_ROOM 0x180000
#endif
alignas(kPage) uint8_t g_own_room[VP_DLL_ROOM];
uint8_t* g_room = g_own_room;
size_t g_room_size = sizeof g_own_room, g_room_used;
Image g_images[kDlls];
char g_paths[kDlls][kVfsName + 8];
const char* const kWindows[] = {"kernel32.dll", "kernelbase.dll", "ntdll.dll", "user32.dll", "gdiplus.dll", "winmm.dll", "ucrtbase.dll", "xinput1_4.dll", "bcrypt.dll",
                                 "advapi32.dll", "shell32.dll", "gdi32.dll", "xaudio2_9.dll", "xaudio2_8.dll", "ole32.dll", "mmdevapi.dll", "7osmodapi.dll"};
constexpr int kWindowsCount = sizeof kWindows / sizeof kWindows[0];
static_assert(kDlls + kWindowsCount + 4 <= kModules, "module registry must fit the game, host, Windows shims, and all mods");
uint8_t g_bases[1 + kWindowsCount];
int g_count;
uint8_t g_vise_core_base;
uint8_t g_vise_menu_base;

bool ends_with(const char* s, const char* end) {
    const size_t n = strlen(s), m = strlen(end);
    return n >= m && !strcasecmp(s + n - m, end);
}
bool is_dll_of(const char* path, const char* folder) {
    const size_t len = strlen(folder);
    return !strncasecmp(path, folder, len) && !strchr(path + len, '/') && (ends_with(path, ".dll") || ends_with(path, ".asi"));
}

struct Candidate { const char* name; const VfsFile* file; const VpDiskFile* placed; };

Status put(const Candidate& c, Image* image) {
    if (c.placed) return image_adopt(reinterpret_cast<uint8_t*>(c.placed->placed), c.placed->placed_size, &resolve_import, image);
    const Status s = image_load(reinterpret_cast<const uint8_t*>(c.file->data), c.file->size, g_room + g_room_used, g_room_size - g_room_used, &resolve_import, image);
    if (s == Status::Ok) g_room_used += (image->size + kPage - 1) & ~(kPage - 1);
    return s;
}

bool load(const Candidate& c) {
    if (g_count == kDlls) return logf("[pe][error] stage=capacity module=%s limit=%d", c.name, kDlls), false;
    Image& image = g_images[g_count];
    char* const path = g_paths[g_count];
    strcpy(path, c.name);
    for (char* p = path; *p; p++) *p = *p == '/' ? '\\' : static_cast<char>(vp_disk_letter(*p));
    const char* const name = strrchr(path, '\\') + 1;
     logf("[pe][load] stage=begin module=%s source=%s", name, c.placed ? "disk" : "memory");
    if (c.placed && !c.placed->placed) return logf("[pe][error] stage=map module=%s reason=unplaced_disk_file", name), false;
    const Status s = put(c, &image);
    if (s != Status::Ok) return logf("[pe][error] stage=image_map module=%s status=%d detail=%s", name, static_cast<int>(s), status_name(s)), false;
    if (!threads_add_image(&image)) return logf("[pe][error] stage=thread_registry module=%s reason=capacity", name), false;
    if (!module_add({name, path, image.base, image.size, &image, nullptr, false}))
        return logf("[pe][error] stage=module_registry module=%s reason=capacity", name), false;
    const uint32_t culprit = guard_add(name, &image);
    g_count++;
    if (!thread_enter(thread_game())) {
        guard_state(culprit, VP_MOD_FAILED, "game thread unavailable");
        return logf("[pe][error] stage=thread_attach module=%s reason=game_thread_unavailable", name), false;
    }
    int callbacks = 0;
    for (void* const* call = image.tls_callbacks; call && *call; call++, callbacks++)
        reinterpret_cast<MsFn<void, void*, uint32_t, void*>>(*call)(image.base, kProcessAttach, nullptr);
    const int ok = !image.entry || reinterpret_cast<MsFn<int, void*, uint32_t, void*>>(image.entry)(image.base, kProcessAttach, nullptr);
    if (!ok) {
        guard_state(culprit, VP_MOD_FAILED, "DllMain rejected attach");
        logf("[pe][error] stage=dll_entry module=%s reason=DllMain_rejected_attach", name);
    } else {
        guard_state(culprit, VP_MOD_LOADED, "");
        logf("[pe][load] stage=complete module=%s image_bytes=%u tls_callbacks=%d entrypoint=%s", name, image.size, callbacks, image.entry ? "present" : "none");
    }
    return ok != 0;
}

Candidate next_dll(const char* folder, const char* last) {
    Candidate next{};
    const auto look = [&](const Candidate& c) {
        if (!is_dll_of(c.name, folder) || (last && vp_disk_compare(c.name, last) <= 0)) return;
        if (!next.name || vp_disk_compare(c.name, next.name) < 0) next = c;
    };
    for (int i = 0; i < kVfsFiles; i++)
        if (const VfsFile& f = vfs_table()[i]; !f.removed) look({f.name, &f, nullptr});
    for (int i = 0; i < disk_count(); i++)
        if (disk_at(i)->flags & VP_DISK_DLL) look({disk_name(i), nullptr, disk_at(i)});
    return next;
}

}

static bool also_plugin(const char* name) {
    const char* const slash = strrchr(name, '/');
    const char* const leaf = slash ? slash + 1 : name;
    const auto same = [leaf](const char* other) {
        const char* const other_slash = strrchr(other, '/');
        return other_slash && !strcasecmp(other_slash + 1, leaf) &&
               (!strncasecmp(other, "plugins/", 8) || !strncasecmp(other, "packages/", 9));
    };
    for (int i = 0; i < kVfsFiles; i++)
        if (const VfsFile& file = vfs_table()[i]; !file.removed && same(file.name)) return true;
    for (int i = 0; i < disk_count(); i++)
        if ((disk_at(i)->flags & VP_DISK_DLL) && same(disk_name(i))) return true;
    return false;
}

static bool load_mod(const Candidate& c) {
    const int at = g_count;
    if (!load(c)) return false;
    if (image_export(g_images[at], "vise_plugin_init") && !also_plugin(c.name)) {
        const char* const name = strrchr(g_paths[at], '\\');
        vise_add(&g_images[at], name ? name + 1 : g_paths[at]);
    }
    return true;
}

int load_mods(uint8_t* room, size_t size) {
    if (room) g_room = room, g_room_size = size;
    disk_set_pause([] { return thread_yield(0); });
    const bool placed = pc_code_install();
    logf("[pe] funciones del juego de PC: %s", placed ? "puestas" : "sin sitio, los mods que las llamen apagaran esa parte");
    pc_show_header();
    static_assert(kTlsGame == kTlsSlots - 2, "the game TLS slot is reserved between Windows module slots");
    static_assert(tls_slot(kTlsModules - 1) == kTlsSlots - 1, "the final VISE module uses the final TLS slot");
    if (placed && thread_game()) thread_game()->tls[kTlsGame] = pc_script_install(pc_base());
    module_add({"game.exe", "game.exe", reinterpret_cast<uint8_t*>(pc_base()), pc_size(), nullptr, nullptr, false});
    module_add({"ViceHook.dll", "ViceHook.dll", &g_bases[0], 1, nullptr, vicehook_table(), false});
    /* Register VISE before mapping mods so static imports resolve to its host API. */
    if (!module_add({"vise_core.dll", "vise_core.dll", &g_vise_core_base, 1, nullptr, vise_core_table(), false}))
        logf("[pe][error] stage=vise_host_registry reason=capacity");
    if (!module_add({"vise-menu.asi", "plugins\\\\vise-menu.asi", &g_vise_menu_base, 1, nullptr, vise_menu_table(), false}))
        logf("[pe][error] stage=vise_menu_registry reason=capacity");
    for (int i = 0; i < kWindowsCount; i++)
        module_add({kWindows[i], kWindows[i], &g_bases[1 + i], 1, nullptr, nullptr, true});
    files_open_game();
    int started = 0;
    for (Candidate c = next_dll("mods/", nullptr); c.name; c = next_dll("mods/", c.name))
        started += load_mod(c);
    return started;
}

static void load_plugin(const Candidate& c) {
    const int at = g_count;
    if (load(c)) vise_add(&g_images[at], strrchr(g_paths[at], '\\') + 1);
}
static bool safe_package_plugin(const char* path, size_t size) {
    if (!path || !size || path[0] == '/' || path[0] == 92) return false;
    size_t start = 0;
    for (size_t i = 0; i <= size; i++) {
        if (i < size && path[i] != '/') {
            const unsigned char ch = static_cast<unsigned char>(path[i]);
            if (ch < 0x20 || ch == 92 || ch == ':' || ch == '"' || ch == 0) return false;
            continue;
        }
        const size_t part = i - start;
        if (!part || (part == 1 && path[start] == '.') ||
            (part == 2 && path[start] == '.' && path[start + 1] == '.')) return false;
        start = i + 1;
    }
    return size >= 4 && (!strncasecmp(path + size - 4, ".dll", 4) || !strncasecmp(path + size - 4, ".asi", 4));
}

static void load_package(const char* folder) {
    char name[kVfsName];
    if (snprintf(name, sizeof name, "%svise.mod.json", folder) >= static_cast<int>(sizeof name)) return;
    size_t size = 0;
    char* const text = vfs_load(name, &size);
    if (!text) return;
    const auto find = [](const char* from, const char* end, char c) { return from ? static_cast<const char*>(memchr(from, c, static_cast<size_t>(end - from))) : nullptr; };
    constexpr char kKey[] = "\"plugins\"";
    const char *const end = text + size, *p = nullptr;
    for (const char* s = text; s + sizeof kKey <= end && !p; s++)
        if (!memcmp(s, kKey, sizeof kKey - 1)) p = s + sizeof kKey - 1;
    const char *from = find(p, end, '['), *const close = find(from, end, ']');
    while (close && (from = find(from, close, '"'))) {
        const char* const to = find(++from, close, '"');
        if (!to) break;
        const size_t relative_size = static_cast<size_t>(to - from);
        const size_t folder_size = strlen(folder);
        if (!safe_package_plugin(from, relative_size) || relative_size >= sizeof name - folder_size) {
            logf("[pe][error] stage=package_manifest reason=invalid_plugin_path package=%s", folder);
            from = to + 1;
            continue;
        }
        memcpy(name, folder, folder_size);
        memcpy(name + folder_size, from, relative_size);
        name[folder_size + relative_size] = 0;
        const char* const leaf = strrchr(name, '/') + 1;
        char where[kVfsName] = "";
        memcpy(where, name, static_cast<size_t>(leaf - name)), where[leaf - name] = '\0';
        Candidate c = next_dll(where, nullptr);
        while (c.name && strcasecmp(c.name, name)) c = next_dll(where, c.name);
        if (c.name) load_plugin(c);
        else logf("[pe] falta %s, del paquete", name);
        from = to + 1;
    }
    free(text);
}

static void inventory_folder(const char* folder, int* count, uint64_t* bytes) {
    int at = 0;
    for (FolderItem item; folder_item(folder, &at, &item);) {
        if (item.folder || !(ends_with(item.name, ".dll") || ends_with(item.name, ".asi"))) continue;
        char path[kVfsName];
        if (snprintf(path, sizeof path, "%s/%s", folder, item.name) >= static_cast<int>(sizeof path)) continue;
        (*count)++;
        *bytes += item.size;
        logf("[inventory] %s: %llu bytes", path, static_cast<unsigned long long>(item.size));
    }
}

static void log_plugin_inventory() {
    int count = 0;
    uint64_t bytes = 0;
    inventory_folder("plugins", &count, &bytes);
    inventory_folder("mods", &count, &bytes);
    int at = 0;
    for (FolderItem item; folder_item("packages", &at, &item);) {
        if (!item.folder || item.name[0] == '.') continue;
        char folder[kVfsName];
        if (snprintf(folder, sizeof folder, "packages/%s/plugins", item.name) >= static_cast<int>(sizeof folder)) continue;
        inventory_folder(folder, &count, &bytes);
    }
    logf("[inventory] total: %d plugins, %llu bytes", count, static_cast<unsigned long long>(bytes));
}

void load_vise() {
    log_plugin_inventory();
    int found = module_find("vise_core.dll") != nullptr;
    const auto start = [&] { if (!found) {
        found = module_add({"vise_core.dll", "vise_core.dll", &g_vise_core_base, 1, nullptr, vise_core_table(), false});
        if (!found) logf("[pe][error] stage=vise_host_registry reason=capacity");
    } };
    for (Candidate c = next_dll("plugins/", nullptr); c.name; c = next_dll("plugins/", c.name)) start(), load_plugin(c);
    int at = 0;
    for (FolderItem item; folder_item("packages", &at, &item);) {
        char folder[kVfsName];
        if (!item.folder || item.name[0] == '.' || snprintf(folder, sizeof folder, "packages/%s/", item.name) >= static_cast<int>(sizeof folder)) continue;
        start(), load_package(folder);
    }
    // The VISE settings host must run even when no VISE plugins are installed.
    // Its frame registers the pause-menu Settings row and displays the empty state.
    start();
    if (!found) {
        logf("[pe][error] stage=vise_host_registry reason=capacity");
        return;
    }
    folder_add("scripts");
    vise_start();
}

void load_page_plugins() {
    constexpr char kFolder[] = "plugins/";
    constexpr size_t kLen = sizeof kFolder - 1;
    constexpr int kMost = 4;
    static uint8_t bases[1 + kMost];
    static char paths[kMost][kVfsName + 8];
    module_add({"vise_core.dll", "vise_core.dll", &bases[0], 1, nullptr, nullptr, false});
    int n = 0;
    for (int i = 0; i < kVfsFiles && n < kMost; i++) {
        const VfsFile& f = vfs_table()[i];
        if (f.removed || strncmp(f.name, kFolder, kLen) || strchr(f.name + kLen, '/') || !(ends_with(f.name, ".asi") || ends_with(f.name, ".dll"))) continue;
        strcpy(paths[n], f.name);
        paths[n][kLen - 1] = '\\';
        module_add({paths[n] + kLen, paths[n], &bases[1 + n], 1, nullptr, nullptr, false, reinterpret_cast<const uint8_t*>(f.data), f.size});
        n++;
    }
    logf("[pe] las paginas del movil las ensena la capa; complementos de VISE atendidos: %d", n);
}

}
}
