#pragma once
#include <stddef.h>
#include <stdint.h>

#include "abi.h"
#include "image.h"
#include "turn.h"

extern "C" void vp_fiber_switch(void** save_sp, void* new_sp);

namespace vp {
namespace pe {

constexpr int kThreads = 32, kFlsSlots = 128, kTlsModules = 16;
constexpr int kTlsSlots = 18;
constexpr int tls_slot(int module) { return module < 15 ? module + 1 : module + 2; }
static_assert(tls_slot(0) == 1 && tls_slot(14) == 15 && tls_slot(kTlsModules - 1) == kTlsSlots - 1, "Windows TLS slots reserve the game slot");
constexpr uint32_t kForever = 0xffffffffu;
constexpr uint32_t kProcessId = 0x1A2C;

struct Teb {
    uint64_t seh, stack_base, stack_limit, sub_system, fiber, user, self;
    uint64_t environment, process_id, thread_id, rpc;
    void* tls;
    struct Peb* peb;
    uint8_t rest[0x1a00 - 0x68];
};
static_assert(offsetof(Teb, peb) == 0x60, "Windows x64");
static_assert(offsetof(Teb, self) == 0x30 && offsetof(Teb, thread_id) == 0x48 && offsetof(Teb, tls) == 0x58, "Windows x64");

struct Thread {
    Teb teb;
    void* tls[kTlsSlots];
    void* fls[kFlsSlots];
    uint32_t id, last_error, exit_code;
    bool used, done, closed;
    bool waits;
    bool limited;
    bool held;
    uint32_t until;
    Nap nap;
    MsFn<uint32_t, void*> start;
    void* arg;
};

using Sysarch = int (*)(int what, void* arg);
void threads_install(Sysarch sysarch);

bool threads_add_image(const Image* image);
bool threads_image_changed(const Image* image);

Thread* thread_now();
Thread* thread_game();
bool thread_enter(Thread* t);
Thread* thread_create(MsFn<uint32_t, void*> start, void* arg, bool held = false);
bool thread_stack(uint64_t* low, uint64_t* high);

constexpr uint32_t kSkipMost = 10 * 60 * 1000;
uint32_t clock_ms();
uint64_t real_us();
uint32_t clock_skipped_ms();
uint64_t clock_fine_us();

[[noreturn]] void thread_exit(uint32_t code);
bool thread_yield(uint32_t ms);
void thread_breathe();
uint32_t thread_turn_us();
void thread_paints();
bool thread_pause(bool (*ready)(void*), void* user, uint32_t ms);
bool thread_visit(uint32_t wait_ms, void (*work)(void*), void* user);
bool thread_wait(bool (*ready)(void*), void* user, uint32_t ms);
void threads_clear_slot(uint32_t slot);
void fls_thread_ends(Thread* t);

}
}
