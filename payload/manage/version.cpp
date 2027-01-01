#include "version.h"

#include <ctype.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include <algorithm>
#include <map>

#include "rules.h"

namespace manage {
namespace {

constexpr size_t kMostText = 24, kMostFile = 8192, kMostCard = 65536, kLeastName = 4;
constexpr int kDeepestNote = 3;
constexpr uint32_t kPeAt = 0x3c, kPe64 = 0x20b, kResources = 2, kVersionCard = 16, kFolderBit = 0x80000000u;

std::string number_at(const std::string& s, size_t at) {
    if (at < s.size() && (s[at] == 'v' || s[at] == 'V')) at++;
    size_t to = at;
    int dots = 0;
    for (; to < s.size() && to - at <= kMostText; to++) {
        const unsigned char c = static_cast<unsigned char>(s[to]);
        if (c == '.') dots++;
        else if (!isdigit(c) && !(to > at && dots && (isalpha(c) || c == '-' || c == '+'))) break;
    }
    while (to > at && !isalnum(static_cast<unsigned char>(s[to - 1]))) to--;
    const std::string out = s.substr(at, to - at);
    if (out.size() > kMostText || !dots || out.find('.') == std::string::npos || !isdigit(static_cast<unsigned char>(out.empty() ? 0 : out[0]))) return {};
    return out.find_first_of("123456789") == std::string::npos ? std::string() : out;
}
std::string without_tail(std::string v) {
    if (std::count(v.begin(), v.end(), '.') == 3 && v.size() > 2 && !v.compare(v.size() - 2, 2, ".0")) v.resize(v.size() - 2);
    return v;
}

class Image {
public:
    explicit Image(const std::string& path) : fd_(open(path.c_str(), O_RDONLY | O_NOFOLLOW)) {}
    ~Image() { if (fd_ >= 0) close(fd_); }
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;

