// Minimal x86-64 Windows PE DLL for validating 7OS Loader's DLL mapping
// and DllMain process-attach path. No Windows SDK or CRT imports required.

typedef void *HINSTANCE;
typedef unsigned long DWORD;
typedef int BOOL;

#define WINAPI __attribute__((stdcall))
#define DLL_PROCESS_ATTACH 1u

// Kept as an exported marker so the test DLL has a named export too.
__declspec(dllexport) unsigned long seven_os_smoke_test(void) {
    return 0x37534D4Cu; // "7SML"
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved) {
    (void)instance;
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        // Successful return is reported by the loader in its [pe] log.
        return 1;
    }
    return 1;
}
