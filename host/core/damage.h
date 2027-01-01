#pragma once
#include <stdint.h>

#include "world.h"

namespace vp {

struct DamageGame {
    uint64_t take, may, death, clock, limbs, bullets;
    uint32_t ped_class, no_limb;
};
void damage_install(const DamageGame& game);

constexpr int kBullets = 256, kBulletLists = 2;
struct BulletLayout { uint32_t at, count, shooter, hit; };
constexpr BulletLayout kBulletLayout[kBulletLists] = {{0x0000, 0x1000, 0x2020, 0x3030}, {0x1010, 0x2010, 0x2828, 0x3838}};
constexpr uint32_t kBulletsSize = 0x4038;
struct Bullet { float at[4]; WorldRef shooter, hit; };
int damage_bullets(int list, Bullet* out, int room);

constexpr int kLimbs = 128;
struct Limbs { WorldRef ped; uint64_t bits; };
int damage_limbs(Limbs* out, int room);

constexpr uint32_t kDamageRequestSize = 0x70, kDamageLimbsAt = 0x60;
struct alignas(16) DamageRequest { uint8_t b[kDamageRequestSize]; };
DamageRequest damage_request();
bool damage_take(const WorldRef& ped, const WorldRef others[3], const DamageRequest& request);
bool damage_may(const WorldRef& ped);

uint64_t damage_death(uint32_t entity);
int32_t damage_clock();

}
