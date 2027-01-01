#include "files.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>

namespace manage {
namespace {

constexpr size_t kChunk = 1 << 20;

bool is_part_folder(const char* name) {
    if (strncmp(name, ".part", 5)) return false;
    const char* p = name + 5;
    if (!*p) return false;
    for (; *p; ++p) if (*p < '0' || *p > '9') return false;
    return true;
}

Why write_why() { return errno == ENOSPC || errno == EDQUOT || errno == EFBIG ? "room" : "write"; }
bool look_at(const std::string& path, struct stat* st) { return !lstat(path.c_str(), st); }

Why walk_in(const std::string& folder, const std::string& as, int depth, std::vector<Leaf>* out) {
    if (depth > kDeepest) return "many_files";
    // Read each directory once. names_in() first stats the directory and then
    // opens it, which is avoidable on slow USB filesystems. Keep .partN model
    // folders and deterministic ordering, but use dirent type hints to avoid
    // an extra lstat for known directories.
    struct Entry { std::string name; unsigned char type; };
    std::vector<Entry> entries;
    DIR* const d = opendir(folder.c_str());
    if (!d) return "lost";
    while (const dirent* const e = readdir(d)) {
        if (e->d_name[0] != '.' || is_part_folder(e->d_name))
            entries.push_back({e->d_name, e->d_type});
    }
    closedir(d);
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.name < b.name; });
    for (const Entry& e : entries) {
        const std::string path = join(folder, e.name), inner = as + e.name;
#ifdef DT_DIR
        if (e.type == DT_DIR) {
            if (out->size() >= kMostFiles) return "many_files";
            out->push_back({inner, 0, true});
            if (Why why = walk_in(path, inner + "/", depth + 1, out)) return why;
            continue;
        }
#endif
        struct stat st;
        if (!look_at(path, &st)) return "lost";
        if (!S_ISDIR(st.st_mode) && !S_ISREG(st.st_mode)) continue;
        if (out->size() >= kMostFiles) return "many_files";
        const bool is_folder = S_ISDIR(st.st_mode);
        out->push_back({inner, S_ISREG(st.st_mode) ? static_cast<uint64_t>(st.st_size) : 0, is_folder});
        if (is_folder) if (Why why = walk_in(path, inner + "/", depth + 1, out)) return why;
    }
    return nullptr;
}

}

std::string join(const std::string& folder, const std::string& name) { return name.empty() ? folder : folder + "/" + name; }

std::vector<std::string> names_in(const std::string& folder) {
    std::vector<std::string> out;
    DIR* const d = is_real_folder(folder) ? opendir(folder.c_str()) : nullptr;
    while (const dirent* const e = d ? readdir(d) : nullptr) if (e->d_name[0] != '.' || is_part_folder(e->d_name)) out.emplace_back(e->d_name);
    if (d) closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}
bool is_real_folder(const std::string& path) { struct stat st; return look_at(path, &st) && S_ISDIR(st.st_mode); }
bool is_there(const std::string& path) { struct stat st; return look_at(path, &st); }
uint64_t change_time(const std::string& path) {
    struct stat st;
    if (!look_at(path, &st)) return 0;
    // Mix multiple metadata fields so same-second edits and replacements are
    // visible to the periodic catalogue refresh, not just timestamp changes.
    uint64_t value = static_cast<uint64_t>(st.st_mtime) + 1;
    value = value * 1099511628211ull ^ static_cast<uint64_t>(st.st_ctime);
    value = value * 1099511628211ull ^ static_cast<uint64_t>(st.st_size);
    value = value * 1099511628211ull ^ static_cast<uint64_t>(st.st_ino);
    value = value * 1099511628211ull ^ static_cast<uint64_t>(st.st_dev);
    return value ? value : 1;
}

Why walk(const std::string& folder, std::vector<Leaf>* out) { return walk_in(folder, "", 0, out); }

bool make_folders(const std::string& path) {
    for (size_t at = 0; at != std::string::npos;) {
        at = path.find('/', at + 1);
        mkdir(path.substr(0, at).c_str(), 0777);
    }
    return is_real_folder(path);
}

Why move_to(const std::string& from, const std::string& to) {
    if (is_there(to)) return "exists";
    return rename(from.c_str(), to.c_str()) ? (errno == ENOENT ? "gone" : "write") : nullptr;
}

Why copy_file(const std::string& from, uint64_t size, const std::string& to, Meter* meter) {
    static thread_local std::vector<char> room(kChunk);
    const int fd = open(from.c_str(), O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return "lost";
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 0 || static_cast<uint64_t>(st.st_size) != size) {
        close(fd);
        return "lost";
    }
    Output out;
    Why why = out.open(to);
    const bool created = !why;
    uint64_t left = size;
    while (!why && left) {
        const ssize_t n = read(fd, room.data(), static_cast<size_t>(std::min<uint64_t>(left, room.size())));
        if (n < 0 && errno == EINTR) continue;
        why = meter->stop ? "stopped" : n <= 0 ? "lost" : out.write(room.data(), static_cast<size_t>(n));
        if (!why) left -= static_cast<uint64_t>(n), meter->done += static_cast<uint64_t>(n);
    }
    if (close(fd) && !why) why = "lost";
    const Why ended = out.close();
    if (!why) why = ended;
    if (why && created) unlink(to.c_str());
    return why;
}

Why remove_all(const std::string& path, const std::atomic<bool>& stop) {
    struct stat st;
    if (!look_at(path, &st)) return nullptr;
    if (S_ISDIR(st.st_mode)) {
        std::vector<std::string> names;
        DIR* const d = opendir(path.c_str());
        while (const dirent* const e = d ? readdir(d) : nullptr) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) names.emplace_back(e->d_name);
        if (d) closedir(d);
        for (const std::string& name : names) {
            if (stop) return "stopped";
            if (Why why = remove_all(join(path, name), stop)) return why;
        }
        return rmdir(path.c_str()) ? "write" : nullptr;
    }
    return unlink(path.c_str()) ? "write" : nullptr;
}

Why Output::open(const std::string& path) {
    fd_ = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0666);
    return fd_ < 0 ? write_why() : nullptr;
}
Why Output::write(const void* from, size_t n) {
    for (const char* at = static_cast<const char*>(from); n;) {
        const ssize_t put = ::write(fd_, at, n);
        if (put < 0 && errno == EINTR) continue;
        if (put <= 0) return write_why();
        at += put, n -= static_cast<size_t>(put);
    }
    return nullptr;
}
Why Output::close() {
    const int fd = fd_;
    fd_ = -1;
    if (fd < 0) return nullptr;
    int synced;
    do { synced = fsync(fd); } while (synced && errno == EINTR);
    const int closed = ::close(fd);
    return synced || closed ? write_why() : nullptr;
}
Output::~Output() { if (fd_ >= 0) ::close(fd_); }

}
