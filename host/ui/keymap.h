#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {

struct KeyMap {
    static constexpr unsigned kCount = 14;
    uint8_t slot[kCount] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};

    bool assign(unsigned row, unsigned button) {
        if (row >= kCount || button > kCount) return false;
        if (button)
            for (uint8_t& s : slot) if (s == button) { s = slot[row]; break; }
        slot[row] = static_cast<uint8_t>(button);
        return true;
    }
    uint64_t pack() const {
        uint64_t word = 0;
        for (unsigned i = 0; i < kCount; i++) word |= static_cast<uint64_t>(slot[i]) << (4 * i);
        return word;
    }
    static KeyMap unpack(uint64_t word) {
        KeyMap m;
        for (uint8_t& s : m.slot) s = word & 15, word >>= 4;
        return m;
    }
    bool decode(const char* text, size_t size) {
        if (!text || size != kCount) return false;
        KeyMap m;
        unsigned seen = 0;
        for (uint8_t& s : m.slot) {
            const unsigned v = static_cast<unsigned>(*text++ - 'A');
            if (v > kCount || (v && (seen & 1u << v))) return false;
            s = static_cast<uint8_t>(v), seen |= 1u << v;
        }
        return *this = m, true;
    }
    void encode(char (&out)[kCount + 1]) const {
        for (unsigned i = 0; i < kCount; i++) out[i] = static_cast<char>('A' + slot[i]);
        out[kCount] = '\0';
    }
};
constexpr char kKeyMapPath[] = "vimodloader/padkeys.dat", kKeyMapSaved[] = "vimodloader+padkeys.dat";

KeyMap pckeys_map();
void pckeys_apply(const KeyMap& map);

}
