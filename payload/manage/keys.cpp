#include "keys.h"

#include <errno.h>
#include <stdio.h>

namespace manage {
namespace {

namespace mk = vp::modkeys;

bool read_file(const std::string& path, size_t most, std::string* out) {
    out->clear();
    FILE* const f = fopen(path.c_str(), "rb");
    if (!f) return errno == ENOENT;
    out->resize(most + 1);
    const size_t n = fread(&(*out)[0], 1, out->size(), f);
    const bool good = !ferror(f) && n <= most;
    fclose(f), out->resize(good ? n : 0);
    return good;
}
bool write_file(const std::string& saves, const char* name, const std::string& body) {
    const std::string to = join(saves, name), aside = to + ".new";
    if (!make_folders(saves) || (remove(aside.c_str()) && errno != ENOENT)) return false;
    Output out;
    if (!out.open(aside) && !out.write(body.data(), body.size()) && !out.close() && !rename(aside.c_str(), to.c_str())) return true;
    return remove(aside.c_str()), false;
}

}

std::string keys_id(const Unit& u) {
    if (u.kind != Kind::Code || u.modules.empty() || u.pieces.empty()) return "";
    const std::string key = u.inner.empty() ? u.pieces[0] : u.inner + "/" + u.pieces[0];
    if (key.find_first_of("\t\r\n") != std::string::npos) return "";
    char id[mk::kId + 1];
    return mk::id_of(key.c_str(), u.live, id), id;
}
std::string keys_common(const std::string& saves) {
    std::string text;
    vp::KeyMap map;
    if (!read_file(join(saves, vp::kKeyMapSaved), vp::KeyMap::kCount, &text) || (!text.empty() && !map.decode(text.data(), text.size()))) return "";
    char out[vp::KeyMap::kCount + 1];
    return map.encode(out), out;
}
bool keys_read(const std::string& saves, bool asked, std::string* out) {
    if (read_file(join(saves, asked ? mk::kAskedSaved : mk::kSaved), mk::kMost * mk::kRecord, out) && mk::verify(out->data(), out->size(), asked)) return true;
    return out->clear(), false;
}
std::string keys_of(const std::string& all, const std::string& id) {
    const size_t at = mk::locate(all.data(), all.size(), id.c_str());
    const std::string codes = at < all.size() ? all.substr(at + mk::kId, mk::kWidth) : "";
    return codes.find_first_not_of('A' + mk::kSame) == std::string::npos ? "" : codes;
}
Why keys_save_common(const std::string& saves, const std::string& before, const std::string& after) {
    if (keys_common(saves) != before) return "changed";
    return write_file(saves, vp::kKeyMapSaved, after) ? nullptr : "savekeys";
}
Why keys_save(const std::string& saves, const std::string& id, const std::string& before, const std::string& after) {
    std::string all;
    if (!keys_read(saves, false, &all)) return "savekeys";
    const std::string now = keys_of(all, id);
    if ((now.empty() ? std::string(mk::kWidth, 'A' + mk::kSame) : now) != before) return "changed";
    const size_t at = mk::locate(all.data(), all.size(), id.c_str());
    if (at == all.size() && at >= mk::kMost * mk::kRecord) return "savekeys";
    all.replace(at, mk::kRecord, id + after + "\n");
    return mk::verify(all.data(), all.size()) && write_file(saves, mk::kSaved, all) ? nullptr : "savekeys";
}
uint64_t keys_stamp(const std::string& saves) {
    uint64_t sum = 0;
    for (const char* name : {vp::kKeyMapSaved, mk::kSaved, mk::kAskedSaved}) sum = sum * 31 + change_time(join(saves, name));
    return sum;
}

}
