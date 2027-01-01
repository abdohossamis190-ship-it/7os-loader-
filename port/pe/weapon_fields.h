// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

enum WeaponBlock : uint8_t { Info, Spec, Accuracy, Clip, Mode, Shot, Ranges, Force };
enum WeaponNumber : uint8_t { Real, Count, Whole };
struct WeaponField { const char* name; WeaponBlock block; WeaponNumber type; uint16_t at; double low, high; };
constexpr int kWeaponFields = 33;
const WeaponField& weapon_field(int id);

enum class Tuned { Ok, NoGame, NoWeapon, NoPlace, NotHeld, NoRoom };
Tuned weapon_get(uint32_t weapon, int id, uint32_t* bits, bool the_games_own = false);
Tuned weapon_set(uint64_t owner, uint32_t weapon, int id, uint32_t bits);
int weapon_let_go(uint64_t owner, uint32_t weapon, int id);
struct WeaponCount { int changes, places, owners; };
WeaponCount weapon_changes();

}
}
