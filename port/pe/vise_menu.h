#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {
namespace pe {

constexpr int kMenuPages = 64, kMenuRows = 512, kMenuOptions = 64;
constexpr size_t kMenuId = 65, kMenuLabel = 81, kMenuAbout = 241;

enum class MenuKind : uint8_t { Action, Toggle, Int, Float, List, Header, Info };

struct MenuPage {
    uint64_t handle;
    const void* owner;
    char id[kMenuId], title[kMenuLabel], about[kMenuAbout];
};
struct MenuRow {
    uint64_t handle;
    const void* owner;
    void *fn, *user;
    double value, least, most, step;
    char* options;
    uint32_t due;
    MenuKind kind;
    bool hidden;
    char page[kMenuId], label[kMenuLabel], about[kMenuAbout];
};

uint32_t menu_version();
int menu_page_count();
const MenuPage& menu_page(int i);
int menu_row_count();
const MenuRow& menu_row(int i);
const char* menu_option(const MenuRow& row, int i);
int menu_decimals(const MenuRow& row);
const char* menu_module(const void* owner);

bool menu_put(uint64_t row, double value);
void menu_shown(bool open);
bool menu_is_shown();

struct Table;
const Table* vise_menu_table();
void vise_menu_frame();
void vise_menu_diagnostics(int runtime, int watcher, int loaded, int failed, int scripts, const char* watch_result, const char* watch_path, const char* fs_result);
void vise_menu_execution(uint64_t tick_calls);
void vise_menu_luau_scripts(int active, int errors, const char* status);
void vise_menu_plugins(const char* const* names, const char* const* details, int count);
void vise_menu_packages();
void vise_menu_forget(const void* owner);

}
}