    std::string card() {
        uint32_t pe = 0, head = 0;
        uint16_t sections = 0, optional = 0, magic = 0;
        if (fd_ < 0 || !get(kPeAt, &pe) || !get(uint64_t{pe} + 6, &sections) || !get(uint64_t{pe} + 20, &optional) || !get(uint64_t{pe} + 24, &magic)) return {};
        if (magic != kPe64 || !get(uint64_t{pe} + 24 + 112 + 8 * kResources, &head) || !head) return {};
        table_ = uint64_t{pe} + 24 + optional, sections_ = sections;
        const uint64_t root = file_at(head);
        uint32_t at = 0, spot[2];
        if (!root || !child(root, 0, kVersionCard, &at)) return {};
        for (int level = 0; level < 2 && at & kFolderBit; level++) if (!child(root, at & ~kFolderBit, 0, &at)) return {};
        if (at & kFolderBit || !get(root + at, &spot)) return {};
        const uint64_t from = file_at(spot[0]);
        if (!from || !spot[1] || spot[1] > kMostCard) return {};
        std::string out(spot[1], 0);
        return read_all(from, &out[0], out.size()) ? out : std::string();
    }

private:
    bool read_all(uint64_t at, void* to, size_t n) { return pread(fd_, to, n, static_cast<off_t>(at)) == static_cast<ssize_t>(n); }
    template <class T> bool get(uint64_t at, T* to) { return read_all(at, to, sizeof *to); }
    uint64_t file_at(uint32_t rva) {
        for (uint32_t i = 0; i < sections_; i++) {
            uint32_t s[4];
            if (!get(table_ + 40 * uint64_t{i} + 8, &s)) return 0;
            if (rva >= s[1] && rva - s[1] < s[2]) return uint64_t{s[3]} + (rva - s[1]);
        }
        return 0;
    }
    bool child(uint64_t root, uint32_t folder, uint32_t id, uint32_t* out) {
        uint16_t count[2];
        if (!get(root + folder + 12, &count)) return false;
        for (uint32_t i = 0; i < uint32_t{count[0]} + count[1]; i++) {
            uint32_t entry[2];
            if (!get(root + folder + 16 + 8 * uint64_t{i}, &entry)) return false;
            if (!id || entry[0] == id) { *out = entry[1]; return true; }
        }
        return false;
    }
    int fd_;
    uint64_t table_ = 0;
    uint32_t sections_ = 0;
};

std::string from_card(const std::string& path) {
    const std::string card = Image(path).card();
    for (const char* const key : {"ProductVersion", "FileVersion"}) {
        std::string wide;
        for (const char* c = key; *c; c++) wide += *c, wide += '\0';
        size_t at = card.find(wide + std::string(2, '\0'));
        if (at == std::string::npos) continue;
        std::string text;
        for (at += wide.size() + 2; at + 1 < card.size() && !card[at] && !card[at + 1]; at += 2) {}
        for (; at + 1 < card.size() && card[at] && !card[at + 1] && text.size() <= kMostText; at += 2) text += card[at];
        const std::string v = without_tail(number_at(text, 0));
        if (!v.empty()) return v;
    }
    return {};
}

std::string start_of(const std::string& path) {
    std::string out(kMostFile, 0);
    const int fd = open(path.c_str(), O_RDONLY | O_NOFOLLOW);
    const ssize_t n = fd >= 0 ? read(fd, &out[0], out.size()) : 0;
    if (fd >= 0) close(fd);
    out.resize(n > 0 ? static_cast<size_t>(n) : 0);
    return out;
}
std::string from_key(const std::string& text) {
    const std::string low = lower(text), key = "version";
    for (size_t at = 0; (at = low.find(key, at)) != std::string::npos; at += key.size()) {
        size_t before = at, to = at + key.size();
        while (before && strchr(" \t\"'", low[before - 1])) before--;
        if (before && !strchr("\n\r{,", low[before - 1])) continue;
        while (to < low.size() && strchr(" \t\"'", low[to])) to++;
        if (to >= low.size() || (low[to] != '=' && low[to] != ':')) continue;
        for (to++; to < low.size() && strchr(" \t\"'", low[to]);) to++;
        const std::string v = number_at(text, to);
        if (!v.empty()) return v;
    }
    return {};
}
bool same_name(const std::string& a, const std::string& b) {
    const size_t n = std::min(a.size(), b.size());
    return n >= kLeastName && !a.compare(0, n, b, 0, n);
}
std::string from_title(const std::string& text, const std::vector<std::string>& names) {
    const size_t from = text.find_first_not_of("\xef\xbb\xbf \t\r\n#*=");
    if (from == std::string::npos) return {};
    const std::string line = text.substr(from, text.find_first_of("\r\n", from) - from);
    for (size_t at = 1; at < line.size(); at++) {
        if (isalnum(static_cast<unsigned char>(line[at - 1])) || line[at - 1] == '.') continue;
        const std::string v = number_at(line, at), title = v.empty() ? v : plain_name(line.substr(0, at));
        if (v.empty()) continue;
        return std::any_of(names.begin(), names.end(), [&](const std::string& n) { return same_name(title, n); }) ? v : std::string();
    }
    return {};
}

bool starts(const std::string& s, const char* with) { return !s.compare(0, strlen(with), with); }
bool is_manifest(const std::string& name) {
    return name.find("manifest") != std::string::npos || starts(name, "modinfo") || starts(name, "mod.") || rules_ends(name.c_str(), ".mod.json") || name == "package.json";
}
bool is_readme(const std::string& name) { return starts(name, "readme") || starts(name, "leggimi") || starts(name, "leeme") || starts(name, "liesmich") || starts(name, "lisezmoi"); }

std::string base_name(const std::string& path) { return path.substr(path.rfind('/') + 1); }
std::string folder_name(const std::string& path) {
    const size_t cut = path.rfind('/');
    return cut == std::string::npos ? std::string() : base_name(path.substr(0, cut));
}

std::string manifest_text(const Unit& u, const std::string& path, std::map<std::string, std::string>* cache) {
    const auto found = cache->find(path);
    if (found != cache->end()) return found->second;
    const std::string text = start_of(join(u.folder, path));
    cache->emplace(path, text);
    return text;
}

std::string from_notes(const Unit& u, const std::vector<Leaf>& leaves, bool manifests, std::map<std::string, std::string>* manifest_cache) {
    std::vector<std::string> paths;
    for (const Leaf& l : leaves) {
        const std::string name = lower(base_name(l.name));
        if (!l.folder && std::count(l.name.begin(), l.name.end(), '/') <= kDeepestNote && (manifests ? is_manifest(name) : is_readme(name))) paths.push_back(l.name);
    }
    std::stable_sort(paths.begin(), paths.end(), [](const std::string& a, const std::string& b) { return std::count(a.begin(), a.end(), '/') < std::count(b.begin(), b.end(), '/'); });
    std::string found;
    for (const std::string& path : paths) {
        const std::string text = manifests ? manifest_text(u, path, manifest_cache) : start_of(join(u.folder, path));
        std::string v = manifests ? from_key(text) : std::string();
        if (v.empty()) v = from_title(text, {plain_name(u.name), plain_name(folder_name(path))});
        if (v.empty()) continue;
        if (!found.empty() && v != found) return {};
        found = v;
    }
    return found;
}


class JsonReader {
public:
    explicit JsonReader(const std::string& input) : input_(input) {}

