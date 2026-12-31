#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "host_api.h"
#include "win_audio.h"
#include "win_com.h"
#include "win_sound.h"

namespace vp {
namespace pe {
namespace {

constexpr HRESULT kNoInterface = static_cast<HRESULT>(0x80004002u);
constexpr HRESULT kPointer = static_cast<HRESULT>(0x80004003u);
constexpr HRESULT kNotImplemented = static_cast<HRESULT>(0x80004001u);
constexpr HRESULT kNotFound = static_cast<HRESULT>(0x80070490u);
constexpr HRESULT kOutOfMemory = static_cast<HRESULT>(0x8007000Eu);
constexpr HRESULT kClassNotRegistered = static_cast<HRESULT>(0x80040154u);
constexpr HRESULT kNoAggregation = static_cast<HRESULT>(0x80040110u);
constexpr HRESULT kInvalidArgument = static_cast<HRESULT>(0x80070057u);
constexpr DWORD kRender = 0, kCapture = 1, kActive = 1;
constexpr DWORD kInprocServer = 1, kInprocHandler = 2, kLocalServer = 4, kRemoteServer = 0x10;

const ComGuid kIidUnknown = {0x00000000,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
const ComGuid kClsidEnumerator = {0xBCDE0395,0xE52F,0x467C,{0x8E,0x3D,0xC4,0x57,0x92,0x91,0x69,0x2E}};
const ComGuid kIidEnumerator = {0xA95664D2,0x9614,0x4F35,{0xA7,0x46,0xDE,0x8D,0xB6,0x36,0x17,0xE6}};
const ComGuid kIidCollection = {0x0BD7A1BE,0x7A1A,0x44DB,{0x83,0x97,0xC0,0xA6,0xB3,0xFB,0x7A,0x1E}};
const ComGuid kIidDevice = {0xD666063F,0x1587,0x4E43,{0x81,0xF1,0xB9,0x48,0xE8,0x07,0x36,0x3F}};
const ComGuid kIidAudioClient = {0x1CB9AD4C,0xDBFA,0x4C32,{0xB1,0x78,0xC2,0xF5,0x68,0xA7,0x03,0xB2}};
const ComGuid kIidAudioRenderClient = {0xF294ACFC,0x3146,0x4483,{0xA7,0xBF,0xAD,0xDC,0xA7,0xC2,0x60,0xE2}};

bool same_guid(const ComGuid* a, const ComGuid& b) { return a && memcmp(a, &b, sizeof b) == 0; }

struct Enumerator;
struct Collection;
struct Device;
struct AudioClient;
struct AudioRenderClient;
struct EnumeratorVtable {
    HRESULT (VP_MS *QueryInterface)(Enumerator*, const ComGuid*, void**);
    ULONG (VP_MS *AddRef)(Enumerator*);
    ULONG (VP_MS *Release)(Enumerator*);
    HRESULT (VP_MS *EnumAudioEndpoints)(Enumerator*, int, DWORD, Collection**);
    HRESULT (VP_MS *GetDefaultAudioEndpoint)(Enumerator*, int, int, Device**);
    HRESULT (VP_MS *GetDevice)(Enumerator*, const wchar_t*, Device**);
    HRESULT (VP_MS *RegisterEndpointNotificationCallback)(Enumerator*, void*);
    HRESULT (VP_MS *UnregisterEndpointNotificationCallback)(Enumerator*, void*);
};
struct CollectionVtable {
    HRESULT (VP_MS *QueryInterface)(Collection*, const ComGuid*, void**);
    ULONG (VP_MS *AddRef)(Collection*);
    ULONG (VP_MS *Release)(Collection*);
    HRESULT (VP_MS *GetCount)(Collection*, UINT*);
    HRESULT (VP_MS *Item)(Collection*, UINT, Device**);
};
struct DeviceVtable {
    HRESULT (VP_MS *QueryInterface)(Device*, const ComGuid*, void**);
    ULONG (VP_MS *AddRef)(Device*);
    ULONG (VP_MS *Release)(Device*);
    HRESULT (VP_MS *Activate)(Device*, const ComGuid*, DWORD, void*, void**);
    HRESULT (VP_MS *OpenPropertyStore)(Device*, DWORD, void**);
    HRESULT (VP_MS *GetId)(Device*, wchar_t**);
    HRESULT (VP_MS *GetState)(Device*, DWORD*);
};
struct Enumerator { const EnumeratorVtable* vtable; ULONG refs; };
struct Collection { const CollectionVtable* vtable; ULONG refs; UINT count; };
struct Device { const DeviceVtable* vtable; ULONG refs; };
struct AudioClientVtable {
    HRESULT (VP_MS *QueryInterface)(AudioClient*, const ComGuid*, void**);
    ULONG (VP_MS *AddRef)(AudioClient*);
    ULONG (VP_MS *Release)(AudioClient*);
    HRESULT (VP_MS *Initialize)(AudioClient*, int, DWORD, int64_t, int64_t, const WaveFormat*, const ComGuid*);
    HRESULT (VP_MS *GetBufferSize)(AudioClient*, UINT*);
    HRESULT (VP_MS *GetStreamLatency)(AudioClient*, int64_t*);
    HRESULT (VP_MS *GetCurrentPadding)(AudioClient*, UINT*);
    HRESULT (VP_MS *IsFormatSupported)(AudioClient*, int, const WaveFormat*, WaveFormat**);
    HRESULT (VP_MS *GetMixFormat)(AudioClient*, WaveFormat**);
    HRESULT (VP_MS *GetDevicePeriod)(AudioClient*, int64_t*, int64_t*);
    HRESULT (VP_MS *Start)(AudioClient*);
    HRESULT (VP_MS *Stop)(AudioClient*);
    HRESULT (VP_MS *Reset)(AudioClient*);
    HRESULT (VP_MS *SetEventHandle)(AudioClient*, void*);
    HRESULT (VP_MS *GetService)(AudioClient*, const ComGuid*, void**);
};
struct AudioRenderVtable {
    HRESULT (VP_MS *QueryInterface)(AudioRenderClient*, const ComGuid*, void**);
    ULONG (VP_MS *AddRef)(AudioRenderClient*);
    ULONG (VP_MS *Release)(AudioRenderClient*);
    HRESULT (VP_MS *GetBuffer)(AudioRenderClient*, UINT, uint8_t**);
    HRESULT (VP_MS *ReleaseBuffer)(AudioRenderClient*, UINT, DWORD);
};
struct AudioChunk { uint8_t* data; UINT frames; };
struct AudioClient {
    const AudioClientVtable* vtable; ULONG refs; int voice; SoundFormat format;
    UINT buffer_frames; UINT queued_frames; bool initialized; bool started;
    uint8_t* staging; UINT staging_frames; AudioChunk chunks[64]; UINT first, count;
};
struct AudioRenderClient { const AudioRenderVtable* vtable; ULONG refs; AudioClient* owner; };
extern const AudioClientVtable kAudioClientVtable;
extern const AudioRenderVtable kAudioRenderVtable;

extern const CollectionVtable kCollectionVtable;
extern const DeviceVtable kDeviceVtable;

constexpr wchar_t kEndpointId[] = L"7OSML-Audio-Render-Endpoint";

VP_MS HRESULT enum_query(Enumerator* self, const ComGuid* iid, void** out);
VP_MS ULONG enum_addref(Enumerator* self) { return ++self->refs; }
VP_MS ULONG enum_release(Enumerator* self) { const ULONG n = --self->refs; if (!n) free(self); return n; }
VP_MS HRESULT collection_query(Collection* self, const ComGuid* iid, void** out);
VP_MS ULONG collection_addref(Collection* self) { return ++self->refs; }
VP_MS ULONG collection_release(Collection* self) { const ULONG n = --self->refs; if (!n) free(self); return n; }
VP_MS HRESULT device_query(Device* self, const ComGuid* iid, void** out);
VP_MS ULONG device_addref(Device* self) { return ++self->refs; }
VP_MS ULONG device_release(Device* self) { const ULONG n = --self->refs; if (!n) free(self); return n; }

VP_MS HRESULT enum_endpoints(Enumerator*, int flow, DWORD mask, Collection** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if ((flow != static_cast<int>(kRender) && flow != static_cast<int>(kCapture)) || (mask & ~7u)) return kInvalidArgument;
    Collection* c = static_cast<Collection*>(malloc(sizeof(Collection)));
    if (!c) return kOutOfMemory;
    const bool available = flow == static_cast<int>(kRender) && host_sound() && (mask & kActive);
    *c = {&kCollectionVtable, 1, available ? 1u : 0u};
    *out = c;
    return S_OK;
}
VP_MS HRESULT enum_default(Enumerator*, int flow, int role, Device** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if ((flow != static_cast<int>(kRender) && flow != static_cast<int>(kCapture)) || role < 0 || role > 2) return kInvalidArgument;
    if (flow != static_cast<int>(kRender) || !host_sound()) return kNotFound;
    Device* d = static_cast<Device*>(malloc(sizeof(Device)));
    if (!d) return kOutOfMemory;
    *d = {&kDeviceVtable, 1};
    *out = d;
    return S_OK;
}
VP_MS HRESULT enum_device(Enumerator*, const wchar_t* id, Device** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if (!id) return kPointer;
    if (wcscmp(id, kEndpointId) || !host_sound()) return kNotFound;
    Device* d = static_cast<Device*>(malloc(sizeof(Device)));
    if (!d) return kOutOfMemory;
    *d = {&kDeviceVtable, 1};
    *out = d;
    return S_OK;
}
VP_MS HRESULT enum_register(Enumerator*, void*) { return kNotImplemented; }
VP_MS HRESULT enum_unregister(Enumerator*, void*) { return kNotImplemented; }

VP_MS HRESULT collection_count(Collection* self, UINT* out) {
    if (!out) return kPointer;
    *out = self->count;
    return S_OK;
}
VP_MS HRESULT collection_item(Collection* self, UINT index, Device** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if (index >= self->count || !host_sound()) return kNotFound;
    Device* d = static_cast<Device*>(malloc(sizeof(Device)));
    if (!d) return kOutOfMemory;
    *d = {&kDeviceVtable, 1};
    *out = d;
    return S_OK;
}
VP_MS HRESULT device_activate(Device*, const ComGuid* iid, DWORD, void*, void** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if (!iid) return kPointer;
    if (!same_guid(iid, kIidAudioClient)) return kNoInterface;
    if (!host_sound()) return kNotFound;
    AudioClient* a = static_cast<AudioClient*>(malloc(sizeof(AudioClient)));
    if (!a) return kOutOfMemory;
    memset(a, 0, sizeof *a);
    a->vtable = &kAudioClientVtable;
    a->refs = 1;
    *out = a;
    return S_OK;
}
VP_MS HRESULT device_properties(Device*, DWORD, void** out) {
    if (out) *out = nullptr;
    return kNotImplemented;
}
VP_MS HRESULT device_id(Device*, wchar_t** out) {
    if (!out) return kPointer;
    const size_t n = sizeof kEndpointId;
    wchar_t* id = static_cast<wchar_t*>(malloc(n));
    if (!id) return kOutOfMemory;
    memcpy(id, kEndpointId, n);
    *out = id;
    return S_OK;
}
VP_MS HRESULT device_state(Device*, DWORD* out) {
    if (!out) return kPointer;
    *out = host_sound() ? kActive : 0;
    return S_OK;
}

HRESULT enum_query(Enumerator* self, const ComGuid* iid, void** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if (!same_guid(iid, kIidUnknown) && !same_guid(iid, kIidEnumerator)) return kNoInterface;
    *out = self; enum_addref(self); return S_OK;
}
HRESULT collection_query(Collection* self, const ComGuid* iid, void** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if (!same_guid(iid, kIidUnknown) && !same_guid(iid, kIidCollection)) return kNoInterface;
    *out = self; collection_addref(self); return S_OK;
}
HRESULT device_query(Device* self, const ComGuid* iid, void** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if (!same_guid(iid, kIidUnknown) && !same_guid(iid, kIidDevice)) return kNoInterface;
    *out = self; device_addref(self); return S_OK;
}

const EnumeratorVtable kEnumeratorVtable = {enum_query, enum_addref, enum_release, enum_endpoints, enum_default, enum_device, enum_register, enum_unregister};
const CollectionVtable kCollectionVtable = {collection_query, collection_addref, collection_release, collection_count, collection_item};
const DeviceVtable kDeviceVtable = {device_query, device_addref, device_release, device_activate, device_properties, device_id, device_state};


VP_MS HRESULT audio_client_query(AudioClient* a, const ComGuid* iid, void** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if (!same_guid(iid, kIidUnknown) && !same_guid(iid, kIidAudioClient)) return kNoInterface;
    *out = a; ++a->refs; return S_OK;
}
VP_MS ULONG audio_client_addref(AudioClient* a) { return ++a->refs; }
VP_MS ULONG audio_client_release(AudioClient* a) {
    const ULONG refs = --a->refs;
    if (!refs) {
        if (a->voice) sound_close(a->voice);
        free(a->staging);
        for (UINT i=0;i<a->count;i++) free(a->chunks[(a->first+i)%64].data);
        free(a);
    }
    return refs;
}
VP_MS HRESULT audio_initialize(AudioClient* a, int share, DWORD flags, int64_t duration, int64_t, const WaveFormat* wf, const ComGuid*) {
    constexpr DWORD kEventCallback = 0x00040000u;
    if (a->initialized || !wf || (share != 0 && share != 1) || (flags & ~(0x0008007Fu | kEventCallback))) return kInvalidArgument;
    // Event-driven streams require a functioning event signal path. Do not accept
    // the flag until SetEventHandle and completion signalling are implemented.
    if (flags & kEventCallback) return kNotImplemented;
    SoundFormat sf;
    if (!wave_format(wf, &sf)) return static_cast<HRESULT>(0x88890008u);
    if (!host_sound()) return kNotFound;
    a->voice = sound_open(sf);
    if (!a->voice) return kOutOfMemory;
    a->format = sf;
    if (duration < 0) { sound_close(a->voice); a->voice = 0; return kInvalidArgument; }
    const uint64_t wanted = duration > 0 ? static_cast<uint64_t>(duration) : 100000ull;
    const uint64_t max_duration = 8192ull * 10000000ull / sf.rate;
    uint64_t frames = wanted >= max_duration ? 8192ull : wanted * sf.rate / 10000000ull;
    if (frames < 128) frames = 128;
    a->buffer_frames = static_cast<UINT>(frames);
    a->initialized = true;
    return S_OK;
}
VP_MS HRESULT audio_buffer_size(AudioClient* a, UINT* out) {
    if (!out) return kPointer;
    if (!a->initialized) return static_cast<HRESULT>(0x88890001u);
    *out = a->buffer_frames; return S_OK;
}
VP_MS HRESULT audio_latency(AudioClient* a, int64_t* out) {
    if (!out) return kPointer;
    if (!a->initialized) return static_cast<HRESULT>(0x88890001u);
    *out = static_cast<int64_t>(a->buffer_frames) * 10000000ll / a->format.rate; return S_OK;
}
void audio_collect(AudioClient* a) {
    uint64_t tag;
    while (a->voice && sound_done(a->voice, &tag)) {
        const UINT slot = static_cast<UINT>(tag) % 64;
        AudioChunk& c = a->chunks[slot];
        if (c.data) { a->queued_frames -= c.frames; free(c.data); c = {}; }
        if (a->count) --a->count;
        a->first = (a->first + 1) % 64;
    }
}
VP_MS HRESULT audio_padding(AudioClient* a, UINT* out) {
    if (!out) return kPointer;
    if (!a->initialized) return static_cast<HRESULT>(0x88890001u);
    audio_collect(a); *out = a->queued_frames; return S_OK;
}
VP_MS HRESULT audio_format_supported(AudioClient*, int, const WaveFormat* wf, WaveFormat** closest) {
    if (closest) *closest = nullptr;
    SoundFormat sf;
    return wave_format(wf, &sf) ? S_OK : static_cast<HRESULT>(0x88890008u);
}
VP_MS HRESULT audio_mix_format(AudioClient* a, WaveFormat** out) {
    if (!out) return kPointer;
    WaveFormat* f = static_cast<WaveFormat*>(malloc(sizeof(WaveFormat)));
    if (!f) return kOutOfMemory;
    const SoundFormat sf = a->initialized ? a->format : SoundFormat{48000, 2, 32, true};
    *f = {static_cast<uint16_t>(sf.real ? 3u : 1u), sf.channels, sf.rate,
          sf.rate * sf.channels * (sf.bits/8u),
          static_cast<uint16_t>(sf.channels * (sf.bits/8u)), sf.bits, 0, 0, 0, 0};
    *out = f; return S_OK;
}
VP_MS HRESULT audio_period(AudioClient*, int64_t* def, int64_t* min) {
    if (!def || !min) return kPointer;
    *def = 100000; *min = 30000; return S_OK;
}
VP_MS HRESULT audio_start(AudioClient* a) {
    if (!a->initialized) return static_cast<HRESULT>(0x88890001u);
    if (a->started) return static_cast<HRESULT>(0x88890005u);
    a->started = true; sound_run(a->voice, true); return S_OK;
}
VP_MS HRESULT audio_stop(AudioClient* a) {
    if (!a->initialized) return static_cast<HRESULT>(0x88890001u);
    if (!a->started) return static_cast<HRESULT>(0x88890005u);
    a->started = false; sound_run(a->voice, false); return S_OK;
}
VP_MS HRESULT audio_reset(AudioClient* a) {
    if (!a->initialized) return static_cast<HRESULT>(0x88890001u);
    if (a->started) return static_cast<HRESULT>(0x88890005u);
    sound_flush(a->voice); audio_collect(a); return S_OK;
}
VP_MS HRESULT audio_event(AudioClient*, void* event) { return event ? kNotImplemented : kPointer; }
VP_MS HRESULT render_query(AudioRenderClient* r, const ComGuid* iid, void** out) {
    if (!out) return kPointer; *out = nullptr;
    if (!same_guid(iid,kIidUnknown) && !same_guid(iid,kIidAudioRenderClient)) return kNoInterface;
    *out=r; ++r->refs; return S_OK;
}
VP_MS ULONG render_addref(AudioRenderClient* r) { return ++r->refs; }
VP_MS ULONG render_release(AudioRenderClient* r) {
    const ULONG refs=--r->refs;
    if (!refs) { audio_client_release(r->owner); free(r); }
    return refs;
}
VP_MS HRESULT render_get_buffer(AudioRenderClient* r, UINT frames, uint8_t** out) {
    if (!out) return kPointer; *out=nullptr;
    AudioClient* a=r->owner;
    audio_collect(a);
    if (!a->started || a->staging || !frames || a->queued_frames > a->buffer_frames || frames > a->buffer_frames-a->queued_frames) return static_cast<HRESULT>(0x8889000Au);
    const size_t bytes=static_cast<size_t>(frames)*a->format.channels*(a->format.bits/8u);
    a->staging=static_cast<uint8_t*>(malloc(bytes));
    if (!a->staging) return kOutOfMemory;
    memset(a->staging,0,bytes); a->staging_frames=frames; *out=a->staging; return S_OK;
}
VP_MS HRESULT render_release_buffer(AudioRenderClient* r, UINT frames, DWORD flags) {
    AudioClient* a=r->owner;
    if (!a->staging || frames > a->staging_frames || (flags & ~3u)) return kInvalidArgument;
    if (flags & 2u) memset(a->staging,0,static_cast<size_t>(frames)*a->format.channels*(a->format.bits/8u));
    if (frames) {
        if (a->count==64) return static_cast<HRESULT>(0x8889000Au);
        const UINT slot=(a->first+a->count)%64;
        SoundPart part={}; part.data=a->staging; part.frames=frames; part.tag=slot;
        if (!sound_queue(a->voice,part)) return static_cast<HRESULT>(0x8889000Au);
        a->chunks[slot]={a->staging,frames}; a->queued_frames+=frames; ++a->count; a->staging=nullptr;
    } else { free(a->staging); a->staging=nullptr; }
    a->staging_frames=0; return S_OK;
}
VP_MS HRESULT audio_get_service(AudioClient* a, const ComGuid* iid, void** out) {
    if (!out) return kPointer; *out=nullptr;
    if (!a->initialized) return static_cast<HRESULT>(0x88890001u);
    if (!same_guid(iid,kIidAudioRenderClient)) return kNoInterface;
    AudioRenderClient* r=static_cast<AudioRenderClient*>(malloc(sizeof(AudioRenderClient)));
    if (!r) return kOutOfMemory;
    r->vtable=&kAudioRenderVtable; r->refs=1; r->owner=a; audio_client_addref(a);
    *out=r; return S_OK;
}
const AudioClientVtable kAudioClientVtable = {audio_client_query,audio_client_addref,audio_client_release,audio_initialize,audio_buffer_size,audio_latency,audio_padding,audio_format_supported,audio_mix_format,audio_period,audio_start,audio_stop,audio_reset,audio_event,audio_get_service};
const AudioRenderVtable kAudioRenderVtable = {render_query,render_addref,render_release,render_get_buffer,render_release_buffer};

HRESULT CoCreateInstance(const ComGuid* clsid, void* outer, DWORD context, const ComGuid* iid, void** out) {
    if (!out) return kPointer;
    *out = nullptr;
    if (!clsid || !iid) return kPointer;
    if (outer) return kNoAggregation;
    if (!(context & (kInprocServer | kInprocHandler | kLocalServer | kRemoteServer))) return kInvalidArgument;
    if (!same_guid(clsid, kClsidEnumerator)) return kClassNotRegistered;
    Enumerator* e = static_cast<Enumerator*>(malloc(sizeof(Enumerator)));
    if (!e) return kOutOfMemory;
    *e = {&kEnumeratorVtable, 1};
    const HRESULT result = enum_query(e, iid, out);
    enum_release(e);
    return result;
}

const Row kRows[] = {VP_ROW(CoCreateInstance)};
const Table kTable = table_of(kRows);

}
const Table* audio_table() { return &kTable; }
}
}
