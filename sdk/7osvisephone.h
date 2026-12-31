#pragma once
#include <stdint.h>

/*
 * 7OS PS5-specific VISE phone API.
 *
 * This is an additive extension, not the upstream vise_gameui_api_v1.
 * Obtain the table through the VISE core import
 * "vise_core_get_ps5_phone_api_v1". Callbacks use the VISE status-code values.
 * Icon input is 128x128 tightly packed RGBA8. A screen layer of zero hides
 * the custom phone screen.
 */
#if defined(_MSC_VER)
#define SEVENOS_VISE_PHONE_CALL __cdecl
#elif defined(__GNUC__) && defined(__x86_64__)
#define SEVENOS_VISE_PHONE_CALL __attribute__((ms_abi))
#else
#define SEVENOS_VISE_PHONE_CALL
#endif

#if defined(_MSC_VER)
#define SEVENOS_VISE_PHONE_IMPORT __declspec(dllimport)
#elif defined(__GNUC__) && defined(_WIN32)
#define SEVENOS_VISE_PHONE_IMPORT __attribute__((dllimport))
#else
#define SEVENOS_VISE_PHONE_IMPORT
#endif

#define SEVENOS_VISE_PHONE_API_VERSION 1u

typedef struct SevenOSVisePhoneApiV1 {
    uint32_t size;
    uint32_t version;
    uint32_t available;
    uint32_t reserved;
    int32_t (SEVENOS_VISE_PHONE_CALL *icon_add)(const uint8_t* rgba128, uint64_t* icon_key);
    int32_t (SEVENOS_VISE_PHONE_CALL *app_add)(uint32_t app_id, uint64_t icon_key);
    int32_t (SEVENOS_VISE_PHONE_CALL *app_remove)(uint32_t app_id);
    int32_t (SEVENOS_VISE_PHONE_CALL *app_poll)(uint32_t app_id, int32_t* launched);
    int32_t (SEVENOS_VISE_PHONE_CALL *app_shown)(uint32_t app_id, int32_t* shown);
    int32_t (SEVENOS_VISE_PHONE_CALL *layer_begin)(int32_t requested_layer, int32_t* actual_layer);
    int32_t (SEVENOS_VISE_PHONE_CALL *layer_end)(void);
    int32_t (SEVENOS_VISE_PHONE_CALL *layer_free)(int32_t layer_id);
    int32_t (SEVENOS_VISE_PHONE_CALL *draw_rect)(float x, float y, float width, float height, uint32_t rgba);
    int32_t (SEVENOS_VISE_PHONE_CALL *draw_text)(const char* text, float x, float y, float size, uint32_t rgba, int32_t align);
    int32_t (SEVENOS_VISE_PHONE_CALL *screen_show)(int32_t layer_id);
    int32_t (SEVENOS_VISE_PHONE_CALL *screen_open)(int32_t* open);
    int32_t (SEVENOS_VISE_PHONE_CALL *home_focus)(uint32_t* app_id);
} SevenOSVisePhoneApiV1;

/* Link against the VISE core import library (module name: vise_core.dll). */
#ifdef __cplusplus
extern "C" {
#endif
SEVENOS_VISE_PHONE_IMPORT int32_t SEVENOS_VISE_PHONE_CALL
vise_core_get_ps5_phone_api_v1(void* out_api, uint32_t api_size);
#ifdef __cplusplus
}
#endif

#undef SEVENOS_VISE_PHONE_IMPORT
#undef SEVENOS_VISE_PHONE_CALL
