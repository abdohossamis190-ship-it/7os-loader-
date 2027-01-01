#pragma once
#include <stdint.h>

#include "../../host/ui/mod_profile.h"
#include "combos.h"
#include "mod_list.h"

namespace vp {
using KeyHandler = void (*)(uint32_t key, uint16_t repeats, uint8_t scan, int extended, int alt, int was_down, int is_up);
struct KeyRoutes;

namespace modkeys {

struct Pair { uint8_t main, extra; };
struct Owner {
    char id[kId + 1];
    bool on, shared;
    bool changed;
    Profile map, asked;
    uint8_t pressed[kPad];
    Pair held[KeyMap::kCount], released[KeyMap::kCount];
    Combo combo;
    ComboState now;
    Pair given;
    uint8_t given_pressed;
};

void start();
void start_with(const ModList& list);
Owner* of_mod(const ListedMod& mod);
Owner* of_module(const char* module);
bool save(Owner* o, const Profile& before, const Profile& after);
bool save_common(const KeyMap& map);
bool save_combo(Owner* o, const Combo& combo);

int state(Owner* o, uint32_t vk, bool spend);
uint32_t told(Owner* o, uint32_t vk, bool up);
uint32_t buttons(const Owner* o, uint32_t pad);
void pad_state(const Owner* o, void* xinput);
void claimed(Owner* o, uint32_t vk);

const KeyRoutes* routes();

}
}
