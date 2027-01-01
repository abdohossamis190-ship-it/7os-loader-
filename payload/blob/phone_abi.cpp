#include <stdint.h>

#include "events.h"
#include "overlay.h"
#include "watch.h"

extern "C" {
int layerBegin(int layer) { return vp::ui::layer_begin(layer); }
void layerEnd() { vp::ui::layer_end(); }
void layerDraw(int layer, float dx, float dy) { vp::ui::layer_draw(layer, dx, dy); }
void layerFree(int layer) { vp::ui::layer_free(layer); }

int nativeWatch(uint64_t id, vp::Watcher watcher) { return vp::watch_add(id, watcher); }

int eventSubscribe(void*, const char* name, vp::EventHandler handler, void* ctx) { return vp::event_subscribe(name, handler, ctx); }
int eventUnsubscribe(int id) { return vp::event_unsubscribe(id); }
int eventEmit(const char* name, const char* json) { return vp::event_emit(name, json); }
}
