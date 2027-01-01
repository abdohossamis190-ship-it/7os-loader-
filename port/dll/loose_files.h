#pragma once
#include <stdint.h>

namespace vp {

struct LooseItem { const char* path; bool added; };
bool loose_item(int n, LooseItem* out);

}
