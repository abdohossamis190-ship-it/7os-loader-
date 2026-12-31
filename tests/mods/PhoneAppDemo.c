// Minimal PE/ASI sample showing the current 7OS phone app bridge.
// Tile labels are not yet supplied by the PS5 text-lookup backend.
typedef void* HINSTANCE;
typedef unsigned long DWORD;
typedef int BOOL;
#define DLL_PROCESS_ATTACH 1u

#include "7osphoneapi.h"

#define PHONE_DEMO_ID 0x70000001u
/* Required by MSVC-compatible linkers when a freestanding DLL uses floats. */
int _fltused = 0;

static uint8_t g_icon[128u * 128u * 4u];
static int g_layer;

static void phone_demo_main(void) {
    for (uint32_t y = 0; y < 128u; ++y) {
        for (uint32_t x = 0; x < 128u; ++x) {
            const uint32_t at = (y * 128u + x) * 4u;
            g_icon[at + 0u] = (uint8_t)(24u + x);
            g_icon[at + 1u] = (uint8_t)(64u + y);
            g_icon[at + 2u] = 220u;
            g_icon[at + 3u] = 255u;
        }
    }

    const uint64_t icon = phoneAppIconAdd(g_icon);
    if (!icon || !phoneAppAdd(PHONE_DEMO_ID, icon))
        return;

    for (;;) {
        if (phoneAppPoll(PHONE_DEMO_ID) == 1) {
            // layerBegin(0) allocates a free layer on first launch; later
            // calls reopen that same layer and clear its previous contents.
            const int layer = layerBegin(g_layer);
            if (layer > 0) {
                g_layer = layer;
                drawRect(0.0f, 0.0f, 1.0f, 1.0f, 0xFF101820u);
                drawRect(0.08f, 0.12f, 0.84f, 0.20f, 0xFF2464DCu);
                drawText("7OS VISE phone test", 0.50f, 0.19f, 0.055f, 0xFFFFFFFFu, 1);
                drawText("Launch event received", 0.50f, 0.52f, 0.040f, 0xFFE6EDF3u, 1);
                layerEnd();
                phoneScreenShow(g_layer);
            }
        }

        // Returning to the home grid means the app is no longer foregrounded.
        // Clear the custom screen so it cannot cover the grid or the next app.
        if (phoneHomeFocus() != 0 || !phoneScreenOpen())
            phoneScreenShow(0);
        scriptWait(0);
    }
}

BOOL DllMain(HINSTANCE instance, DWORD reason, void* reserved) {
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
        scriptRegister(instance, phone_demo_main);
    return 1;
}
