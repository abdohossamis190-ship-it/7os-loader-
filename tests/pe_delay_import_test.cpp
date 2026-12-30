#include "../port/pe/image.h"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace vp::pe;

namespace {
constexpr uint32_t kPeAt = 0x80;
constexpr uint32_t kRawAt = 0x200;
constexpr uint32_t kSectionRva = 0x1000;
constexpr uint32_t kSectionRawSize = 0x400;
constexpr uint32_t kImageSize = 0x2000;
constexpr uintptr_t kResolved = 0x12345678;

template <typename T>
void put(std::vector<uint8_t>& bytes, size_t at, T value) {
    assert(at + sizeof(T) <= bytes.size());
    std::memcpy(bytes.data() + at, &value, sizeof(T));
}

void put_text(std::vector<uint8_t>& bytes, size_t at, const char* value) {
    const size_t n = std::strlen(value) + 1;
    assert(at + n <= bytes.size());
    std::memcpy(bytes.data() + at, value, n);
}

std::vector<uint8_t> make_pe(bool rva_based) {
    std::vector<uint8_t> file(kRawAt + kSectionRawSize, 0);
    put<uint16_t>(file, 0, 0x5a4d);                 // MZ
    put<uint32_t>(file, 0x3c, kPeAt);
    put<uint32_t>(file, kPeAt, 0x00004550);        // PE\0\0
    put<uint16_t>(file, kPeAt + 4, 0x8664);        // AMD64
    put<uint16_t>(file, kPeAt + 6, 1);             // one section
    put<uint16_t>(file, kPeAt + 20, 240);          // PE32+ optional header size

    const size_t opt = kPeAt + 24;
    put<uint16_t>(file, opt, 0x20b);               // PE32+
    put<uint32_t>(file, opt + 16, 0);              // no entry point
    put<uint64_t>(file, opt + 24, 0x180000000ull); // image base
    put<uint32_t>(file, opt + 56, kImageSize);
    put<uint32_t>(file, opt + 60, 0x200);
    put<uint32_t>(file, opt + 108, 16);            // data directories

    const size_t dirs = opt + 112;
    put<uint32_t>(file, dirs + 13 * 8, 0x1100);    // delay import directory RVA
    put<uint32_t>(file, dirs + 13 * 8 + 4, 64);    // descriptor + terminator

    const size_t section = opt + 240;
    std::memcpy(file.data() + section, ".rdata", 6);
    put<uint32_t>(file, section + 8, kSectionRawSize);
    put<uint32_t>(file, section + 12, kSectionRva);
    put<uint32_t>(file, section + 16, kSectionRawSize);
    put<uint32_t>(file, section + 20, kRawAt);

    const size_t descriptor = kRawAt + (0x1100 - kSectionRva);
    put<uint32_t>(file, descriptor, rva_based ? 1u : 0u);
    put<uint32_t>(file, descriptor + 4, 0x1140);   // DLL name
    put<uint32_t>(file, descriptor + 12, 0x1160); // IAT
    put<uint32_t>(file, descriptor + 16, 0x1180); // INT
    put_text(file, kRawAt + (0x1140 - kSectionRva), "kernel32.dll");
    put<uint64_t>(file, kRawAt + (0x1180 - kSectionRva), 0x11a0);
    put<uint64_t>(file, kRawAt + (0x1180 - kSectionRva) + 8, 0);
    put<uint16_t>(file, kRawAt + (0x11a0 - kSectionRva), 0); // hint
    put_text(file, kRawAt + (0x11a0 - kSectionRva) + 2, "TestDelayFunction");
    return file;
}

void* resolve_test(const char* dll, const char* name, uint32_t ordinal) {
    assert(std::strcmp(dll, "kernel32.dll") == 0);
    assert(name && std::strcmp(name, "TestDelayFunction") == 0);
    assert(ordinal == 0);
    return reinterpret_cast<void*>(kResolved);
}
}

int main() {
    {
        auto file = make_pe(true);
        std::vector<uint8_t> room(kImageSize);
        Image image{};
        const Status status = image_load(file.data(), file.size(), room.data(), room.size(), resolve_test, &image);
        assert(status == Status::Ok);
        const auto* iat = reinterpret_cast<const uint64_t*>(image.base + 0x1160);
        assert(iat[0] == kResolved);
        assert(iat[1] == 0);
    }
    {
        auto file = make_pe(false);
        std::vector<uint8_t> room(kImageSize);
        Image image{};
        const Status status = image_load(file.data(), file.size(), room.data(), room.size(), resolve_test, &image);
        assert(status == Status::BadImport);
    }
    std::puts("PE delay-import tests passed");
    return 0;
}
