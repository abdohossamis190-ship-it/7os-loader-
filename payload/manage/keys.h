#pragma once
#include "../../host/ui/mod_profile.h"
#include "catalog.h"

namespace manage {

std::string keys_id(const Unit& u);
std::string keys_common(const std::string& saves);
bool keys_read(const std::string& saves, bool asked, std::string* out);
std::string keys_of(const std::string& all, const std::string& id);
Why keys_save_common(const std::string& saves, const std::string& before, const std::string& after);
Why keys_save(const std::string& saves, const std::string& id, const std::string& before, const std::string& after);
uint64_t keys_stamp(const std::string& saves);

}
