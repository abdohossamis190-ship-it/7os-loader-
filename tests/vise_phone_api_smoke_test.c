#include <stddef.h>
#include "7osvisephone.h"

_Static_assert(offsetof(SevenOSVisePhoneApiV1, size) == 0, "size must be first");
_Static_assert(offsetof(SevenOSVisePhoneApiV1, version) == 4, "version ABI");
_Static_assert(offsetof(SevenOSVisePhoneApiV1, available) == 8, "availability ABI");
_Static_assert(offsetof(SevenOSVisePhoneApiV1, icon_add) == 16, "callback table ABI");
_Static_assert(sizeof(SevenOSVisePhoneApiV1) == 16 + 13 * sizeof(void*), "phone API v1 size");

int seven_os_vise_phone_api_smoke_test(const SevenOSVisePhoneApiV1* api) {
    return api && api->size >= sizeof(*api) &&
           api->version == SEVENOS_VISE_PHONE_API_VERSION && api->available &&
           api->icon_add && api->app_add && api->app_remove && api->app_poll &&
           api->app_shown && api->layer_begin && api->layer_end && api->layer_free &&\n           api->draw_rect && api->draw_text && api->screen_show && api->screen_open && api->home_focus;
}
