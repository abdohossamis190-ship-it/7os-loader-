// TestModB: validates mod enumeration, identity lookup, and cross-mod exports.
#include <stdint.h>

typedef void *HINSTANCE;
typedef unsigned long DWORD;
typedef int BOOL;
#define WINAPI __attribute__((stdcall))
#define DLL_PROCESS_ATTACH 1u

__declspec(dllimport) uint32_t SevenOS_GetModCount(void);
__declspec(dllimport) uint32_t SevenOS_GetModId(uint32_t index, char *out, uint32_t capacity);
__declspec(dllimport) void *SevenOS_FindMod(const char *id);
__declspec(dllimport) void *SevenOS_GetModProcAddress(const char *id, const char *export_name);

typedef uint32_t (*TestValueFn)(void);

static int same_id(const char *a, const char *b) {
    while (*a && *b) {
        char x = *a++, y = *b++;
        if (x >= 'A' && x <= 'Z') x = (char)(x + ('a' - 'A'));
        if (y >= 'A' && y <= 'Z') y = (char)(y + ('a' - 'A'));
        if (x != y) return 0;
    }
    return *a == '\0' && *b == '\0';
}

static int verify_mod_api(void) {
    char id[64];
    int saw_a = 0, saw_b = 0;
    const uint32_t count = SevenOS_GetModCount();
    if (count < 2) return 0;

    for (uint32_t i = 0; i < count; ++i) {
        id[0] = '\0';
        if (!SevenOS_GetModId(i, id, sizeof id)) return 0;
        if (same_id(id, "TestModA")) saw_a = 1;
        if (same_id(id, "TestModB")) saw_b = 1;
    }
    if (!saw_a || !saw_b) return 0;
    if (!SevenOS_FindMod("TestModA")) return 0;

    TestValueFn value = (TestValueFn)SevenOS_GetModProcAddress(
        "TestModA", "SevenOS_TestModA_Value");
    return value && value() == 0x7A05A11Au;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved) {
    (void)instance;
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH && !verify_mod_api()) return 0;
    return 1;
}
