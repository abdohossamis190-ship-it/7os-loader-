#include "pc_home.h"

#include <string.h>

#include "../win32/pcimage.h"
#include "abi.h"
#include "host_api.h"
#include "host_home.h"

namespace vp {
namespace pe {
namespace {

template <class T> bool peek(uint64_t from, T* out) {
    if (!host_readable(from, sizeof(T))) return false;
    memcpy(out, reinterpret_cast<const void*>(from), sizeof(T));
    return true;
}

constexpr uint32_t kTables = 0x30, kPcTables = 0x28, kTablesSize = 0x20;
struct Tables { uint8_t bytes[kTablesSize]; };
struct Events { uint8_t before[kPcTables]; Tables tables; uint8_t after[0x38]; };
Events g_events;
const Events* g_events_at;

uint64_t events_now() {
    uint64_t events;
    if (!peek(VP_INDOORS_EVENTS, &events) || !events || !peek(events + kTables, &g_events.tables)) return 0;
    g_events_at = &g_events;
    return reinterpret_cast<uint64_t>(&g_events_at);
}

struct Cards { uint64_t items; uint32_t size, capacity, used, gap; uint64_t head, states; uint32_t mask, tail; };
struct PcCards { uint64_t items; uint32_t size, capacity, used, gap; uint64_t head, more, states; uint32_t mask, tail; };
static_assert(sizeof(Cards) == 0x30 && sizeof(PcCards) == 0x38, "almacen");
PcCards g_cards;
const PcCards* g_cards_at;

uint64_t cards_now() {
    uint64_t at;
    Cards now;
    if (!peek(VP_INDOORS_DOOR_CARDS, &at) || !at || !peek(at, &now) || now.used > now.capacity) return 0;
    g_cards = {now.items, now.size, now.capacity, now.used, 0, now.head, 0, now.states, now.mask, 0};
    g_cards_at = &g_cards;
    return reinterpret_cast<uint64_t>(&g_cards_at);
}

constexpr uint32_t kDesign = 0xE0, kNumber = 0xA0;

uint64_t lamp_of(uint32_t entity) { return reinterpret_cast<uint64_t (*)(uint32_t)>(VP_INDOORS_LAMP_OF)(entity); }
uint64_t light_of(uint64_t lamp, uint64_t light, uint8_t make) {
    uint64_t design;
    uint32_t number;
    if (!lamp || !light || !peek(light + kDesign, &design) || !design || !peek(design + kNumber, &number)) return 0;
    return reinterpret_cast<uint64_t (*)(uint64_t, uint32_t, uint8_t, uint64_t, uint64_t)>(VP_INDOORS_LIGHT_OF)(lamp, number, make, light, 0);
}

}

bool pc_home_knows(uint32_t rva) {
    switch (rva) {
    case kPcScreensCode: return VP_INDOORS_SCREENS != 0;
    case kPcEventsCode: return VP_INDOORS_EVENTS != 0;
    case kPcDoorCardsCode: return VP_INDOORS_DOOR_CARDS != 0;
    case kPcLitEntity: case kPcLampOf: case kPcLightOf: return VP_INDOORS_LAMP_OF != 0 && VP_INDOORS_LIGHT_OF != 0;
    default: return true;
    }
}
uint64_t pc_home_call(PcCall which) {
    return which == PcCall::LampOf ? reinterpret_cast<uint64_t>(&Ms<&lamp_of>::call) : which == PcCall::LightOf ? reinterpret_cast<uint64_t>(&Ms<&light_of>::call) : 0;
}
void pc_home_install() {
    if (VP_INDOORS_SCREENS) pc_shown(kPcScreens, sizeof(uint64_t), VP_INDOORS_SCREENS);
    if (VP_INDOORS_LAMPS) pc_shown(kPcLamps, kPcLampsSize, VP_INDOORS_LAMPS);
    if (VP_INDOORS_EVENTS) pc_live(kPcEvents, &events_now);
    if (VP_INDOORS_DOOR_CARDS) pc_live(kPcDoorCards, &cards_now);
}

}
}
