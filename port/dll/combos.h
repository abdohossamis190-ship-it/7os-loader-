#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {
namespace modkeys {

struct Combo {
    uint32_t from = 0, to = 0;
    bool any() const { return to != 0; }
};
bool combo_valid(const Combo& c);
void combo_text(uint32_t buttons, char* out, size_t room);

struct ComboState {
    bool on = false;
    uint8_t hide_from = 0, hide_to = 0;
    void frame(const Combo& c, uint32_t held);
    uint32_t seen(const Combo& c, uint32_t pad) const;
    void seen_xinput(const Combo& c, void* gamepad) const;
    bool hides(const Combo& c, uint32_t button, bool panel) const;
};

constexpr char kComboPath[] = "vimodloader/combos.dat";
constexpr size_t kComboLine = 16 + 1 + 4 + 1 + 4 + 1;
bool combos_verify(const char* data, size_t size);
bool combos_find(const char* data, size_t size, const char* id, Combo* out);
size_t combos_put(const char* data, size_t size, const char* id, const Combo& c, char* out);

}
}
