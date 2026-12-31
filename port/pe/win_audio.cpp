#include <stdlib.h>
#include <string.h>

#include "host_api.h"
#include "win_audio.h"
#include "win_com.h"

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

bool same_guid(const ComGuid* a, const ComGuid& b) { return a && memcmp(a, &b, sizeof b) == 0; }

struct Enumerator;
struct Collection;
struct Device;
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
    *d = {nullptr, 1};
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
    *d = {nullptr, 1};
    *out = d;
    return S_OK;
}
VP_MS HRESULT device_activate(Device*, const ComGuid*, DWORD, void*, void** out) {
    if (!out) return kPointer;
    *out = nullptr;
    return kNotImplemented;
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
