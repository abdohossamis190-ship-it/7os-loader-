#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "keymap.h"

namespace vp {
namespace modkeys {

constexpr unsigned kPad = 256, kWidth = kPad + KeyMap::kCount, kSame = 15, kId = 16;
constexpr size_t kRecord = kId + kWidth + 1, kMost = 256;
constexpr char kPath[] = "vimodloader/modkeys.dat", kSaved[] = "vimodloader+modkeys.dat";
constexpr char kAskedPath[] = "vimodloader/askedkeys.dat", kAskedSaved[] = "vimodloader+askedkeys.dat";
constexpr uint8_t kBase[KeyMap::kCount] = {0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B, 0x2D, 0x24};

inline bool valid(unsigned k) {
    if (k >= kPad) return k < kWidth;
    return k >= 8 && k < 0xFF && !(k >= 0x10 && k <= 0x12) && !(k >= 0x5B && k <= 0x5D) && !(k >= 0xA0 && k <= 0xA5) && !(k >= 0xC3 && k <= 0xDA) && k != 0xE7;
}
inline void id_of(const char* key, bool usb, char (&out)[kId + 1]) {
    uint64_t h = 14695981039346656037ull ^ static_cast<uint64_t>(usb);
    for (; *key; key++) h = (h ^ static_cast<uint8_t>(*key >= 'A' && *key <= 'Z' ? *key + 32 : *key)) * 1099511628211ull;
    for (unsigned i = kId; i; i--, h >>= 4) out[i - 1] = "0123456789abcdef"[h & 15];
    out[kId] = '\0';
}
inline bool is_id(const char* p) {
    for (unsigned i = 0; i < kId; i++)
        if (!(p[i] >= 'a' && p[i] <= 'f') && !(p[i] >= '0' && p[i] <= '9')) return false;
    return true;
}

struct Profile {
    char code[kWidth];

    Profile() { reset(); }
    void reset() { memset(code, 'A' + kSame, kWidth); }
    bool empty() const {
        for (const char c : code) if (c != 'A' + kSame) return false;
        return true;
    }
    unsigned direct(unsigned k) const { return static_cast<unsigned>(code[k] - 'A'); }
    static bool check(const char* text, bool asked = false) {
        unsigned used = 0;
        for (unsigned k = 0; k < kWidth; k++) {
            if (k == kPad) used = 0;
            const unsigned v = static_cast<unsigned>(text[k] - 'A');
            if (v == kSame) continue;
            if (!valid(k) || v > KeyMap::kCount || (asked && v) || (v && (used & 1u << v))) return false;
            used |= 1u << v;
        }
        return true;
    }
    unsigned slot(unsigned k, const KeyMap& all) const {
        if (!valid(k)) return 0;
        if (direct(k) != kSame) return direct(k);
        unsigned v = 0;
        if (k >= kPad) v = k - kPad + 1;
        else for (unsigned i = 0; i < KeyMap::kCount; i++) if (kBase[i] == k) v = all.slot[i];
        for (unsigned i = first(k); v && i < last(k); i++) if (direct(i) == v) return 0;
        return v;
    }
    bool set(unsigned k, unsigned v, const KeyMap& all) {
        if (!valid(k) || v > KeyMap::kCount) return false;
        const unsigned old = slot(k, all);
        if (v && v != old)
            for (unsigned i = first(k); i < last(k); i++)
                if (i != k && valid(i) && slot(i, all) == v) { code[i] = static_cast<char>('A' + old); break; }
        code[k] = static_cast<char>('A' + v);
        return true;
    }

private:
    static unsigned first(unsigned k) { return k >= kPad ? kPad : 0; }
    static unsigned last(unsigned k) { return k >= kPad ? kWidth : kPad; }
};

inline bool verify(const char* data, size_t size, bool asked = false) {
    if (!size) return true;
    if (!data || size > kMost * kRecord || size % kRecord) return false;
    for (size_t at = 0; at < size; at += kRecord) {
        if (data[at + kRecord - 1] != '\n' || !is_id(data + at) || !Profile::check(data + at + kId, asked)) return false;
        for (size_t i = 0; i < at; i += kRecord) if (!memcmp(data + at, data + i, kId)) return false;
    }
    return true;
}
inline size_t locate(const char* data, size_t size, const char* id) {
    for (size_t at = 0; at + kRecord <= size; at += kRecord) if (!memcmp(data + at, id, kId)) return at;
    return size;
}
inline void encode(char* at, const char* id, const Profile& p) { memcpy(at, id, kId), memcpy(at + kId, p.code, kWidth), at[kRecord - 1] = '\n'; }

}
}
