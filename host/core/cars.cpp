// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#include "cars.h"

#include <string.h>

namespace vp {
namespace {

CarGame g_game;
constexpr uint32_t kNumberBits = 17;
constexpr uint32_t kNumber = (1u << kNumberBits) - 1, kKind = 31u << kNumberBits, kVehicle = 2u << kNumberBits, kStoreSize = 16;
constexpr uint16_t kNoPart = 0xFFFF;

template <class T> T at(uint64_t p) {
    T v;
    memcpy(&v, reinterpret_cast<const void*>(p), sizeof v);
    return v;
}
bool pointer(uint64_t p) { return p > 0xffff && !(p >> 47); }

}

void cars_install(const CarGame& game) { g_game = game; }

uint64_t car_part(uint32_t car, uint32_t kind) {
    if (!g_game.columns || (car & kKind) != kVehicle) return 0;
    const uint32_t columns = at<uint32_t>(g_game.columns);
    const uint64_t places = at<uint64_t>(g_game.places), stores = at<uint64_t>(g_game.stores);
    if (kind >= columns || !pointer(places) || !pointer(stores)) return 0;
    const uint16_t place = at<uint16_t>(places + (static_cast<uint64_t>(car & kNumber) * columns + kind) * 2);
    const uint64_t store = stores + static_cast<uint64_t>(kind) * kStoreSize, first = at<uint64_t>(store);
    return place == kNoPart || !pointer(first) ? 0 : first + place * at<uint64_t>(store + 8);
}

}
