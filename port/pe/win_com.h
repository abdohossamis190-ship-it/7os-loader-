#pragma once

#include "win.h"

namespace vp {
namespace pe {

struct ComGuid {
    uint32_t data1;
    uint16_t data2;
    uint16_t data3;
    uint8_t data4[8];
};

using ComQueryInterface = HRESULT (VP_MS *)(void*, const ComGuid*, void**);
using ComAddRef = ULONG (VP_MS *)(void*);
using ComRelease = ULONG (VP_MS *)(void*);

struct ComUnknownVtable {
    ComQueryInterface QueryInterface;
    ComAddRef AddRef;
    ComRelease Release;
};

constexpr DWORD kCoInitMultithreaded = 0x0;
constexpr DWORD kCoInitApartmentThreaded = 0x2;
constexpr DWORD kCoInitDisableOle1Dde = 0x4;
constexpr DWORD kCoInitSpeedOverMemory = 0x8;

constexpr HRESULT kComSFalse = 1;
constexpr HRESULT kComInvalidArg = static_cast<HRESULT>(0x80070057u);
constexpr HRESULT kComOutOfMemory = static_cast<HRESULT>(0x8007000Eu);
constexpr HRESULT kComChangedMode = static_cast<HRESULT>(0x80010106u);

void com_thread_detach(Thread* thread);
const Table* com_table();

}
}
