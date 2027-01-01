#include "damage.h"

#include <string.h>

#include "world_lists.h"

namespace vp {
namespace {

DamageGame g_game;
constexpr uint32_t kTableAt = 0x10, kCountAt = 0x18, kRow = 0x38, kBitsAt = 0x28, kMostRows = 1024;
constexpr uint32_t kWhenAt = 0x20;

template <class T> T at(uint64_t p) { T v; memcpy(&v, reinterpret_cast<const void*>(p), sizeof v); return v; }
template <class F> F* fn(uint64_t p) { return reinterpret_cast<F*>(p); }
bool pointer(uint64_t p) { return p >= 0x10000 && !(p >> 47); }

WorldRef who_is(uint64_t object) {
    WorldRef who = {};
    if (!object || (list_pool_number(Kind::Ped, object) == kNoPoolNumber && list_pool_number(Kind::Car, object) == kNoPoolNumber) || !list_name_of(object, &who)) return {};
    return who;
}

}

void damage_install(const DamageGame& game) { g_game = game; }

int damage_bullets(int list, Bullet* out, int room) {
    if (!g_game.bullets || list < 0 || list >= kBulletLists) return 0;
    const BulletLayout& l = kBulletLayout[list];
    const int32_t all = at<int32_t>(g_game.bullets + l.count);
    const int most = room < kBullets ? room : kBullets, n = all < most ? all : most;
    for (int i = 0; i < n; i++) {
        const uint64_t k = static_cast<uint64_t>(i);
        memcpy(out[i].at, reinterpret_cast<const void*>(g_game.bullets + l.at + k * 16), 16);
        out[i].shooter = who_is(at<uint64_t>(g_game.bullets + l.shooter + k * 8)), out[i].hit = who_is(at<uint64_t>(g_game.bullets + l.hit + k * 8));
    }
    return n > 0 ? n : 0;
}

int damage_limbs(Limbs* out, int room) {
    const uint64_t manager = g_game.limbs ? at<uint64_t>(g_game.limbs) : 0, table = pointer(manager) ? at<uint64_t>(manager + kTableAt) : 0;
    const uint32_t all = pointer(table) ? at<uint16_t>(manager + kCountAt) : 0;
    if (all > kMostRows) return 0;
    int n = 0;
    for (uint32_t i = 0; i < all && n < room; i++) {
        const uint64_t row = table + static_cast<uint64_t>(i) * kRow;
        const WorldRef ped = who_is(at<uint64_t>(row));
        if (ped.a) out[n++] = {ped, at<uint64_t>(row + kBitsAt)};
    }
    return n;
}

DamageRequest damage_request() {
    DamageRequest r = {};
    for (uint32_t at = 0; at < 0x10; at += 4) memcpy(r.b + at, &kNoPoolNumber, 4);
    const float nothing = __builtin_nanf("");
    for (uint32_t at = 0x30; at < 0x50; at += 4) memcpy(r.b + at, &nothing, 4);
    constexpr uint32_t kNone = ~0u;
    memcpy(r.b + 0x54, &kNone, 4), memcpy(r.b + 0x68, &g_game.no_limb, 4);
    return r;
}

bool damage_take(const WorldRef& ped, const WorldRef others[3], const DamageRequest& request) {
    const uint64_t manager = g_game.take && g_game.limbs ? at<uint64_t>(g_game.limbs) : 0, object = world_object(ped, g_game.ped_class);
    uint64_t limbs;
    memcpy(&limbs, request.b + kDamageLimbsAt, sizeof limbs);
    if (!pointer(manager) || !object || !limbs) return false;
    uint32_t number[4] = {list_pool_number(Kind::Ped, object)};
    if (number[0] == kNoPoolNumber) return false;
    for (int k = 0; k < 3; k++) {
        const uint64_t other = others[k].a ? world_object(others[k], g_game.ped_class) : 0;
        number[k + 1] = other ? list_pool_number(Kind::Ped, other) : kNoPoolNumber;
    }
    DamageRequest mine = request;
    memcpy(mine.b, number, sizeof number);
    return fn<uint8_t(uint64_t, DamageRequest*)>(g_game.take)(manager, &mine);
}
bool damage_may(const WorldRef& ped) {
    const uint64_t object = g_game.may ? world_object(ped, g_game.ped_class) : 0;
    return object && fn<uint8_t(uint64_t)>(g_game.may)(object);
}

uint64_t damage_death(uint32_t entity) {
    const uint64_t file = g_game.death && entity ? fn<uint64_t(uint32_t)>(g_game.death)(entity) : 0;
    return pointer(file) && pointer(at<uint64_t>(file + kWhenAt)) ? file : 0;
}
int32_t damage_clock() { return g_game.clock ? at<int32_t>(g_game.clock) : 0; }

}
