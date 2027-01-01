// Partly from GoodLoader (GPL-3.0), derived from VIModLoader. See THIRD-PARTY.md.
#include "win.h"
#include "win_missing.h"

namespace vp { namespace pe {
namespace {
constexpr uint64_t kNotImpl = 0x80004001u;
void none(void* out) { if (out) *static_cast<void**>(out) = nullptr; }
uint32_t make_third(void*, const void*, void** out) { none(out); return static_cast<uint32_t>(kNotImpl); }
uint32_t make_second(const void*, void** out) { none(out); return static_cast<uint32_t>(kNotImpl); }
uint32_t make_fourth(void*, uint32_t, const void*, void** out) { none(out); return static_cast<uint32_t>(kNotImpl); }
uint32_t make_fifth(const void*, void*, uint32_t, const void*, void** out) { none(out); return static_cast<uint32_t>(kNotImpl); }
uint32_t D3D11CreateDevice(void*, uint32_t, void*, uint32_t, const void*, uint32_t, uint32_t, void** device, uint32_t* level, void** context) {
    none(device); none(context); if (level) *level = 0; return static_cast<uint32_t>(kNotImpl);
}
uint32_t D3D11CreateDeviceAndSwapChain(void*, uint32_t, void*, uint32_t, const void*, uint32_t, uint32_t, const void*, void** chain, void** device, uint32_t* level, void** context) {
    none(chain); return D3D11CreateDevice(nullptr, 0, nullptr, 0, nullptr, 0, 0, device, level, context);
}
uint32_t D3D12SerializeRootSignature(const void*, uint32_t, void** blob, void** errors) {
    none(blob); none(errors); return static_cast<uint32_t>(kNotImpl);
}
uint32_t D3DCompile(const void*, uint64_t, const char*, const void*, void*, const char*, const char*, uint32_t, uint32_t, void** code, void** errors) {
    none(code); none(errors); return static_cast<uint32_t>(kNotImpl);
}
const Row kRows[] = {
    VP_ROW(D3D11CreateDevice), VP_ROW(D3D11CreateDeviceAndSwapChain), VP_ROW_AS("D3D12CreateDevice", make_fourth),
    VP_ROW_AS("D3D12GetDebugInterface", make_second), VP_ROW(D3D12SerializeRootSignature), VP_ROW(D3DCompile),
    VP_ROW_AS("CreateDXGIFactory", make_second), VP_ROW_AS("CreateDXGIFactory1", make_second),
    VP_ROW_AS("CreateDXGIFactory2", make_third), VP_ROW_AS("DirectInput8Create", make_fourth),
    VP_ROW_AS("D2D1CreateFactory", make_fourth), VP_ROW_AS("DWriteCreateFactory", make_third),
    VP_ROW_AS("CoGetClassObject", make_fifth), VP_ROW_AS("RoGetActivationFactory", make_third), VP_ROW_AS("RoActivateInstance", make_second),
};
const Table kTable = table_of(kRows);
}
const Table* missing_table() { return &kTable; }
}}
