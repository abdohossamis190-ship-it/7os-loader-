#include "sound.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>

namespace {

void put16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>(value));
    out.push_back(static_cast<uint8_t>(value >> 8));
}
void put32(std::vector<uint8_t>& out, uint32_t value) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(value >> (i * 8)));
}
void patch32(std::vector<uint8_t>& out, size_t at, uint32_t value) {
    for (int i = 0; i < 4; ++i) out[at + i] = static_cast<uint8_t>(value >> (i * 8));
}
void chunk(std::vector<uint8_t>& out, const char* name, const std::vector<uint8_t>& bytes) {
    out.insert(out.end(), name, name + 4);
    put32(out, static_cast<uint32_t>(bytes.size()));
    out.insert(out.end(), bytes.begin(), bytes.end());
    if (bytes.size() & 1u) out.push_back(0);
}

std::vector<uint8_t> wav(uint16_t kind = 1, uint16_t channels = 2,
                         uint16_t bits = 16, uint32_t rate = 48000,
                         const std::vector<uint8_t>& samples = {1, 0, 2, 0, 3, 0, 4, 0},
                         bool extensible = false) {
    std::vector<uint8_t> out{'R', 'I', 'F', 'F'};
    put32(out, 0);
    out.insert(out.end(), {'W', 'A', 'V', 'E'});

    std::vector<uint8_t> fmt;
    put16(fmt, extensible ? 0xFFFE : kind);
    put16(fmt, channels);
    put32(fmt, rate);
    const uint16_t block = static_cast<uint16_t>(channels * (bits / 8u));
    put32(fmt, rate * block);
    put16(fmt, block);
    put16(fmt, bits);
    if (extensible) {
        put16(fmt, 22);
        put16(fmt, bits);
        put32(fmt, channels == 1 ? 4 : 3);
        const uint8_t guid[16] = {
            static_cast<uint8_t>(kind), 0, 0, 0, 0, 0, 0x10, 0,
            0x80, 0, 0, 0xAA, 0, 0x38, 0x9B, 0x71
        };
        fmt.insert(fmt.end(), guid, guid + sizeof guid);
    }
    chunk(out, "fmt ", fmt);
    chunk(out, "data", samples);
    patch32(out, 4, static_cast<uint32_t>(out.size() - 8));
    return out;
}

bool parse(const std::vector<uint8_t>& bytes, vp::SoundFormat* format,
           const uint8_t** data, uint32_t* frames) {
    return vp::sound_wav(bytes.data(), bytes.size(), format, data, frames);
}

void expect_rejected(std::vector<uint8_t> bytes) {
    vp::SoundFormat format{};
    const uint8_t* data = nullptr;
    uint32_t frames = 0;
    assert(!parse(bytes, &format, &data, &frames));
}

} // namespace

int main() {
    vp::SoundFormat format{};
    const uint8_t* data = nullptr;
    uint32_t frames = 0;

    const auto pcm = wav();
    assert(parse(pcm, &format, &data, &frames));
    assert(format.rate == 48000 && format.channels == 2 && format.bits == 16 && !format.real);
    assert(frames == 2 && data == pcm.data() + 44);

    const auto floating = wav(3, 1, 32, 48000, {0, 0, 0, 0x3F});
    assert(parse(floating, &format, &data, &frames));
    assert(format.real && format.channels == 1 && format.bits == 32 && frames == 1);

    const auto extensible_pcm = wav(1, 2, 16, 48000, {1, 0, 2, 0, 3, 0, 4, 0}, true);
    assert(parse(extensible_pcm, &format, &data, &frames));
    assert(!format.real && frames == 2 && data == extensible_pcm.data() + 68 + 8);

    const auto extensible_float = wav(3, 2, 32, 48000,
                                      {0, 0, 0, 0x3F, 0, 0, 0, 0x3F}, true);
    assert(parse(extensible_float, &format, &data, &frames));
    assert(format.real && format.bits == 32 && frames == 1);

    auto bad_riff = pcm;
    patch32(bad_riff, 4, UINT32_MAX);
    expect_rejected(bad_riff);

    auto bad_chunk = pcm;
    patch32(bad_chunk, 40, UINT32_MAX);
    expect_rejected(bad_chunk);

    auto bad_block = pcm;
    bad_block[32] = 1;
    bad_block[33] = 0;
    expect_rejected(bad_block);

    auto bad_rate = pcm;
    patch32(bad_rate, 28, 1);
    expect_rejected(bad_rate);

    expect_rejected(wav(1, 2, 16, 48000, {1, 2, 3, 4, 5, 6, 7}));

    auto bad_guid = extensible_pcm;
    bad_guid[44] = 2;
    expect_rejected(bad_guid);

    auto short_extensible = extensible_pcm;
    patch32(short_extensible, 16, 26);
    expect_rejected(short_extensible);

    assert(!vp::sound_wav(pcm.data(), pcm.size(), nullptr, &data, &frames));
    assert(!vp::sound_wav(pcm.data(), pcm.size(), &format, nullptr, &frames));
    assert(!vp::sound_wav(pcm.data(), pcm.size(), &format, &data, nullptr));

    puts("audio core and WAV validation tests passed");
    return 0;
}
