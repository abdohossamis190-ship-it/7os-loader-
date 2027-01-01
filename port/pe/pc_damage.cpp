#include "pc_damage.h"

#include <stddef.h>
#include <string.h>

#include "../../host/core/damage.h"
#include "../win32/pcimage.h"
#include "abi.h"
#include "pc_world.h"

namespace vp {
namespace pe {
namespace {

struct Row { uint64_t ped; uint8_t none[0x20]; uint64_t bits; uint8_t more[8]; };
struct Manager { uint8_t none[0x10]; const Row* rows; uint16_t count; };
static_assert(offsetof(Row, bits) == 0x28 && sizeof(Row) == 0x38 && offsetof(Manager, rows) == 0x10 && offsetof(Manager, count) == 0x18, "las heridas, como en PC");

uint64_t g_image;
Row g_rows[kLimbs];
Manager g_manager;
int32_t g_shown;
bool g_any;

void sync_limbs() {
    static Limbs limbs[kLimbs];
    const int n = damage_limbs(limbs, kLimbs);
    uint16_t kept = 0;
    for (int i = 0; i < n; i++)
        if (const uint64_t object = pc_world_seen(limbs[i].ped)) g_rows[kept++] = {object, {}, limbs[i].bits, {}};
    g_manager.count = kept;
}
void sync_bullets() {
    static Bullet bullets[kBullets];
    for (int list = 0; list < kBulletLists; list++) {
        const BulletLayout& l = kBulletLayout[list];
        const int32_t n = damage_bullets(list, bullets, kBullets);
        const auto put = [](uint32_t where, int i, const auto& v) { memcpy(reinterpret_cast<void*>(g_image + kPcBullets + where + static_cast<uint32_t>(i) * sizeof v), &v, sizeof v); };
        for (int i = 0; i < n; i++) put(l.at, i, bullets[i].at), put(l.shooter, i, pc_world_seen(bullets[i].shooter)), put(l.hit, i, pc_world_seen(bullets[i].hit));
        put(l.count, 0, n);
    }
}

void* request_new(void* request) {
    const DamageRequest first = damage_request();
    return request ? memcpy(request, &first, sizeof first) : nullptr;
}
uint8_t take(uint64_t, const void* request) {
    if (!request) return 0;
    DamageRequest r;
    memcpy(&r, request, sizeof r);
    uint32_t number[4];
    memcpy(number, r.b, sizeof number);
    WorldRef who[4] = {};
    for (int k = 0; k < 4; k++) pc_world_numbered(number[k], &who[k]);
    if (!who[0].a || !damage_take(who[0], who + 1, r)) return 0;
    return sync_limbs(), 1;
}
uint8_t may(uint64_t object) {
    WorldRef who = {};
    return pc_world_who(object, &who) && damage_may(who);
}

}

void pc_damage_install(uint64_t image) {
    g_image = image, g_any = false, g_manager = {{}, g_rows, 0};
    memset(reinterpret_cast<void*>(image + kPcBullets), 0, kBulletsSize);
    const uint64_t manager = reinterpret_cast<uint64_t>(&g_manager);
    memcpy(reinterpret_cast<void*>(image + kPcLimbs), &manager, sizeof manager);
    pc_known(kPcBullets, kBulletsSize), pc_known(kPcLimbs, sizeof manager);
}
void pc_damage_frame() {
    const int32_t now = damage_clock();
    if (!g_image || (g_any && now == g_shown)) return;
    g_any = true, g_shown = now;
    sync_bullets(), sync_limbs();
}
uint64_t pc_damage_call(PcCall which) {
    switch (which) {
    case PcCall::DeathComp: return reinterpret_cast<uint64_t>(&Ms<&damage_death>::call);
    case PcCall::GameClock: return reinterpret_cast<uint64_t>(&Ms<&damage_clock>::call);
    case PcCall::DamageRequest: return reinterpret_cast<uint64_t>(&Ms<&request_new>::call);
    case PcCall::DamageTake: return reinterpret_cast<uint64_t>(&Ms<&take>::call);
    case PcCall::DamageMay: return reinterpret_cast<uint64_t>(&Ms<&may>::call);
    default: return 0;
    }
}

}
}