    std::string description() {
        whitespace();
        if (!take('{')) return {};
        whitespace();
        bool have = false, invalid = false;
        std::string found;
        if (!take('}')) {
            for (;;) {
                std::string key;
                if (!string(&key)) return {};
                whitespace();
                if (!take(':')) return {};
                whitespace();
                if (key == "description") {
                    std::string value;
                    if (!string(&value) || value.size() > 512) invalid = true;
                    else if (have) invalid = true;
                    else found = value, have = true;
                } else if (!value(0)) return {};
                whitespace();
                if (take('}')) break;
                if (!take(',')) return {};
                whitespace();
            }
        }
        whitespace();
        if (at_ != input_.size() || invalid || !have) return {};
        const size_t first = found.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return {};
        return found.substr(first, found.find_last_not_of(" \t\r\n") - first + 1);
    }

private:
    void whitespace() {
        while (at_ < input_.size() && (input_[at_] == ' ' || input_[at_] == '\t' || input_[at_] == '\r' || input_[at_] == '\n')) ++at_;
    }
    bool take(char c) {
        if (at_ >= input_.size() || input_[at_] != c) return false;
        ++at_;
        return true;
    }
    bool hex4(uint32_t* out) {
        if (input_.size() - at_ < 4) return false;
        uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = input_[at_++];
            const int digit = c >= '0' && c <= '9' ? c - '0' :
                              c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                              c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0) return false;
            value = value * 16 + static_cast<uint32_t>(digit);
        }
        *out = value;
        return true;
    }
    bool append_utf8(std::string* out, uint32_t cp) {
        if (cp <= 0x7f) out->push_back(static_cast<char>(cp));
        else if (cp <= 0x7ff) {
            out->push_back(static_cast<char>(0xc0 | (cp >> 6)));
            out->push_back(static_cast<char>(0x80 | (cp & 0x3f)));
        } else if (cp <= 0xffff) {
            out->push_back(static_cast<char>(0xe0 | (cp >> 12)));
            out->push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
            out->push_back(static_cast<char>(0x80 | (cp & 0x3f)));
        } else if (cp <= 0x10ffff) {
            out->push_back(static_cast<char>(0xf0 | (cp >> 18)));
            out->push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3f)));
            out->push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
            out->push_back(static_cast<char>(0x80 | (cp & 0x3f)));
        } else return false;
        return out->size() <= kMostFile;
    }
    bool string(std::string* out) {
        if (!take('"')) return false;
        out->clear();
        while (at_ < input_.size()) {
            const unsigned char c = static_cast<unsigned char>(input_[at_++]);
            if (c == '"') return true;
            if (c < 0x20) return false;
            if (c != '\\') {
                out->push_back(static_cast<char>(c));
                if (out->size() > kMostFile) return false;
                continue;
            }
            if (at_ >= input_.size()) return false;
            const char escaped = input_[at_++];
            if (escaped == '"' || escaped == '\\' || escaped == '/') out->push_back(escaped);
            else if (escaped == 'b') out->push_back('\b');
            else if (escaped == 'f') out->push_back('\f');
            else if (escaped == 'n') out->push_back('\n');
            else if (escaped == 'r') out->push_back('\r');
            else if (escaped == 't') out->push_back('\t');
            else if (escaped == 'u') {
                uint32_t cp = 0;
                if (!hex4(&cp)) return false;
                if (cp >= 0xd800 && cp <= 0xdbff) {
                    if (input_.size() - at_ < 6 || input_[at_] != '\\' || input_[at_ + 1] != 'u') return false;
                    at_ += 2;
                    uint32_t low = 0;
                    if (!hex4(&low) || low < 0xdc00 || low > 0xdfff) return false;
                    cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
                } else if (cp >= 0xdc00 && cp <= 0xdfff) return false;
                if (!append_utf8(out, cp)) return false;
            } else return false;
            if (out->size() > kMostFile) return false;
        }
        return false;
    }
    bool number() {
        const size_t begin = at_;
        take('-');
        if (!take('0')) {
            if (at_ >= input_.size() || input_[at_] < '1' || input_[at_] > '9') return false;
            while (at_ < input_.size() && input_[at_] >= '0' && input_[at_] <= '9') ++at_;
        } else if (at_ < input_.size() && input_[at_] >= '0' && input_[at_] <= '9') return false;
        if (take('.')) {
            const size_t digits = at_;
            while (at_ < input_.size() && input_[at_] >= '0' && input_[at_] <= '9') ++at_;
            if (digits == at_) return false;
        }
        if (take('e') || take('E')) {
            if (!take('+')) take('-');
            const size_t digits = at_;
            while (at_ < input_.size() && input_[at_] >= '0' && input_[at_] <= '9') ++at_;
            if (digits == at_) return false;
        }
        return at_ > begin;
    }
    bool literal(const char* word) {
        for (const char* c = word; *c; ++c) if (at_ >= input_.size() || input_[at_++] != *c) return false;
        return true;
    }
    bool value(unsigned depth) {
        if (depth > 16 || at_ >= input_.size()) return false;
        if (input_[at_] == '"') { std::string ignored; return string(&ignored); }
        if (take('{')) {
            whitespace();
            if (take('}')) return true;
            for (;;) {
                std::string key;
                if (!string(&key)) return false;
                whitespace();
                if (!take(':')) return false;
                whitespace();
                if (!value(depth + 1)) return false;
                whitespace();
                if (take('}')) return true;
                if (!take(',')) return false;
                whitespace();
            }
        }
        if (take('[')) {
            whitespace();
            if (take(']')) return true;
            for (;;) {
                if (!value(depth + 1)) return false;
                whitespace();
                if (take(']')) return true;
                if (!take(',')) return false;
                whitespace();
            }
        }
        if (input_[at_] == 't') return literal("true");
        if (input_[at_] == 'f') return literal("false");
        if (input_[at_] == 'n') return literal("null");
        return number();
    }

    const std::string& input_;
    size_t at_ = 0;
};

