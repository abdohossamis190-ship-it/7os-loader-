#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../host/ui/made_images.h"

namespace vp { namespace ui {

static void* take(size_t bytes) { return malloc(bytes); }

} }

int main() {
    using namespace vp::ui;
    made_memory(take);

    const uint32_t first[] = {0xff112233u, 0xff445566u, 0xff778899u, 0xffaabbccu};
    const uint32_t second[] = {0xff010203u, 0xff040506u, 0xff070809u, 0xff0a0b0cu};

    assert(made_find_named(nullptr) == -1);
    assert(made_find_named("") == -1);
    assert(made_put_named("", first, 2, 2) == -1);

    const int id = made_put_named("auxvi.cover", first, 2, 2);
    assert(id >= kMadeFirst);
    assert(made_find_named("auxvi.cover") == id);

    Made before{};
    assert(made_find(id, &before));
    assert(before.version == 1);
    assert(before.w == 2 && before.h == 2);

    const int replaced = made_put_named("auxvi.cover", second, 2, 2);
    assert(replaced == id);
    assert(made_find_named("auxvi.cover") == id);

    Made after{};
    assert(made_find(id, &after));
    assert(after.version == 2);
    assert(after.body != before.body);

    char too_long[kMadeNameMost + 2];
    memset(too_long, 'x', sizeof too_long);
    too_long[sizeof too_long - 1] = '\0';
    assert(made_put_named(too_long, first, 2, 2) == -1);
    assert(made_find_named(too_long) == -1);
    assert(made_put_named("invalid", nullptr, 2, 2) == -1);
    assert(made_put_named("invalid", first, 0, 2) == -1);

    made_reset();
    assert(made_find_named("auxvi.cover") == -1);
    Made cleared{};
    assert(!made_find(id, &cleared));
    return 0;
}
