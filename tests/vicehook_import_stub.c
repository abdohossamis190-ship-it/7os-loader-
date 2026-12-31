#include <stdint.h>

/* Required by MSVC-compatible linkers when floating-point code is present. */
int _fltused = 0;

/* Link-only stubs used to generate the PE import library for CI.
 * The PS5 loader resolves these imports through its ViceHook API table.
 */
void scriptRegister(void* module, void (*main)(void)) { (void)module; (void)main; }
void scriptWait(uint32_t milliseconds) { (void)milliseconds; }
uint64_t phoneAppIconAdd(const uint8_t* rgba128) { (void)rgba128; return 0; }
int phoneAppAdd(uint32_t id, uint64_t icon_key) { (void)id; (void)icon_key; return 0; }
int phoneAppPoll(uint32_t id) { (void)id; return 0; }
uint32_t phoneHomeFocus(void) { return 0; }
int phoneScreenShow(int layer_id) { (void)layer_id; return 0; }
int phoneScreenOpen(void) { return 0; }
int layerBegin(int layer_id) { (void)layer_id; return 0; }
void layerEnd(void) {}
void drawRect(float x, float y, float width, float height, uint32_t rgba) {
    (void)x; (void)y; (void)width; (void)height; (void)rgba;
}
void drawText(const char* text, float x, float y, float size, uint32_t rgba, int align) {
    (void)text; (void)x; (void)y; (void)size; (void)rgba; (void)align;
}