std::string description_in(const std::string& text) {
    if (text.empty() || text.size() > kMostFile) return {};
    return JsonReader(text).description();
}

}

std::string plain_name(const std::string& name) {
    std::string out;
    for (const char c : lower(name)) if (isalnum(static_cast<unsigned char>(c))) out += c;
    return out;
}

ModMetadata metadata_of(const Unit& u, const std::vector<Leaf>& leaves) {
    ModMetadata result;
    std::map<std::string, std::string> manifest_cache;
    if (u.kind != Kind::Archive && !u.name.empty()) {
        std::vector<std::string> code;
        for (const Leaf& l : leaves) if (!l.folder && rules_is_code(l.name.c_str())) code.push_back(l.name);
        std::map<std::string, std::string> cards;
        bool version_found = false;
        for (const std::string& path : code)
            if (code.size() == 1 || plain_name(stem_of(base_name(path))) == plain_name(u.name)) {
                const std::string v = from_card(join(u.folder, path));
                cards.emplace(path, v);
                if (!v.empty()) { result.version = v; version_found = true; break; }
            }
        if (!version_found) {
            for (const bool manifests : {true, false}) {
                const std::string v = from_notes(u, leaves, manifests, &manifest_cache);
                if (!v.empty()) { result.version = v; break; }
            }
            if (result.version.empty()) {
                std::string all;
                for (const std::string& path : code) {
                    const auto found = cards.find(path);
                    const std::string v = found == cards.end() ? from_card(join(u.folder, path)) : found->second;
                    if (v.empty() || (!all.empty() && v != all)) { all.clear(); break; }
                    all = v;
                }
                result.version = all;
            }
        }
    }

    std::vector<std::string> paths;
    for (const Leaf& leaf : leaves) {
        const std::string name = lower(base_name(leaf.name));
        if (!leaf.folder && std::count(leaf.name.begin(), leaf.name.end(), '/') <= kDeepestNote && is_manifest(name))
            paths.push_back(leaf.name);
    }
    std::stable_sort(paths.begin(), paths.end(), [](const std::string& a, const std::string& b) {
        return std::count(a.begin(), a.end(), '/') < std::count(b.begin(), b.end(), '/');
    });
    for (const std::string& path : paths) {
        const std::string text = manifest_text(u, path, &manifest_cache);
        const std::string description = description_in(text);
        if (description.empty()) continue;
        if (!result.description.text.empty() && result.description.text != description) {
            result.description = {};
            break;
        }
        if (result.description.text.empty()) result.description = {description, path};
    }
    return result;
}

std::string version_of(const Unit& u, const std::vector<Leaf>& leaves) {
    return metadata_of(u, leaves).version;
}

ModDescription description_of(const Unit& u, const std::vector<Leaf>& leaves) {
    return metadata_of(u, leaves).description;
}

}
