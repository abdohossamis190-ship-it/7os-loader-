#include "zip.h"

#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>

#include "convert.h"
#include "inflate.h"

namespace convert {
namespace {

constexpr std::uint32_t kEnd = 0x06054b50, kCentral = 0x02014b50, kLocal = 0x04034b50;
constexpr size_t kEndSize = 22, kCentralSize = 46, kLocalSize = 30, kComment = 0xFFFF;
constexpr std::uint32_t kMostDirectory = 16 << 20, kMostFile = 64 << 20;
enum { kStored = 0, kDeflated = 8 };

struct Fd {
    int fd;
    explicit Fd(const std::string& path) : fd(open(path.c_str(), O_RDONLY | O_NOFOLLOW)) {}
    ~Fd() { if (fd >= 0) close(fd); }
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;
    bool read(std::uint64_t at, void* out, size_t n) const {
        for (std::uint8_t* to = static_cast<std::uint8_t*>(out); n;) {
            const ssize_t got = pread(fd, to, n, static_cast<off_t>(at));
            if (got <= 0) return false;
            to += got, at += static_cast<std::uint64_t>(got), n -= static_cast<size_t>(got);
        }
        return true;
    }
};
template <class T> T at(const std::uint8_t* p) { T v; memcpy(&v, p, sizeof v); return v; }

}

std::vector<Zipped> zip_list(const std::string& path) {
    const Fd f(path);
    struct stat st;
    if (f.fd < 0 || fstat(f.fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 0 || static_cast<std::uint64_t>(st.st_size) < kEndSize) return {};
    const std::uint64_t size = static_cast<std::uint64_t>(st.st_size);
    Bytes tail(static_cast<size_t>(std::min<std::uint64_t>(size, kEndSize + kComment)));
    if (!f.read(size - tail.size(), tail.data(), tail.size())) return {};
    size_t end = tail.size() - kEndSize + 1;
    while (end && at<std::uint32_t>(&tail[end - 1]) != kEnd) end--;
    if (!end--) return {};
    const std::uint32_t length = at<std::uint32_t>(&tail[end + 12]), from = at<std::uint32_t>(&tail[end + 16]);
    if (length > kMostDirectory || std::uint64_t{from} + length > size) return {};
    Bytes dir(length);
    if (!f.read(from, dir.data(), length)) return {};
    std::vector<Zipped> out;
    for (size_t i = 0; i + kCentralSize <= dir.size() && at<std::uint32_t>(&dir[i]) == kCentral;) {
        const std::uint8_t* const e = &dir[i];
        const size_t name = at<std::uint16_t>(e + 28), more = size_t{at<std::uint16_t>(e + 30)} + at<std::uint16_t>(e + 32);
        if (name > dir.size() - i - kCentralSize || more > dir.size() - i - kCentralSize - name) break;
        out.push_back({std::string(reinterpret_cast<const char*>(e) + kCentralSize, name), at<std::uint16_t>(e + 10), at<std::uint32_t>(e + 20), at<std::uint32_t>(e + 24), at<std::uint32_t>(e + 42)});
        i += kCentralSize + name + more;
    }
    return out;
}

bool zip_read(const std::string& path, const Zipped& file, std::string* out) {
    const Fd f(path);
    std::uint8_t head[kLocalSize];
    if (f.fd < 0 || !file.size || file.size > kMostFile || file.stored > kMostFile || !f.read(file.header, head, sizeof head) || at<std::uint32_t>(head) != kLocal) return false;
    Bytes stored(file.stored);
    if (!f.read(std::uint64_t{file.header} + kLocalSize + at<std::uint16_t>(head + 26) + at<std::uint16_t>(head + 28), stored.data(), stored.size())) return false;
    out->resize(file.size);
    if (file.method == kStored && file.stored == file.size) return memcpy(&(*out)[0], stored.data(), stored.size()), true;
    return file.method == kDeflated && inflate_raw(stored.data(), stored.size(), &(*out)[0], out->size());
}

}
