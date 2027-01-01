#include <stdint.h>

#include "events.h"
#include "overlay.h"
#include "watch.h"

extern "C" {
// Compatibility-only phone ABI shims. The phone feature is intentionally disabled;
// these symbols remain so the upstream VISE host blob can link without phone support.
int phoneAppAdd(uint32_t, uint64_t) { return 0; }
int phoneAppRemove(uint32_t) { return 0; }
int phoneAppShown(uint32_t) { return 0; }
int phoneHomeApps(uint32_t*, int) { return 0; }
int phoneHomeStatus(uint32_t*, uint32_t*, int) { return 0; }
int phoneHomeGeneration() { return 0; }
uint32_t phoneFocusedApp() { return 0; }
int phoneScreenOpen() { return 0; }
int phoneScreenShow(int) { return 0; }

int layerBegin(int layer) { return vp::ui::layer_begin(layer); }
void layerEnd() { vp::ui::layer_end(); }
void layerDraw(int layer, float dx, float dy) { vp::ui::layer_draw(layer, dx, dy); }
void layerFree(int layer) { vp::ui::layer_free(layer); }

int nativeWatch(uint64_t id, vp::Watcher watcher) { return vp::watch_add(id, watcher); }

int eventSubscribe(void*, const char* name, vp::EventHandler handler, void* ctx) { return vp::event_subscribe(name, handler, ctx); }
int eventUnsubscribe(int id) { return vp::event_unsubscribe(id); }
int eventEmit(const char* name, const char* json) { return vp::event_emit(name, json); }
}
