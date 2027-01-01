#include "vise_core.h"
#include "vise_menu.h"
#include "../../sdk/7osvisephone.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "host_api.h"
#include "pc_code.h"
#include "pcimage.h"
#include "vise_natives.h"
#include "win.h"

namespace vp {
namespace pe {
const Table* vicehook_table();
void* vicehook_row(const char* name) { return find_row(*vicehook_table(), name); }

namespace {
constexpr int kPlugins = 32, kSlots = 160;
constexpr uint32_t kNativeReturns = 2;
constexpr size_t kTabNameMost = 128;
constexpr double kWaitMost = 60000;
constexpr int kQueueMost = 256;
constexpr size_t kQueueBytesMost = 1u << 20;
constexpr int kPluginSlotsMost = 32;
constexpr int kPluginQueueMost = 32;
constexpr size_t kPluginQueueBytesMost = 1u << 18;

enum class State : uint8_t { Starting, Running, Stopped };
struct Plugin {
    vise_host_api_v1 host;
    const Image* image;
    const char* name;
    State state;
    uint32_t queued_events;
    size_t queued_bytes;
    uint32_t slow_callbacks;
    uint32_t last_slow_log_ms;
};
enum class Use : uint8_t { None, Tick, Ui, Event, Script, Hud, Key, Hook };
struct Slot {
    Use use;
    uint32_t generation;
    Plugin* owner;
    void* fn;
    void* user;
    uint32_t last_ms;
    bool started;
    char name[VISE_EVENT_MAX_NAME_BYTES + 1];
};
struct Queued {
    Queued* next;
    Plugin* owner;
    const Plugin* skip;
    size_t name_size, payload_size;
    char text[1];
};
struct Line { uint64_t sequence; vise_log_level_t level; size_t size; char* text; };

Plugin g_plugins[kPlugins];
int g_plugin_count;
bool g_start_requested;
Slot g_slots[kSlots];
Queued *g_queue, **g_queue_end = &g_queue;
int g_queued;
size_t g_queue_bytes;
Line g_lines[VISE_LOG_HISTORY_LINES];
uint64_t g_line_count;
int g_natives_off;
bool g_menu_open;
uint64_t g_frames;
uint32_t g_watching;
bool g_in_turn;
struct Fiber { uint32_t slot, generation; };
Fiber* g_fiber;

struct Turn_ {
    const bool before = g_in_turn;
    Turn_() { g_in_turn = true; }
    ~Turn_() { g_in_turn = before; }
};
struct NoNatives {
    NoNatives() { g_natives_off++; }
    ~NoNatives() { g_natives_off--; }
};

bool alive(const Plugin* p) { return p->state != State::Stopped; }
void note_callback_time(Plugin* p, const char* kind, uint32_t began) {
    const uint32_t now = clock_ms();
    const uint32_t elapsed = now - began;
    if (!p || elapsed < 50) return;
    p->slow_callbacks++;
    if (!p->last_slow_log_ms || now - p->last_slow_log_ms >= 1000) {
        p->last_slow_log_ms = now ? now : 1;
        logf("[vise][warning] slow_callback plugin=%s kind=%s elapsed_ms=%u slow_count=%u",
             p->name ? p->name : "(unnamed)", kind, elapsed, p->slow_callbacks);
    }
}

void remember(vise_log_level_t level, const char* text, size_t size) {
    if (size > VISE_LOG_HISTORY_LINE_BYTES) size = VISE_LOG_HISTORY_LINE_BYTES;
    Line& l = g_lines[g_line_count % VISE_LOG_HISTORY_LINES];
    free(l.text);
    l = {++g_line_count, level, size, static_cast<char*>(malloc(size + 1))};
    if (!l.text) l.size = 0;
    else memcpy(l.text, text, size), l.text[size] = '\0';
}
void say(vise_log_level_t level, const char* text, size_t size) {
    static const char* const kNames[] = {"trace", "debug", "info", "aviso", "error"};
    remember(level, text, size);
    logf("[vise] %s: %.*s", kNames[level], static_cast<int>(size > 900 ? 900 : size), text);
}
VISE_CALL void host_log_line(void*, vise_log_level_t level, vise_str_view_t m) {
    if ((!m.data && m.len) || level < VISE_LOG_TRACE || level > VISE_LOG_ERROR) return;
    say(level, m.data ? m.data : "", m.len);
}
VISE_CALL vise_status_t read_log(void* ctx, uint64_t after, vise_log_line_fn fn, void* user, uint64_t* last) {
    if (last) *last = after;
    if (!ctx || !fn) return VISE_ERR_INVALID_ARG;
    const uint64_t end = g_line_count;
    uint64_t at = end > VISE_LOG_HISTORY_LINES ? end - VISE_LOG_HISTORY_LINES : 0;
    if (at < after) at = after;
    for (; at < end; at++) {
        const Line& l = g_lines[at % VISE_LOG_HISTORY_LINES];
        if (l.sequence != at + 1) continue;
        fn(user, l.sequence, l.level, {l.text, l.size});
        if (last) *last = at + 1;
    }
    return VISE_OK;
}

vise_status_t add(void* ctx, Use use, void* fn, void* user, vise_handle_t* out, Slot** made = nullptr) {
    if (!ctx || !fn || !out || !alive(static_cast<Plugin*>(ctx))) return VISE_ERR_UNAVAILABLE;
    int owned = 0;
    for (const Slot& slot : g_slots) if (slot.use != Use::None && slot.owner == ctx) ++owned;
    if (owned >= kPluginSlotsMost) return VISE_ERR_OUT_OF_MEMORY;
    for (Slot& s : g_slots) {
        if (s.use != Use::None) continue;
        const uint32_t generation = s.generation + 1;
        s = {};
        s.use = use, s.generation = generation ? generation : 1, s.owner = static_cast<Plugin*>(ctx), s.fn = fn, s.user = user;
        *out = {static_cast<uint32_t>(&s - g_slots) + 1, s.generation};
        if (made) *made = &s;
        return VISE_OK;
    }
    return VISE_ERR_OUT_OF_MEMORY;
}
Slot* find(const void* ctx, Use use, vise_handle_t h) {
    if (h.id < 1 || h.id > kSlots) return nullptr;
    Slot& s = g_slots[h.id - 1];
    return s.use == use && s.generation == h.generation && s.owner == ctx ? &s : nullptr;
}
vise_status_t drop(void* ctx, Use use, vise_handle_t h) {
    if (!ctx) return VISE_ERR_INVALID_ARG;
    Slot* const s = find(ctx, use, h);
    if (!s) return VISE_ERR_NOT_FOUND;
    s->use = Use::None;
    return VISE_OK;
}
vise_status_t start(void* ctx, const void* fn, vise_handle_t* out) {
    if (out) *out = {};
    if (!ctx || !fn || !out) return VISE_ERR_INVALID_ARG;
    return alive(static_cast<Plugin*>(ctx)) ? VISE_OK : VISE_ERR_UNAVAILABLE;
}
template <class F> VISE_CALL vise_status_t register_plain(void* ctx, F fn, void* user, vise_handle_t* out, Use use) {
    const vise_status_t s = start(ctx, reinterpret_cast<const void*>(fn), out);
    return s == VISE_OK ? add(ctx, use, reinterpret_cast<void*>(fn), user, out) : s;
}
VISE_CALL vise_status_t register_tick(void* ctx, vise_tick_fn fn, void* user, vise_handle_t* out) { return register_plain(ctx, fn, user, out, Use::Tick); }
VISE_CALL vise_status_t unregister_tick(void* ctx, vise_handle_t h) { return drop(ctx, Use::Tick, h); }
VISE_CALL vise_status_t register_hud(void* ctx, vise_hud_fn fn, void* user, vise_handle_t* out) { return register_plain(ctx, fn, user, out, Use::Hud); }
VISE_CALL vise_status_t unregister_hud(void* ctx, vise_handle_t h) { return drop(ctx, Use::Hud, h); }
VISE_CALL vise_status_t register_key(void* ctx, vise_key_fn fn, void* user, vise_handle_t* out) { return register_plain(ctx, fn, user, out, Use::Key); }
VISE_CALL vise_status_t unregister_key(void* ctx, vise_handle_t h) { return drop(ctx, Use::Key, h); }
VISE_CALL vise_status_t register_ui(void* ctx, vise_str_view_t tab, vise_ui_fn fn, void* user, vise_handle_t* out) {
    const vise_status_t s = start(ctx, reinterpret_cast<const void*>(fn), out);
    if (s != VISE_OK) return s;
    if (!tab.data || !tab.len || tab.len > kTabNameMost) return VISE_ERR_INVALID_ARG;
    return add(ctx, Use::Ui, reinterpret_cast<void*>(fn), user, out);
}
VISE_CALL vise_status_t unregister_ui(void* ctx, vise_handle_t h) { return drop(ctx, Use::Ui, h); }

VISE_CALL vise_status_t query_capability(void* ctx, vise_str_view_t name, int32_t* out) {
    if (out) *out = 0;
    if (!ctx || !out || (!name.data && name.len)) return VISE_ERR_INVALID_ARG;
    static const char* const kHave[] = {"script_tick", "events", "keyboard", "fibers", "overlay", "overlay_draw", "natives", "target_image", "log_read", "hooks"};
    for (const char* const have : kHave) *out |= strlen(have) == name.len && !memcmp(have, name.data, name.len);
    return VISE_OK;
}

bool good_call(const vise_native_ctx_v1* c) { return c && c->size >= sizeof *c && c->arg_count <= VISE_NATIVE_MAX_ARGS && !c->flags; }
bool natives_allowed(const void* ctx) { return static_cast<const Plugin*>(ctx)->state == State::Running && g_in_turn && !g_natives_off; }
VISE_CALL vise_status_t invoke_native(void* ctx, uint64_t id, vise_native_ctx_v1* c) {
    if (!ctx || !good_call(c) || !id) return VISE_ERR_INVALID_ARG;
    if (!natives_allowed(ctx)) return VISE_ERR_UNAVAILABLE;
    static const auto exists = vicehook_fn<int, uint64_t>("nativeExists");
    static const auto init = vicehook_fn<void, uint64_t>("nativeInit"), push = vicehook_fn<void, uint64_t>("nativePush64");
    static const auto call = vicehook_fn<uint64_t*>("nativeCall");
    memset(c->returns, 0, sizeof c->returns);
    c->return_count = 0;
    vise_status_t own;
    if (vise_own_call(id, c, &own)) return own;
    if (!exists(id)) return VISE_ERR_NOT_FOUND;
    init(id);
    for (uint32_t i = 0; i < c->arg_count; i++) push(c->args[i]);
    const uint64_t* const r = call();
    if (!r) return VISE_ERR_UNAVAILABLE;
    memcpy(c->returns, r, kNativeReturns * sizeof *r);
    c->return_count = VISE_NATIVE_MAX_RETURNS;
    return VISE_OK;
}
VISE_CALL vise_status_t invoke_interface(void* ctx, uint32_t type, uint32_t, vise_native_ctx_v1* c) {
    if (!ctx || !good_call(c) || !type) return VISE_ERR_INVALID_ARG;
    memset(c->returns, 0, sizeof c->returns);
    c->return_count = 0;
    return VISE_ERR_NOT_FOUND;
}
VISE_CALL vise_status_t resolve_native_name(void* ctx, vise_str_view_t name, uint64_t* out) {
    if (out) *out = 0;
    if (!ctx || !out || !name.data || !name.len) return VISE_ERR_INVALID_ARG;
    if ((*out = vise_own_id(name)) != 0) return VISE_OK;
    uint64_t h = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < name.len; i++) h = (h ^ static_cast<uint8_t>(name.data[i])) * 0x100000001b3ull;
    int lo = 0, hi = vp_vise_native_count;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (vp_vise_natives[mid].name < h) lo = mid + 1;
        else hi = mid;
    }
    if (lo == vp_vise_native_count || vp_vise_natives[lo].name != h) return VISE_ERR_NOT_FOUND;
    *out = vp_vise_natives[lo].id;
    return VISE_OK;
}

VISE_CALL vise_status_t is_menu_open(void* ctx, int32_t* out) {
    if (out) *out = 0;
    if (!ctx || !out) return VISE_ERR_INVALID_ARG;
    *out = host_menu_open() || g_menu_open;
    return VISE_OK;
}
VISE_CALL vise_status_t target_image(void* ctx, vise_target_image_info_v1* out) {
    if (!ctx || !out || out->size < sizeof *out) return VISE_ERR_INVALID_ARG;
    static constexpr char kBuild[] = "1.0.2.1";
    out->coff_timestamp = kPcBuild, out->base_address = pc_base(), out->image_size = pc_size(), out->build = {kBuild, sizeof kBuild - 1};
    return VISE_OK;
}

bool good_name(vise_str_view_t n, bool all) {
    if (!n.data || !n.len || n.len > VISE_EVENT_MAX_NAME_BYTES || memchr(n.data, 0, n.len)) return false;
    return all || n.len != 1 || *n.data != '*';
}
VISE_CALL vise_status_t subscribe_event(void* ctx, vise_str_view_t name, vise_event_fn fn, void* user, vise_handle_t* out) {
    const vise_status_t s = start(ctx, reinterpret_cast<const void*>(fn), out);
    if (s != VISE_OK) return s;
    if (!good_name(name, true)) return VISE_ERR_INVALID_ARG;
    Slot* slot;
    const vise_status_t added = add(ctx, Use::Event, reinterpret_cast<void*>(fn), user, out, &slot);
    if (added == VISE_OK) memcpy(slot->name, name.data, name.len), slot->name[name.len] = '\0';
    return added;
}
VISE_CALL vise_status_t unsubscribe_event(void* ctx, vise_handle_t h) { return drop(ctx, Use::Event, h); }
void deliver(vise_str_view_t name, vise_str_view_t payload, const Plugin* skip) {
    const Turn_ turn;
    bool wants[kSlots];
    uint32_t generation[kSlots];
    for (int i = 0; i < kSlots; i++) {
        const Slot& s = g_slots[i];
        generation[i] = s.generation;
        wants[i] = s.use == Use::Event && s.owner != skip && ((s.name[0] == '*' && !s.name[1]) || (strlen(s.name) == name.len && !memcmp(s.name, name.data, name.len)));
    }
    for (int i = 0; i < kSlots; i++) {
        const Slot& s = g_slots[i];
        if (wants[i] && s.use == Use::Event && s.generation == generation[i] && alive(s.owner)) {
            Plugin* const owner = s.owner;
            const vise_event_fn fn = reinterpret_cast<vise_event_fn>(s.fn);
            void* const user = s.user;
            const uint32_t began = clock_ms();
            fn(user, name, payload);
            note_callback_time(owner, "event", began);
        }
    }
}
VISE_CALL vise_status_t emit_event(void* ctx, vise_str_view_t name, vise_str_view_t payload, uint32_t flags) {
    constexpr uint32_t kFlags = VISE_EVENT_EMIT_DEFERRED | VISE_EVENT_EMIT_EXCLUDE_SELF;
    if (!ctx || !alive(static_cast<Plugin*>(ctx))) return VISE_ERR_UNAVAILABLE;
    if (!good_name(name, false) || (!payload.data && payload.len) || payload.len > VISE_EVENT_MAX_PAYLOAD_BYTES || (flags & ~kFlags)) return VISE_ERR_INVALID_ARG;
    if (payload.len && memchr(payload.data, 0, payload.len)) return VISE_ERR_INVALID_ARG;
    const Plugin* const skip = flags & VISE_EVENT_EMIT_EXCLUDE_SELF ? static_cast<Plugin*>(ctx) : nullptr;
    if (g_in_turn && !g_natives_off && !(flags & VISE_EVENT_EMIT_DEFERRED)) return deliver(name, payload, skip), VISE_OK;
    Plugin* const owner = static_cast<Plugin*>(ctx);
    const size_t bytes = sizeof(Queued) + name.len + payload.len;
    if (g_queued >= kQueueMost || bytes > kQueueBytesMost - g_queue_bytes ||
        owner->queued_events >= kPluginQueueMost || bytes > kPluginQueueBytesMost - owner->queued_bytes)
        return VISE_ERR_OUT_OF_MEMORY;
    Queued* const q = static_cast<Queued*>(malloc(bytes));
    if (!q) return VISE_ERR_OUT_OF_MEMORY;
    q->next = nullptr, q->owner = owner, q->skip = skip, q->name_size = name.len, q->payload_size = payload.len;
    memcpy(q->text, name.data, name.len);
    if (payload.len) memcpy(q->text + name.len, payload.data, payload.len);
    *g_queue_end = q, g_queue_end = &q->next, g_queued++, g_queue_bytes += bytes;
    owner->queued_events++, owner->queued_bytes += bytes;
    return VISE_OK;
}
void deliver_queued() {
    for (int left = g_queued; left > 0; left--) {
        Queued* const q = g_queue;
        g_queue = q->next, g_queued--;
        const size_t bytes = sizeof(Queued) + q->name_size + q->payload_size;
        g_queue_bytes -= bytes;
        if (q->owner->queued_events) q->owner->queued_events--;
        if (q->owner->queued_bytes >= bytes) q->owner->queued_bytes -= bytes;
        if (!g_queue) g_queue_end = &g_queue;
        if (alive(q->owner)) deliver({q->text, q->name_size}, {q->payload_size ? q->text + q->name_size : nullptr, q->payload_size}, q->skip);
        free(q);
    }
}

void run_fiber() {
    for (Slot& s : g_slots) {
        if (s.use != Use::Script || s.started) continue;
        s.started = true;
        Fiber me{static_cast<uint32_t>(&s - g_slots), s.generation};
        if (!thread_enter(thread_game())) return;
        while (s.use == Use::Script && s.generation == me.generation && s.owner->state == State::Starting) thread_yield(0);
        if (s.use != Use::Script || s.generation != me.generation) return;
        g_fiber = &me;
        {
            const Turn_ turn;
            reinterpret_cast<vise_script_fn>(s.fn)(s.user);
        }
        g_fiber = nullptr;
        if (s.use == Use::Script && s.generation == me.generation) s.use = Use::None;
        return;
    }
}
VISE_CALL vise_status_t register_script(void* ctx, vise_script_fn fn, void* user, vise_handle_t* out) {
    const vise_status_t s = register_plain(ctx, fn, user, out, Use::Script);
    if (s != VISE_OK || host_start_script(&run_fiber)) return s;
    drop(ctx, Use::Script, *out);
    *out = {};
    return VISE_ERR_OUT_OF_MEMORY;
}
VISE_CALL vise_status_t unregister_script(void* ctx, vise_handle_t h) { return drop(ctx, Use::Script, h); }
VISE_CALL vise_status_t script_wait(void* ctx, double ms) {
    if (!ctx || !(ms >= 0 && ms <= kWaitMost)) return VISE_ERR_INVALID_ARG;
    Fiber* const me = g_fiber;
    if (!me) return VISE_ERR_UNAVAILABLE;
    const bool turn = g_in_turn;
    g_fiber = nullptr, g_in_turn = false;
    thread_yield(static_cast<uint32_t>(ms + 0.999));
    while (g_slots[me->slot].generation != me->generation || g_slots[me->slot].use != Use::Script) thread_yield(kForever / 2);
    g_fiber = me, g_in_turn = turn;
    return VISE_OK;
}

VISE_CALL vise_status_t register_pause_entry(void* ctx, const vise_pause_entry_desc_v1* d, vise_handle_t* out) {
    if (out) *out = {};
    if (!ctx || !d || !out || d->size < VISE_PAUSE_ENTRY_DESC_V15_SIZE || !d->on_select || !d->label.data || !d->label.len || d->label.len > VISE_PAUSE_ENTRY_MAX_LABEL_BYTES) return VISE_ERR_INVALID_ARG;
    return VISE_ERR_NOT_SUPPORTED;
}
VISE_CALL vise_status_t no_pause_entry(void* ctx, vise_handle_t) { return ctx ? VISE_ERR_NOT_FOUND : VISE_ERR_INVALID_ARG; }
VISE_CALL vise_status_t no_pause_page(void* ctx, vise_handle_t, int32_t) { return ctx ? VISE_ERR_NOT_FOUND : VISE_ERR_INVALID_ARG; }

void unhook(Slot* s) { pc_unhook(reinterpret_cast<uint64_t>(s->user)), s->use = Use::None; }
VISE_CALL vise_status_t register_hook(void* ctx, const vise_hook_desc_v1* d, vise_handle_t* out) {
    if (out) *out = {};
    if (!ctx || !d || !out || d->size < sizeof *d || d->flags || d->reserved || !d->detour || d->expected_len > VISE_HOOK_MAX_EXPECTED_BYTES || (d->expected_len && !d->expected)) return VISE_ERR_INVALID_ARG;
    if (!alive(static_cast<Plugin*>(ctx))) return VISE_ERR_UNAVAILABLE;
    const vise_status_t room = add(ctx, Use::Hook, d->detour, reinterpret_cast<void*>(d->target_rva), out);
    if (room != VISE_OK) return room;
    uint64_t was = 0;
    const PcHook r = pc_hook(d->target_rva, reinterpret_cast<uint64_t>(d->detour), &was, d->expected, d->expected_len);
    const bool ok = r == PcHook::Ok;
    logf("[vise] %s %s la funcion 0x%llx del juego de PC%s", static_cast<Plugin*>(ctx)->name, ok ? "se engancha a" : "quiere engancharse a", static_cast<unsigned long long>(d->target_rva),
         ok ? "" : r == PcHook::Unknown ? ": aqui no se puede" : r == PcHook::Taken ? ": ya la tiene otro" : ": no es la que espera");
    if (ok) return d->original ? (*d->original = reinterpret_cast<void*>(was), VISE_OK) : VISE_OK;
    drop(ctx, Use::Hook, *out), *out = {};
    return r == PcHook::Unknown ? VISE_ERR_NOT_SUPPORTED : r == PcHook::Taken ? VISE_ERR_ALREADY_REGISTERED : VISE_ERR_NOT_FOUND;
}
VISE_CALL vise_status_t unregister_hook(void* ctx, vise_handle_t h) {
    if (!ctx) return VISE_ERR_INVALID_ARG;
    Slot* const s = find(ctx, Use::Hook, h);
    return s ? (unhook(s), VISE_OK) : VISE_ERR_NOT_FOUND;
}

const vise_host_api_v1 kHost = {sizeof(vise_host_api_v1), VISE_ABI_MAJOR, VISE_ABI_MINOR, nullptr, host_log_line, register_tick, unregister_tick, query_capability,
                                register_ui, unregister_ui, invoke_native, invoke_interface, resolve_native_name, is_menu_open, target_image, subscribe_event,
                                unsubscribe_event, emit_event, register_script, unregister_script, script_wait, register_hud, unregister_hud, register_key, unregister_key,
                                register_pause_entry, no_pause_entry, no_pause_page, no_pause_entry, register_hook, unregister_hook, read_log};

void on_key(uint32_t vk, uint16_t, uint8_t, int, int alt, int was_down, int is_up) {
    const NoNatives off;
    const uint32_t mods = (alt ? VISE_KEY_MOD_ALT : 0u) | (was_down && !is_up ? VISE_KEY_MOD_REPEAT : 0u);
    uint32_t generation[kSlots];
    for (int i = 0; i < kSlots; i++) generation[i] = g_slots[i].generation;
    for (int i = 0; i < kSlots; i++) {
        Slot& s = g_slots[i];
        if (s.use == Use::Key && s.generation == generation[i] && s.owner->state == State::Running) {
            Plugin* const owner = s.owner;
            const vise_key_fn fn = reinterpret_cast<vise_key_fn>(s.fn);
            void* const user = s.user;
            const uint32_t began = clock_ms();
            fn(user, vk, !is_up, mods);
            note_callback_time(owner, "key", began);
        }
    }
}
template <class F> F luau_export(const char* name) {
    for (int i = 0; i < g_plugin_count; i++)
        if (alive(&g_plugins[i]))
            if (void* const f = image_export(*g_plugins[i].image, name)) return reinterpret_cast<F>(f);
    return nullptr;
}
void ticks() {
    const Turn_ turn;
    const uint32_t now = clock_ms();
    uint32_t generation[kSlots];
    for (int i = 0; i < kSlots; i++) generation[i] = g_slots[i].generation;
    for (int i = 0; i < kSlots; i++) {
        Slot& s = g_slots[i];
        if (s.use != Use::Tick || s.generation != generation[i] || s.owner->state != State::Running) continue;
        const double dt = s.last_ms ? (now - s.last_ms) / 1000.0 : 0.0;
        s.last_ms = now ? now : 1;
        Plugin* const owner = s.owner;
        const vise_tick_fn fn = reinterpret_cast<vise_tick_fn>(s.fn);
        void* const user = s.user;
        const uint32_t began = clock_ms();
        fn(user, dt);
        note_callback_time(owner, "tick", began);
    }
}
void hud(MsFn<vise_status_t, int> luau_ui) {
    const NoNatives off;
    uint32_t generation[kSlots];
    for (int i = 0; i < kSlots; i++) generation[i] = g_slots[i].generation;
    for (int i = 0; i < kSlots; i++) {
        Slot& s = g_slots[i];
        if (s.use != Use::Hud || s.generation != generation[i] || s.owner->state != State::Running) continue;
        Plugin* const owner = s.owner;
        const vise_hud_fn fn = reinterpret_cast<vise_hud_fn>(s.fn);
        void* const user = s.user;
        const uint32_t began = clock_ms();
        fn(user, vise_draw_begin());
        note_callback_time(owner, "hud", began);
    }
    if (luau_ui) vise_draw_begin(), luau_ui(0);
}

bool init(Plugin& p) {
    using Entry = MsFn<vise_status_t, const vise_host_api_v1*, vise_plugin_info_v1*>;
    logf("[vise] plugin init begin: %s", p.name ? p.name : "(unnamed)");
    const Entry entry = reinterpret_cast<Entry>(image_export(*p.image, "vise_plugin_init"));
    if (!entry) return logf("[vise] plugin init failed: %s: missing vise_plugin_init export", p.name), false;
    p.host = kHost;
    p.host.ctx = &p;
    vise_plugin_info_v1 info{};
    info.size = sizeof info;
    const vise_status_t s = entry(&p.host, &info);
    if (s != VISE_OK) return logf("[vise] plugin init failed: %s: status=%s", p.name, vise_status_name(s)), false;
    if (info.size < sizeof info || info.abi_major != VISE_ABI_MAJOR ||
        !info.name.data || !info.name.len || info.name.len > 128 ||
        !info.version.data || !info.version.len || info.version.len > 64 ||
        (info.author.len && !info.author.data) ||
        (info.name.data && memchr(info.name.data, 0, info.name.len)) ||
        (info.version.data && memchr(info.version.data, 0, info.version.len)) ||
        (info.author.data && memchr(info.author.data, 0, info.author.len))) {
        logf("[vise] plugin init failed: %s: invalid plugin metadata or ABI", p.name);
        return false;
    }
    uint32_t slots[8] = {};
    for (const Slot& slot : g_slots)
        if (slot.owner == &p && slot.use != Use::None) {
            const unsigned kind = static_cast<unsigned>(slot.use);
            if (kind < sizeof slots / sizeof slots[0]) ++slots[kind];
        }
    logf("[vise] plugin init ok: file=%s name=%.*s version=%.*s slots tick=%u ui=%u event=%u script=%u hud=%u key=%u hook=%u",
         p.name, static_cast<int>(info.name.data ? info.name.len : 0), info.name.data ? info.name.data : "",
         static_cast<int>(info.version.data ? info.version.len : 0), info.version.data ? info.version.data : "",
         slots[static_cast<unsigned>(Use::Tick)], slots[static_cast<unsigned>(Use::Ui)],
         slots[static_cast<unsigned>(Use::Event)], slots[static_cast<unsigned>(Use::Script)],
         slots[static_cast<unsigned>(Use::Hud)], slots[static_cast<unsigned>(Use::Key)],
         slots[static_cast<unsigned>(Use::Hook)]);
    return true;
}
void stop_plugin(Plugin& p) {
    vise_menu_forget(p.image ? p.image->base : nullptr);
    p.state = State::Stopped;
    Queued** link = &g_queue;
    g_queue_end = &g_queue;
    while (*link) {
        Queued* q = *link;
        if (q->owner != &p) {
            g_queue_end = &q->next;
            link = &q->next;
            continue;
        }
        *link = q->next;
        const size_t bytes = sizeof(Queued) + q->name_size + q->payload_size;
        if (g_queued) --g_queued;
        if (g_queue_bytes >= bytes) g_queue_bytes -= bytes;
        if (p.queued_events) --p.queued_events;
        if (p.queued_bytes >= bytes) p.queued_bytes -= bytes;
        free(q);
    }
    for (Slot& s : g_slots) {
        if (s.owner != &p || s.use == Use::None) continue;
        if (s.use == Use::Hook) unhook(&s);
        else s.use = Use::None;
    }
}

void run() {
    if (!thread_enter(thread_game())) {
        for (int i = 0; i < g_plugin_count; i++) {
            Plugin& p = g_plugins[i];
            if (p.state != State::Stopped) {
                logf("[vise] plugin cleanup: %s: runner thread unavailable", p.name ? p.name : "(unnamed)");
                stop_plugin(p);
            }
        }
        g_start_requested = false;
        return logf("[vise] startup failed: game-thread context unavailable; plugin resources released");
    }
    if (const auto keys = vicehook_fn<void, void*>("keyboardHandlerRegister")) keys(reinterpret_cast<void*>(&Ms<&on_key>::call));
    for (int i = 0; i < g_plugin_count; i++) {
        Plugin& p = g_plugins[i];
        if (init(p)) p.state = State::Running;
        else {
            logf("[vise] plugin cleanup: %s: initialization failed; releasing owned resources", p.name ? p.name : "(unnamed)");
            stop_plugin(p);
        }
    }
    const auto luau_ui = luau_export<MsFn<vise_status_t, int>>("vise_luau_dispatch_ui");
    if (const auto bridge = luau_export<MsFn<vise_status_t, const void*>>("vise_luau_set_ui_bridge")) bridge(vise_luau_bridge());
    if (const auto bridge = luau_export<MsFn<vise_status_t, const void*>>("vise_luau_set_anim_pose_bridge")) bridge(vise_pose_table());
    if (const auto watch = luau_export<MsFn<vise_status_t, vise_str_view_t>>("vise_luau_watch_directory")) {
        static constexpr char kScripts[] = "C:\\VicePort\\scripts";
        const vise_status_t s = watch({kScripts, sizeof kScripts - 1});
        g_watching = s == VISE_OK;
        logf("[vise] guiones de scripts/: %s", vise_status_name(s));
    }
    for (;; thread_yield(0), g_frames++) {
        deliver_queued();
        { const Turn_ turn; vise_menu_frame(); }
        ticks();
        hud(luau_ui);
    }
}

enum { kActive = 2 };
struct CoreStatus { uint32_t size; int32_t state; uint32_t loaded, failed; uint64_t image, ticks; uint32_t luau_watch, reserved; };
constexpr uint32_t kFirstStatus = 24;
int core_status(CoreStatus* out) {
    if (!out || out->size < kFirstStatus) return 0;
    CoreStatus now{out->size < sizeof now ? out->size : static_cast<uint32_t>(sizeof now), kActive, 0, 0, pc_base(), g_frames, g_watching, 0};
    for (int i = 0; i < g_plugin_count; i++) {
        if (g_plugins[i].state == State::Running) now.loaded++;
        else if (g_plugins[i].state == State::Stopped) now.failed++;
    }
    memcpy(out, &now, now.size);
    return 1;
}
void core_menu(int32_t open) { g_menu_open = open != 0; }
int core_already(const void*) { return 1; }
void core_nothing() {}
int core_no_reload(const char*) { return 0; }
uint32_t core_no_reloadable() { return 0; }
int core_pad_fallback() { return 0; }
int core_no_startup() { return 0; }
int core_no_table(void*, uint32_t) { return 0; }

// The VISE Game UI ABI is published even when this host has no verified
// native Game UI surface. This lets plugins inspect availability and fail
// cleanly instead of receiving a null/invalid table.
VISE_CALL vise_status_t gameui_status(void*, const char** out_text) {
    static constexpr char kStatus[] =
        "PS5 Game UI backend is not verified for this build; no Game UI surfaces are available.";
    if (!out_text) return VISE_ERR_INVALID_ARG;
    *out_text = kStatus;
    return VISE_OK;
}
// AuxVI 0.10.5 reads this stable v1 prefix by byte offset.
static_assert(offsetof(vise_gameui_api_v1, picture_rgba) == 592, "VISE picture_rgba ABI offset");
static_assert(offsetof(vise_gameui_api_v1, text_set) == 616, "VISE text_set ABI offset");
static_assert(offsetof(vise_gameui_api_v1, text_clear) == 624, "VISE text_clear ABI offset");
static_assert(sizeof(vise_gameui_api_v1) >= 632, "VISE Game UI ABI prefix is truncated");
const vise_gameui_api_v1 kGameUiApi = {
    sizeof(vise_gameui_api_v1), VISE_GAMEUI_API_VERSION, 0, 0, nullptr, &gameui_status
};
int core_gameui(void* out_api, uint32_t api_size) {
    if (!out_api || api_size < 2u * sizeof(uint32_t)) return 0;
    const uint32_t written = api_size < sizeof(kGameUiApi)
        ? api_size : static_cast<uint32_t>(sizeof(kGameUiApi));
    memcpy(out_api, &kGameUiApi, written);
    static_cast<vise_gameui_api_v1*>(out_api)->size = written;
    return 1;
}

template <class T> bool phone_write(T* destination, const T& value) {
    const auto write = vicehook_fn<int, void*, const void*, uint64_t>("memWrite");
    return destination && write && write(destination, &value, sizeof value) != 0;
}
bool phone_read_text(const char* source, char* out, size_t cap) {
    if (!source || !out || cap < 2) return false;
    const auto read = vicehook_fn<int, const void*, void*, uint64_t>("memRead");
    if (!read) return false;
    const uint64_t base = reinterpret_cast<uint64_t>(source);
    if (base > ~uint64_t{0} - static_cast<uint64_t>(cap - 1)) return false;
    for (size_t i = 0; i < cap; ++i) {
        char ch = 0;
        if (!read(reinterpret_cast<const void*>(base + i), &ch, 1)) return false;
        out[i] = ch;
        if (!ch) return true;
    }
    out[cap - 1] = 0;
    return false;
}
/*
 * 7OS-owned VISE phone subset. This is deliberately separate from the
 * upstream Game UI API: only operations backed by the PS5 phone bridge
 * are exposed here.
 */
VISE_CALL int32_t phone_api_icon_add(const uint8_t* rgba, uint64_t* out) {
    if (!rgba || !out) return VISE_ERR_INVALID_ARG;
    const uint64_t empty = 0;
    if (!phone_write(out, empty)) return VISE_ERR_INVALID_ARG;
    const auto add_icon = vicehook_fn<uint64_t, const uint8_t*>("phoneAppIconAdd");
    if (!add_icon) return VISE_ERR_UNAVAILABLE;
    const uint64_t icon = add_icon(rgba);
    if (!icon) return VISE_ERR_OUT_OF_MEMORY;
    return phone_write(out, icon) ? VISE_OK : VISE_ERR_INVALID_ARG;
}
VISE_CALL int32_t phone_api_app_add(uint32_t id, uint64_t icon) {
    if (!id || !icon) return VISE_ERR_INVALID_ARG;
    const auto add_app = vicehook_fn<int, uint32_t, uint64_t>("phoneAppAdd");
    if (!add_app) return VISE_ERR_UNAVAILABLE;
    return add_app(id, icon) ? VISE_OK : VISE_ERR_OUT_OF_MEMORY;
}
VISE_CALL int32_t phone_api_app_remove(uint32_t id) {
    if (!id) return VISE_ERR_INVALID_ARG;
    const auto remove_app = vicehook_fn<int, uint32_t>("phoneAppRemove");
    if (!remove_app) return VISE_ERR_UNAVAILABLE;
    return remove_app(id) ? VISE_OK : VISE_ERR_NOT_FOUND;
}
VISE_CALL int32_t phone_api_app_poll(uint32_t id, int32_t* launched) {
    if (!id || !launched) return VISE_ERR_INVALID_ARG;
    const int32_t empty = 0;
    if (!phone_write(launched, empty)) return VISE_ERR_INVALID_ARG;
    const auto poll = vicehook_fn<int, uint32_t>("phoneAppPoll");
    if (!poll) return VISE_ERR_UNAVAILABLE;
    const int result = poll(id);
    if (result < 0) return VISE_ERR_NOT_FOUND;
    const int32_t value = result != 0;
    return phone_write(launched, value) ? VISE_OK : VISE_ERR_INVALID_ARG;
}
VISE_CALL int32_t phone_api_app_shown(uint32_t id, int32_t* shown) {
    if (!id || !shown) return VISE_ERR_INVALID_ARG;
    const int32_t empty = 0;
    if (!phone_write(shown, empty)) return VISE_ERR_INVALID_ARG;
    const auto query = vicehook_fn<int, uint32_t>("phoneAppShown");
    if (!query) return VISE_ERR_UNAVAILABLE;
    const int result = query(id);
    if (result < 0) return VISE_ERR_NOT_FOUND;
    const int32_t value = result;
    return phone_write(shown, value) ? VISE_OK : VISE_ERR_INVALID_ARG;
}

VISE_CALL int32_t phone_api_layer_begin(int32_t requested, int32_t* actual) {
    if (requested < 0 || !actual) return VISE_ERR_INVALID_ARG;
    const int32_t empty = 0;
    if (!phone_write(actual, empty)) return VISE_ERR_INVALID_ARG;
    const auto begin = vicehook_fn<int, int>("layerBegin");
    if (!begin) return VISE_ERR_UNAVAILABLE;
    const int32_t layer = begin(requested);
    if (layer <= 0) return VISE_ERR_OUT_OF_MEMORY;
    return phone_write(actual, layer) ? VISE_OK : VISE_ERR_INVALID_ARG;
}
VISE_CALL int32_t phone_api_layer_end(void) {
    const auto end = vicehook_fn<void>("layerEnd");
    if (!end) return VISE_ERR_UNAVAILABLE;
    end();
    return VISE_OK;
}
VISE_CALL int32_t phone_api_layer_free(int32_t layer) {
    if (layer <= 0) return VISE_ERR_INVALID_ARG;
    const auto release = vicehook_fn<void, int>("layerFree");
    if (!release) return VISE_ERR_UNAVAILABLE;
    release(layer);
    return VISE_OK;
}
bool phone_valid_utf8(const char* text) {
    if (!text) return false;
    const auto* p = reinterpret_cast<const uint8_t*>(text);
    while (*p) {
        const uint8_t a = *p++;
        if (a < 0x80) {
            if (a < 0x20 && a != '\n' && a != '\r' && a != '\t') return false;
            continue;
        }
        if (a >= 0xc2 && a <= 0xdf) {
            if ((p[0] & 0xc0) != 0x80) return false;
            ++p;
            continue;
        }
        if (a >= 0xe0 && a <= 0xef) {
            if (!p[0] || (p[0] & 0xc0) != 0x80) return false;
            const uint8_t b = p[0];
            if (!p[1] || (p[1] & 0xc0) != 0x80 ||
                (a == 0xe0 && b < 0xa0) || (a == 0xed && b >= 0xa0)) return false;
            p += 2;
            continue;
        }
        if (a >= 0xf0 && a <= 0xf4) {
            if (!p[0] || (p[0] & 0xc0) != 0x80) return false;
            const uint8_t b = p[0];
            if (!p[1] || (p[1] & 0xc0) != 0x80) return false;
            if (!p[2] || (p[2] & 0xc0) != 0x80 ||
                (a == 0xf0 && b < 0x90) || (a == 0xf4 && b >= 0x90)) return false;
            p += 3;
            continue;
        }
        return false;
    }
    return true;
}
bool phone_draw_number(float value) {
    return __builtin_isfinite(value) && value >= -10000.0f && value <= 10000.0f;
}
VISE_CALL int32_t phone_api_draw_rect(float x, float y, float w, float h, uint32_t rgba) {
    if (!phone_draw_number(x) || !phone_draw_number(y) ||
        !phone_draw_number(w) || !phone_draw_number(h) || w < 0.0f || h < 0.0f)
        return VISE_ERR_INVALID_ARG;
    const auto draw = vicehook_fn<void, float, float, float, float, uint32_t>("drawRect");
    if (!draw) return VISE_ERR_UNAVAILABLE;
    draw(x, y, w, h, rgba);
    return VISE_OK;
}
VISE_CALL int32_t phone_api_draw_text(const char* text, float x, float y, float size, uint32_t rgba, int32_t align) {
    char safe_text[512];
    if (!phone_draw_number(x) || !phone_draw_number(y) ||
        !__builtin_isfinite(size) || size <= 0.0f || size > 256.0f ||
        align < 0 || align > 2 ||
        !phone_read_text(text, safe_text, sizeof safe_text) || !phone_valid_utf8(safe_text))
        return VISE_ERR_INVALID_ARG;
    const auto draw = vicehook_fn<void, const char*, float, float, float, uint32_t, int>("drawText");
    if (!draw) return VISE_ERR_UNAVAILABLE;
    draw(safe_text, x, y, size, rgba, align);
    return VISE_OK;
}
VISE_CALL int32_t phone_api_screen_show(int32_t layer) {
    if (layer < 0) return VISE_ERR_INVALID_ARG;
    const auto show = vicehook_fn<int, int>("phoneScreenShow");
    if (!show) return VISE_ERR_UNAVAILABLE;
    return show(layer) ? VISE_OK : VISE_ERR_UNAVAILABLE;
}
VISE_CALL int32_t phone_api_screen_open(int32_t* open) {
    if (!open) return VISE_ERR_INVALID_ARG;
    const int32_t empty = 0;
    if (!phone_write(open, empty)) return VISE_ERR_INVALID_ARG;
    const auto query = vicehook_fn<int>("phoneScreenOpen");
    if (!query) return VISE_ERR_UNAVAILABLE;
    const int32_t value = query() != 0;
    return phone_write(open, value) ? VISE_OK : VISE_ERR_INVALID_ARG;
}
VISE_CALL int32_t phone_api_home_focus(uint32_t* id) {
    if (!id) return VISE_ERR_INVALID_ARG;
    const uint32_t empty = 0;
    if (!phone_write(id, empty)) return VISE_ERR_INVALID_ARG;
    const auto query = vicehook_fn<uint32_t>("phoneHomeFocus");
    if (!query) return VISE_ERR_UNAVAILABLE;
    const uint32_t value = query();
    return phone_write(id, value) ? VISE_OK : VISE_ERR_INVALID_ARG;
}

const SevenOSVisePhoneApiV1 kPs5PhoneApi = {
    sizeof(SevenOSVisePhoneApiV1), SEVENOS_VISE_PHONE_API_VERSION, 1, 0,
    phone_api_icon_add, phone_api_app_add, phone_api_app_remove, phone_api_app_poll,
    phone_api_app_shown, phone_api_layer_begin, phone_api_layer_end, phone_api_layer_free,
    phone_api_draw_rect, phone_api_draw_text, phone_api_screen_show, phone_api_screen_open, phone_api_home_focus
};
int core_ps5_phone_api(void* out_api, uint32_t api_size) {
    if (!out_api || api_size < 2u * sizeof(uint32_t)) return 0;
    const uint32_t written = api_size < sizeof(kPs5PhoneApi)
        ? api_size : static_cast<uint32_t>(sizeof(kPs5PhoneApi));
    SevenOSVisePhoneApiV1 copy = kPs5PhoneApi;
    copy.size = written;
    const auto write = vicehook_fn<int, void*, const void*, uint64_t>("memWrite");
    return write && write(out_api, &copy, written) != 0;
}

const Row kCoreRows[] = {
    VP_ROW_AS("vise_core_bootstrap", core_already), VP_ROW_AS("vise_core_bootstrap_utf8", core_already), VP_ROW_AS("vise_core_shutdown", core_nothing),
    VP_ROW_AS("vise_core_get_status", core_status), VP_ROW_AS("vise_core_set_menu_open", core_menu), VP_ROW_AS("vise_core_reload_plugin", core_no_reload),
    VP_ROW_AS("vise_core_game_input_fallback_mode", core_pad_fallback), VP_ROW_AS("vise_core_note_game_input_fallback_suppressed", core_nothing),
    VP_ROW_AS("vise_core_set_input_capture", core_nothing), VP_ROW_AS("vise_core_set_game_image", core_nothing), VP_ROW_AS("vise_core_notify_phase2_v1", core_no_startup),
    VP_ROW_AS("vise_core_get_native_tracer_bridge", core_no_table),
    VP_ROW_AS("vise_core_get_reloadable_plugin_count", core_no_reloadable), VP_ROW_AS("vise_core_get_gameui_api", core_gameui),
    VP_ROW_AS("vise_core_get_ps5_phone_api_v1", core_ps5_phone_api),
    VP_ROW_AS("vise_core_get_ui_bridge", core_no_table), VP_ROW_AS("vise_core_get_weapon_tuning_api_v1", core_no_table),
    VP_ROW_AS("vise_core_get_vehicle_durability_api_v1", core_no_table), VP_ROW_AS("vise_core_get_timecycle_api_v1", core_no_table),
    VP_ROW_AS("vise_core_get_story_script_api_v1", core_no_table), VP_ROW_AS("vise_core_get_modshop_api_v1", core_no_table),
};
const Table kCoreTable = table_of(kCoreRows);
}

const Table* vise_core_table() { return &kCoreTable; }

void vise_add(const Image* image, const char* name) {
    if (!image || !name || !*name) return logf("[vise] plugin discovery failed: invalid image or name");
    for (int i = 0; i < g_plugin_count; i++) {
        const Plugin& p = g_plugins[i];
        if (p.image == image || (p.name && !strcasecmp(p.name, name))) {
            logf("[vise] plugin discovery skipped: duplicate module=%s", name);
            return;
        }
    }
    if (g_plugin_count < kPlugins) {
        g_plugins[g_plugin_count++] = {{}, image, name, State::Starting};
        logf("[vise] plugin discovered: %s", name);
    } else logf("[vise] plugin discovery failed: capacity reached (%d): %s", kPlugins, name);
}
void vise_start() {
    if (g_start_requested) return logf("[vise] startup skipped: runner already requested");
    g_start_requested = true;
    if (g_plugin_count)
        logf("[vise] startup: initializing %d plugin(s)", g_plugin_count);
    else
        logf("[vise] startup: no plugins discovered; starting empty VISE settings host");
    if (!host_start_script(&run)) {
        g_start_requested = false;
        logf("[vise] startup failed: could not create plugin runner thread");
    }
}

}
}
