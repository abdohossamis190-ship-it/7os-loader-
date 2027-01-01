#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {
namespace pe {

constexpr uint32_t kPackMagic = 0x504C4956u, kPackVersion = 1, kPackMost = 4u << 20;
constexpr uint64_t kPackBytes = 256ull << 20;
struct PackHead { uint32_t magic, version, count, text_size; };
bool langpack_head_good(const PackHead& h, uint64_t file_size);

struct PackFile { char name[96]; uint64_t size; const uint8_t* memory; int disk; };
int pack_files(PackFile* out, int most);
int pack_ask(int disk, uint64_t at, uint32_t n);
int pack_look(int ticket, const void** out);
void pack_drop(int ticket);
constexpr uint32_t kPackPiece = 0x20000;

enum class Pack { Looking, None, Reading, Checking, Waiting, On, Off };
void langpack_frame(void (*log)(const char*), void (*tell)(const char*));
Pack langpack_state();
const char* langpack_problem(const char* file);
const void* langpack_entry(uint32_t hash);
uint64_t langpack_memory();
uint32_t langpack_swapped();
void langpack_reset();

}
}
