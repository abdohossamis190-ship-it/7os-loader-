// After the second controller patch by swagboy1612598-ux (GPL-3.0-or-later), rewritten. See THIRD-PARTY.md.
#include "second_pad.h"

#include <stddef.h>
#include <string.h>

namespace vp {
namespace {

constexpr size_t kSticks = 4, kTriggers = 8, kConnected = 0x4c, kData = 1024;

SecondPadCalls g_calls;
void (*g_say)(const char*);
bool g_busy;
int g_user = -1, g_handle = -1, g_failures;
bool g_ours;
bool g_looked, g_refused;
uint32_t g_looked_at, g_read_at;
uint64_t g_sticks;
uint32_t g_rest;
bool g_there;

void say(const char* text) { if (g_say) g_say(text); }
void publish(bool there, const SecondPad& p) {
    uint64_t sticks;
    uint32_t rest;
    memcpy(&rest, &p, sizeof rest), memcpy(&sticks, &p.lx, sizeof sticks);
    __atomic_store_n(&g_rest, rest, __ATOMIC_RELAXED), __atomic_store_n(&g_sticks, sticks, __ATOMIC_RELAXED);
    __atomic_store_n(&g_there, there, __ATOMIC_RELEASE);
}
void forget() {
    if (g_handle >= 0 && g_ours) g_calls.close(g_handle);
    g_user = g_handle = -1, g_failures = 0, g_ours = false;
    publish(false, {});
}

int second_user() {
    int first = -1;
    int32_t users[4] = {-1, -1, -1, -1};
    if (g_calls.first(&first) || g_calls.users(users)) return -1;
    for (const int32_t u : users)
        if (u == g_user && u > 0) return u;
    for (const int32_t u : users)
        if (u > 0 && u != first) return u;
    return -1;
}
void look() {
    const int user = second_user();
    if (user == g_user && (user < 0 || g_handle >= 0)) return;
    if (g_handle >= 0) say("[segundo mando] esa persona ha cerrado la sesion");
    forget();
    if (user < 0) return static_cast<void>(g_refused = false);
    int handle = g_calls.open(user, 0, 0, nullptr);
    g_ours = handle >= 0;
    if (handle < 0 && g_calls.handle) handle = g_calls.handle(user, 0, 0);
    if (handle < 0) {
        if (!g_refused) say("[segundo mando] hay otra persona, pero su mando no se deja abrir");
        return static_cast<void>(g_refused = true);
    }
    g_user = user, g_handle = handle, g_refused = false;
    say("[segundo mando] abierto");
}

int16_t stick(uint8_t v, bool flip) {
    const int at = (static_cast<int>(v) - 128) * 257 * (flip ? -1 : 1);
    return static_cast<int16_t>(at > 32767 ? 32767 : at < -32767 ? -32767 : at);
}
SecondPad told(const uint8_t* raw) {
    static constexpr struct { uint32_t sce; uint16_t x; } kMap[] = {
        {0x10, 0x0001}, {0x40, 0x0002}, {0x80, 0x0004}, {0x20, 0x0008},
        {0x8, 0x0010}, {1u << 20, 0x0020}, {0x2, 0x0040}, {0x4, 0x0080},
        {0x400, 0x0100}, {0x800, 0x0200}, {0x4000, 0x1000}, {0x2000, 0x2000}, {0x8000, 0x4000}, {0x1000, 0x8000}};
    uint32_t sce;
    memcpy(&sce, raw, sizeof sce);
    SecondPad p{};
    for (const auto& m : kMap)
        if (sce & m.sce) p.buttons = static_cast<uint16_t>(p.buttons | m.x);
    p.lx = stick(raw[kSticks], false), p.ly = stick(raw[kSticks + 1], true);
    p.rx = stick(raw[kSticks + 2], false), p.ry = stick(raw[kSticks + 3], true);
    p.lt = raw[kTriggers], p.rt = raw[kTriggers + 1];
    return p;
}
void refresh(uint32_t now) {
    if (!g_looked || now - g_looked_at >= kSecondPadLook) g_looked = true, g_looked_at = now, look();
    else if (now == g_read_at) return;
    if (g_handle < 0) return;
    g_read_at = now;
    alignas(16) uint8_t raw[kData] = {};
    if (g_calls.read(g_handle, raw)) {
        publish(false, {});
        if (++g_failures >= kSecondPadFailures) say("[segundo mando] no se deja leer: lo suelto"), forget();
        return;
    }
    g_failures = 0;
    const bool on = raw[kConnected] != 0;
    publish(on, on ? told(raw) : SecondPad{});
}

}

void second_pad_install(const SecondPadCalls& calls, void (*say_line)(const char*)) {
    const bool all = calls.read && calls.open && calls.close && calls.users && calls.first;
    g_say = say_line, g_looked = g_refused = g_ours = g_busy = false;
    g_user = g_handle = -1, g_failures = 0;
    publish(false, {});
    g_calls = all ? calls : SecondPadCalls{};
}

bool second_pad_state(uint32_t now_ms, SecondPad* out) {
    if (!g_calls.read) return false;
    if (!__atomic_exchange_n(&g_busy, true, __ATOMIC_ACQUIRE)) {
        refresh(now_ms);
        __atomic_store_n(&g_busy, false, __ATOMIC_RELEASE);
    }
    const bool there = __atomic_load_n(&g_there, __ATOMIC_ACQUIRE);
    if (!there || !out) return there;
    const uint64_t sticks = __atomic_load_n(&g_sticks, __ATOMIC_RELAXED);
    const uint32_t rest = __atomic_load_n(&g_rest, __ATOMIC_RELAXED);
    memcpy(out, &rest, sizeof rest), memcpy(&out->lx, &sticks, sizeof sticks);
    return true;
}

}
