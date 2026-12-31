#include <stdlib.h>

#include "win_com.h"

namespace vp {
namespace pe {
namespace {

// COM initialization is tracked per emulated Windows thread. The thread
// objects are stable for the lifetime of the loader, so their address is a
// suitable key here.
struct Apartment {
    Thread* thread;
    uint32_t refs;
    DWORD model;
};

Apartment g_apartments[kThreads];

Apartment* apartment_for(Thread* thread, bool create) {
    Apartment* empty = nullptr;
    for (Apartment& apartment : g_apartments) {
        if (apartment.thread == thread) return &apartment;
        if (!apartment.thread && !empty) empty = &apartment;
    }
    if (!create || !empty) return nullptr;
    empty->thread = thread;
    empty->refs = 0;
    empty->model = kCoInitMultithreaded;
    return empty;
}

HRESULT CoInitializeEx(void* reserved, DWORD flags) {
    constexpr DWORD kAllowed = kCoInitApartmentThreaded |
                               kCoInitDisableOle1Dde |
                               kCoInitSpeedOverMemory;
    if (reserved || (flags & ~kAllowed)) return kComInvalidArg;

    Thread* const thread = thread_now();
    Apartment* const apartment = apartment_for(thread, true);
    if (!apartment) return kComOutOfMemory;

    const DWORD model = flags & kCoInitApartmentThreaded;
    if (apartment->refs && apartment->model != model) return kComChangedMode;

    if (!apartment->refs) apartment->model = model;
    ++apartment->refs;
    return apartment->refs == 1 ? S_OK : kComSFalse;
}

HRESULT CoInitialize(void* reserved) {
    return CoInitializeEx(reserved, kCoInitApartmentThreaded);
}

void CoUninitialize() {
    Apartment* const apartment = apartment_for(thread_now(), false);
    if (!apartment || !apartment->refs) return;
    if (--apartment->refs == 0) *apartment = {};
}

void* CoTaskMemAlloc(SIZE_T bytes) {
    return malloc(bytes ? static_cast<size_t>(bytes) : 1);
}

void* CoTaskMemRealloc(void* memory, SIZE_T bytes) {
    return realloc(memory, bytes ? static_cast<size_t>(bytes) : 1);
}

void CoTaskMemFree(void* memory) {
    free(memory);
}

const Row kRows[] = {
    VP_ROW(CoInitialize),
    VP_ROW(CoInitializeEx),
    VP_ROW(CoUninitialize),
    VP_ROW(CoTaskMemAlloc),
    VP_ROW(CoTaskMemRealloc),
    VP_ROW(CoTaskMemFree),
};

const Table kTable = table_of(kRows);

}

void com_thread_detach(Thread* thread) {
    if (!thread) return;
    Apartment* const apartment = apartment_for(thread, false);
    if (apartment) *apartment = {};
}

const Table* com_table() {
    return &kTable;
}

}
}
