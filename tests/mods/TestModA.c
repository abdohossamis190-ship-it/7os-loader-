// TestModA: exports one function for TestModB to discover through the 7OS Mod API.
#include <stdint.h>

typedef void *HINSTANCE;
typedef unsigned long DWORD;
typedef int BOOL;
#define WINAPI __attribute__((stdcall))
#define DLL_PROCESS_ATTACH 1u

__declspec(dllexport) uint32_t SevenOS_TestModA_Value(void) {
    return 0x7A05A11Au;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved) {
    (void)instance;
    (void)reason;
    (void)reserved;
    return 1;
}
