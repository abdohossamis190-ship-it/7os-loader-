#include <stdint.h>

/* Link-only stand-in. The real import is provided by 7OS at runtime. */
int vise_core_get_ps5_phone_api_v1(void* out_api, uint32_t api_size) {
    (void)out_api;
    (void)api_size;
    return 0;
}
