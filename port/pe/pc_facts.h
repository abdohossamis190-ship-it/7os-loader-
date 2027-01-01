// Partly from GoodLoader, by xS3Cx (GPL-3.0), itself made from VIModLoader 0.34. Modified in 2027. See THIRD-PARTY.md.
#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

constexpr uint32_t kWinMajor = 10, kWinMinor = 0, kWinBuild = 22631, kWinPlatform = 2;
constexpr uint32_t kCores = 1;
constexpr uint64_t kCoreMask = (1u << kCores) - 1;
constexpr uint64_t kMemory = 16ull << 30;
constexpr char kComputer[] = "GAMEPC";

}
}
