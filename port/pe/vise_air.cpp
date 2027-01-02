// The upstream Air adapter depends on game-specific AirVar/AirRow/AirChange
// declarations that are not part of this port's pinned VISE/vicehook headers.
// Keep the optional timecycle API unavailable rather than compiling against
// guessed layouts or exposing an unsafe ABI.
#include <stdint.h>
#include "vise_core.h"

namespace vp {
namespace pe {

int vise_air_table(void*, uint32_t) { return 0; }
void vise_air_frame() {}

}
}
