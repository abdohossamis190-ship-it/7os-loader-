// Based on ViceHook (MIT). See THIRD-PARTY.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

namespace vp {
namespace pe {

struct StorePicture { int w = 0, h = 0; bool bc7 = false; std::vector<uint8_t> blocks; };
void picture_pixels(const StorePicture& p, int bx, int by, uint32_t px[16]);

const char* store_open();
bool store_ready();
bool store_size(uint64_t key, int* w, int* h);
struct StorePiece { uint64_t at; std::string bytes; };
const char* store_load(uint64_t key, const std::vector<const StorePiece*>& pieces, StorePicture* out);
std::vector<uint64_t> store_within(const StorePiece& piece);

}
}
