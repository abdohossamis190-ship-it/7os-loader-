#include <stdint.h>
#include "vise.h"
#include "7osvisephone.h"

int _fltused = 0;

/* Freestanding PE test plugin: no CRT is linked in CI. */
void* memset(void* destination, int value, size_t size) {
    unsigned char* out = (unsigned char*)destination;
    while (size--) *out++ = (unsigned char)value;
    return destination;
}


#define PHONE_APP_ID_A 0x70000021u
#define PHONE_APP_ID_B 0x70000022u

static SevenOSVisePhoneApiV1 g_phone;
static uint8_t g_icon[128u * 128u * 4u];
static uint8_t g_icon_b[128u * 128u * 4u];
static uint64_t g_icon_key;
static uint64_t g_icon_key_b;
static uint32_t g_layer;
static int g_registered;
static int g_registered_b;
static int g_app_active;
static int g_left_home;

static const char kName[] = "7OS VISE Phone Test";
static const char kVersion[] = "1.0.0";
static const char kAuthor[] = "7OS";

static void VISE_CALL phone_tick(void* user, double dt_seconds) {
    (void)user;
    (void)dt_seconds;

    if (!g_registered) {
        for (uint32_t y = 0; y < 128u; ++y) {
            for (uint32_t x = 0; x < 128u; ++x) {
                const uint32_t at = (y * 128u + x) * 4u;
                g_icon[at + 0u] = (uint8_t)(32u + x);
                g_icon[at + 1u] = (uint8_t)(48u + y);
                g_icon[at + 2u] = 220u;
                g_icon[at + 3u] = 255u;
            }
        }
        if (!g_icon_key &&
            (g_phone.icon_add(g_icon, &g_icon_key) != VISE_OK || !g_icon_key))
            return;
        if (g_phone.app_add(PHONE_APP_ID_A, g_icon_key) != VISE_OK) return;
        g_registered = 1;
    }
    if (!g_registered_b) {
        for (uint32_t y = 0; y < 128u; ++y) {
            for (uint32_t x = 0; x < 128u; ++x) {
                const uint32_t at = (y * 128u + x) * 4u;
                g_icon_b[at + 0u] = 220u;
                g_icon_b[at + 1u] = (uint8_t)(32u + y);
                g_icon_b[at + 2u] = (uint8_t)(48u + x);
                g_icon_b[at + 3u] = 255u;
            }
        }
        if (!g_icon_key_b &&
            (g_phone.icon_add(g_icon_b, &g_icon_key_b) != VISE_OK || !g_icon_key_b))
            return;
        if (g_phone.app_add(PHONE_APP_ID_B, g_icon_key_b) != VISE_OK) return;
        g_registered_b = 1;
    }

    int32_t launched = 0;
    const char* app_title = 0;
    if (g_phone.app_poll(PHONE_APP_ID_A, &launched) == VISE_OK && launched) {
        app_title = "VISE APP A";
    } else if (g_phone.app_poll(PHONE_APP_ID_B, &launched) == VISE_OK && launched) {
        app_title = "VISE APP B";
    }
    if (app_title) {
        int32_t layer = 0;
        if (g_phone.layer_begin((int32_t)g_layer, &layer) == VISE_OK) {
            const int32_t layer_id = layer;
            int32_t drawn = layer_id > 0;
            g_layer = drawn ? (uint32_t)layer_id : 0u;
            if (drawn && g_phone.draw_rect(0.0f, 0.0f, 1.0f, 1.0f, 0xFF101820u) != VISE_OK)
                drawn = 0;
            if (drawn && g_phone.draw_rect(0.08f, 0.12f, 0.84f, 0.20f, 0xFF2464DCu) != VISE_OK)
                drawn = 0;
            if (drawn && g_phone.draw_text(app_title, 0.50f, 0.19f, 0.055f, 0xFFFFFFFFu, 1) != VISE_OK)
                drawn = 0;
            if (drawn && g_phone.draw_text("Independent app launch test", 0.50f, 0.52f, 0.040f, 0xFFE6EDF3u, 1) != VISE_OK)
                drawn = 0;
            g_phone.layer_end();
            if (drawn && g_phone.screen_show(layer_id) == VISE_OK) {
                g_app_active = 1;
                g_left_home = 0;
            } else if (g_layer) {
                // A failed draw/show must not leave an unreachable layer
                // occupying one of the loader's finite layer slots.
                g_phone.layer_free((int32_t)g_layer);
                g_layer = 0;
            }
        }
    }

    if (g_app_active) {
        uint32_t home_focus = 0;
        const int focus_ok = g_phone.home_focus(&home_focus) == VISE_OK;

        // The handset closes when the selected app takes over the screen.
        // Keep the app layer alive until focus returns to a native home tile.
        // home_focus can still report the previously selected home tile on
        // the launch frame. Require observing the app-owned focus state first
        // so the new layer is not immediately closed by a stale home value.
        if (focus_ok && home_focus == 0) g_left_home = 1;
        const int returned_home = focus_ok && g_left_home && home_focus != 0;
        if (returned_home && g_phone.screen_show(0) == VISE_OK) {
            if (!g_layer || g_phone.layer_free((int32_t)g_layer) == VISE_OK) {
                g_layer = 0;
                g_app_active = 0;
                g_left_home = 0;
            }
        }
    }
}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!host || !info || !vise_host_compatible(host) || !host->register_tick || info->size < sizeof(*info))
        return VISE_ERR_INVALID_ARG;
    if (!vise_core_get_ps5_phone_api_v1(&g_phone, sizeof(g_phone)) ||
        g_phone.size < sizeof(g_phone) ||
        g_phone.version != SEVENOS_VISE_PHONE_API_VERSION ||
        !g_phone.available || !g_phone.icon_add || !g_phone.app_add ||
        !g_phone.app_poll || !g_phone.layer_begin || !g_phone.layer_end ||
        !g_phone.draw_rect || !g_phone.draw_text || !g_phone.screen_show ||
        !g_phone.home_focus || !g_phone.layer_free)
        return VISE_ERR_UNAVAILABLE;

    info->size = sizeof(*info);
    info->abi_major = VISE_ABI_MAJOR;
    info->abi_minor = VISE_ABI_MINOR;
    info->name = (vise_str_view_t){kName, sizeof(kName) - 1u};
    info->version = (vise_str_view_t){kVersion, sizeof(kVersion) - 1u};
    info->author = (vise_str_view_t){kAuthor, sizeof(kAuthor) - 1u};

    vise_handle_t tick = {0, 0};
    return host->register_tick(host->ctx, phone_tick, 0, &tick);
}
