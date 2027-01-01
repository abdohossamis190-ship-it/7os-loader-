#pragma once
#include <stdint.h>

#include "pc_money.h"
#include "../../port/rt/pause_row.h"

namespace vp {
namespace pe {

constexpr uint32_t kPcLayout = 0x9DF920, kPcEvent = 0x1B96760, kPcButtons = 0x22BEE30;
constexpr uint32_t kPcMenuEntry = 32;

void pc_menu_install(uint64_t image);
uint64_t pc_menu_call(PcCall which);
bool pc_menu_opens(uint64_t at, uint64_t size);
void pc_menu_frame();
void pc_menu_row(const RowWords& words, void (*chosen)());

constexpr int kModRows = 5;
const char* pc_menu_mod_label(int slot);
void pc_menu_mod_row(int slot, bool on);
bool pc_menu_mod_listed(int slot);
uint32_t pc_menu_mod_picked();
bool pc_menu_on();

}
}
