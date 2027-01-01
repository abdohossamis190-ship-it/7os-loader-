#pragma once
#include "catalog.h"

namespace manage {

struct ModDescription { std::string text, source; };
struct ModMetadata { std::string version; ModDescription description; };

ModMetadata metadata_of(const Unit& u, const std::vector<Leaf>& leaves);

std::string version_of(const Unit& u, const std::vector<Leaf>& leaves);
ModDescription description_of(const Unit& u, const std::vector<Leaf>& leaves);
std::string plain_name(const std::string& name);

}
