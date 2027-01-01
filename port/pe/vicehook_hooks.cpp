#include "gone.h"
#include "pc_code.h"
#include "pcimage.h"
#include "vicehook.h"

namespace vp {
namespace pe {
namespace {

constexpr int kHooks = 8;
constexpr int kMostExpected = 64;
struct Hook { uint64_t rva, detour; int id; };
Hook g_hooks[kHooks];
int g_last_id;

int hook_install(void*, uint64_t target, uint64_t detour, uint64_t* original, const uint8_t* expected, int size) {
    if (!target || !detour || !pc_holds(target) || size < 0 || size > kMostExpected || (size && !expected)) return 0;
    for (Hook& h : g_hooks) {
        if (h.id) continue;
        const uint64_t rva = target - pc_base();
        uint64_t was = 0;
        if (pc_hook(rva, detour, &was, expected, static_cast<uint32_t>(size)) != PcHook::Ok) return 0;
        if (original) *original = was;
        return h = {rva, detour, ++g_last_id}, h.id;
    }
    return 0;
}
int hook_remove(int id) {
    for (Hook& h : g_hooks)
        if (id > 0 && h.id == id) {
            const bool off = pc_unhook(h.rva);
            return h = {}, off;
        }
    return 0;
}

const Row kRows[] = {VP_ROW_AS("hookInstall", hook_install), VP_ROW_AS("hookRemove", hook_remove)};

}

const Family kHookFamily = {table_of(kRows), nullptr, nullptr};

void hooks_forget(const Gone& g) {
    for (const Hook& h : g_hooks)
        if (h.id && g.holds(h.detour)) hook_remove(h.id);
}

}
}
