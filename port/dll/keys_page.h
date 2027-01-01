#pragma once
#include <stdint.h>

#include "mod_list.h"

namespace vp {

void keys_page_open(const ListedMod* mod);
bool keys_page_is_open();
void keys_page_close();
void keys_page_step(uint32_t hit);
bool keys_page_hears();
void keys_page_hear(uint32_t held);
struct KeysRow { char key[40]; char button[96]; bool asked, chosen; };
struct KeysView {
    char title[64], note[120];
    bool bad;
    int first, count;
    KeysRow row[8];
    int rows;
    bool opener;
};
void keys_page_view(KeysView* out);

}
