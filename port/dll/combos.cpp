#include "combos.h"

#include <stdio.h>
#include <string.h>

#include "../../host/ui/mod_profile.h"
#include "../../host/ui/pad.h"

namespace vp {
namespace modkeys {
namespace {
constexpr uint32_t kAll = 0xFFFF;
constexpr uint8_t kAfter = 2, kFull = 255;
struct Named { uint32_t button; uint16_t x; const char* name; };
constexpr Named kNamed[] = {
    {kPadPanel, 0x20, "Touch"}, {kPadL1, 0x100, "L1"}, {kPadR1, 0x200, "R1"}, {kPadL2, 0, "L2"}, {kPadR2, 0, "R2"}, {kPadL3, 0x40, "L3"}, {kPadR3, 0x80, "R3"},
    {kPadUp, 1, "Up"}, {kPadRight, 8, "Right"}, {kPadDown, 2, "Down"}, {kPadLeft, 4, "Left"}, {kPadTriangle, 0x8000, "Triangle"}, {kPadCircle, 0x2000, "Circle"},
    {kPadCross, 0x1000, "X"}, {kPadSquare, 0x4000, "Square"}, {kPadOptions, 0x10, "Options"}};

uint8_t count_down(uint8_t was, bool whole, uint32_t left) { return whole ? kAfter : left ? was : static_cast<uint8_t>(was ? was - 1 : 0); }
bool hex4(const char* p, uint32_t* out) {
    *out = 0;
    for (int i = 0; i < 4; i++) {
        const char c = p[i];
        if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'f')) return false;
        *out = *out << 4 | static_cast<uint32_t>(c <= '9' ? c - '0' : c - 'a' + 10);
    }
    return true;
}
bool read_line(const char* p, Combo* out) {
    return is_id(p) && p[16] == ' ' && hex4(p + 17, &out->from) && p[21] == ' ' && hex4(p + 22, &out->to) && p[26] == '\n' && combo_valid(*out);
}
}

bool combo_valid(const Combo& c) {
    return !((c.from | c.to) & ~kAll) && __builtin_popcount(c.from) > 1 && __builtin_popcount(c.to) > 1 && c.from != c.to;
}
void combo_text(uint32_t buttons, char* out, size_t room) {
    size_t n = 0;
    if (room) out[0] = '\0';
    for (const Named& b : kNamed) {
        if (!(buttons & b.button)) continue;
        const int did = snprintf(out + n, room - n, "%s%s", n ? "+" : "", b.name);
        if (did < 0 || static_cast<size_t>(did) >= room - n) return;
        n += static_cast<size_t>(did);
    }
}

void ComboState::frame(const Combo& c, uint32_t held) {
    if (!c.any()) return void(*this = ComboState());
    on = (held & c.to) == c.to;
    hide_to = count_down(hide_to, on, held & c.to);
    hide_from = count_down(hide_from, !on && (held & c.from) == c.from, held & c.from);
}
uint32_t ComboState::seen(const Combo& c, uint32_t pad) const {
    if (hide_to) pad &= ~c.to;
    if (hide_from) pad &= ~c.from;
    return on ? pad | c.from : pad;
}
void ComboState::seen_xinput(const Combo& c, void* gamepad) const {
    if (!on && !hide_to && !hide_from) return;
    struct { uint16_t buttons; uint8_t lt, rt; } x;
    memcpy(&x, gamepad, sizeof x);
    uint32_t pad = (x.lt ? kPadL2 : 0) | (x.rt ? kPadR2 : 0);
    for (const Named& b : kNamed) if (x.buttons & b.x) pad |= b.button;
    const uint32_t now = seen(c, pad);
    for (const Named& b : kNamed) x.buttons = static_cast<uint16_t>(now & b.button ? x.buttons | b.x : x.buttons & ~b.x);
    if ((now ^ pad) & kPadL2) x.lt = now & kPadL2 ? kFull : 0;
    if ((now ^ pad) & kPadR2) x.rt = now & kPadR2 ? kFull : 0;
    memcpy(gamepad, &x, sizeof x);
}
bool ComboState::hides(const Combo& c, uint32_t button, bool panel) const {
    const auto has = [&](uint32_t mask) { return (mask & button) && (!panel || (mask & kPadPanel)); };
    return (hide_from && has(c.from)) || (hide_to && has(c.to));
}

bool combos_verify(const char* data, size_t size) {
    if (size > kMost * kComboLine || size % kComboLine) return false;
    for (size_t at = 0; at < size; at += kComboLine) {
        Combo c;
        if (!read_line(data + at, &c)) return false;
        for (size_t i = 0; i < at; i += kComboLine) if (!memcmp(data + at, data + i, kId)) return false;
    }
    return true;
}
bool combos_find(const char* data, size_t size, const char* id, Combo* out) {
    for (size_t at = 0; at + kComboLine <= size; at += kComboLine) if (!memcmp(data + at, id, kId)) return read_line(data + at, out);
    return false;
}
size_t combos_put(const char* data, size_t size, const char* id, const Combo& c, char* out) {
    size_t n = 0;
    for (size_t at = 0; at + kComboLine <= size; at += kComboLine)
        if (memcmp(data + at, id, kId)) memcpy(out + n, data + at, kComboLine), n += kComboLine;
    if (!c.any()) return n;
    char line[kComboLine + 1];
    snprintf(line, sizeof line, "%.16s %04x %04x\n", id, static_cast<unsigned>(c.from), static_cast<unsigned>(c.to));
    return memcpy(out + n, line, kComboLine), n + kComboLine;
}

}
}
