#include "board.h"

#include <string.h>

#include "../screen/screen_text.h"
#include "keys.h"
#include "rules.h"

namespace manage {
namespace {

constexpr struct { const char* word; Verb verb; bool replace; } kWords[] = {
    {"look", Verb::Look, false}, {"on", Verb::On, false}, {"off", Verb::Off, false}, {"install", Verb::Install, false},
    {"replace", Verb::Install, true}, {"delete", Verb::Delete, false}, {"reset", Verb::Reset, false}, {"stop", Verb::Stop, false},
    {"keys", Verb::Keys, false}, {"allkeys", Verb::AllKeys, false},
    {"logo", Verb::Logo, false}, {"notices", Verb::Notices, false}};

const char* kind_name(Kind k) { return k == Kind::Code ? "code" : k == Kind::Models ? "models" : k == Kind::Archive ? "zip" : k == Kind::Language ? "language" : "other"; }

std::string pieces_json(const Unit& u) {
    std::string out = "[";
    for (const std::string& piece : u.pieces) out += (out.size() > 1 ? "," : "") + quoted(piece);
    return out + "]";
}

std::string modules_json(const Unit& u) {
    std::string out = "[";
    for (const std::string& module : u.modules) out += (out.size() > 1 ? "," : "") + quoted(module);
    return out + "]";
}

std::string row_json(const Row& r) {
    const Unit& u = r.unit;
    return "{\"id\":" + std::to_string(u.id) + ",\"name\":" + quoted(u.name) + ",\"kind\":\"" + kind_name(u.kind) + "\",\"size\":" + std::to_string(u.size) + ",\"version\":" + quoted(u.version) +
           ",\"description\":" + quoted(u.description) + ",\"descriptionSource\":" + quoted(u.description_source) + ",\"descriptionVerified\":" + (u.description.empty() ? "0" : "1") + ",\"on\":" + (u.on ? "1" : "0") + ",\"live\":" + (u.live ? "1" : "0") + ",\"unzip\":" + (u.zip.empty() ? "0" : "1") + ",\"saved\":" + (u.saved ? "1" : "0") +
           ",\"have\":" + quoted(r.have) + ",\"target\":" + quoted(u.target) + ",\"folder\":" + quoted(u.folder) + ",\"files\":" + pieces_json(u) + ",\"modules\":" + modules_json(u) + ",\"moduleCount\":" + std::to_string(u.modules.size()) + ",\"origin\":" + quoted(u.home.empty() ? "console" : "usb") +
           ",\"why\":" + quoted(u.why ? u.why : "") + ",\"what\":" + quoted(u.what) +
           ",\"keysId\":" + quoted(r.keys_id) + ",\"keys\":" + quoted(r.keys) + ",\"asked\":" + quoted(r.asked) + "}";
}
std::string rows_json(const std::vector<Row>& rows) {
    std::string out = "[";
    for (const Row& r : rows) out += (out.size() > 1 ? "," : "") + row_json(r);
    return out + "]";
}

bool read_keys(Verb verb, const std::string& text, Order* out) {
    namespace mk = vp::modkeys;
    const size_t name = verb == Verb::Keys ? mk::kId : 0, each = verb == Verb::Keys ? mk::kWidth : vp::KeyMap::kCount;
    if (text.size() != name + 2 * each || (name && !mk::is_id(text.data()))) return false;
    for (const size_t at : {name, name + each}) {
        vp::KeyMap map;
        if (name ? !mk::Profile::check(text.data() + at) : !map.decode(text.data() + at, each)) return false;
    }
    return *out = {verb, 0, false, text.substr(0, name), text.substr(name, each), text.substr(name + each)}, true;
}

}

const char* verb_name(Verb v) {
    for (const auto& w : kWords) if (w.verb == v) return w.word;
    return "";
}

bool read_order(const char* text, size_t size, Order* out) {
    const char* const gap = static_cast<const char*>(memchr(text, ' ', size));
    if (!gap) return false;
    const std::string word(text, static_cast<size_t>(gap - text)), digits(gap + 1, size - word.size() - 1);
    for (const auto& w : kWords) if (word == w.word && (w.verb == Verb::Keys || w.verb == Verb::AllKeys)) return read_keys(w.verb, digits, out);
    if (digits.empty() || digits.size() > 9 || digits.find_first_not_of("0123456789") != std::string::npos) return false;
    if ((word == "logo" || word == "notices") && digits != "0" && digits != "1") return false;
    for (const auto& w : kWords) if (word == w.word) return *out = {w.verb, static_cast<uint32_t>(std::stoul(digits)), w.replace}, true;
    return false;
}

std::string quoted(const std::string& s) {
    std::string room(s.size() * JSON_WORST + 2, 0);
    Text t = {&room[0], 0, room.size()};
    put_text(&t, s.c_str(), s.size());
    room.resize(t.used);
    return room;
}

bool rules_is_log(const std::string& name) { return rules_ends(name.c_str(), ".log"); }

const Row* Board::find(uint32_t id) const {
    for (const std::vector<Row>* const list : {&mods, &usb}) for (const Row& r : *list) if (r.unit.id == id) return &r;
    return nullptr;
}

std::string Board::json(const char* busy, const Meter& meter, unsigned long long changes) const {
    return "{\"rev\":" + std::to_string(changes) + ",\"ready\":" + (ready ? "1" : "0") + ",\"busy\":" + quoted(busy ? busy : "") + ",\"free\":" + std::to_string(free) +
           ",\"drives\":" + std::to_string(drives) + ",\"keys\":" + quoted(keys) + ",\"logo\":" + std::to_string(choices.logo) +
           ",\"notices\":" + std::to_string(choices.notices) + ",\"mods\":" + rows_json(mods) + ",\"usb\":" + rows_json(usb) + ",\"op\":{\"n\":" + std::to_string(op.number) +
           ",\"verb\":" + quoted(op.verb) + ",\"name\":" + quoted(op.name) + ",\"id\":" + std::to_string(op.id) + ",\"stage\":" + quoted(op.stage) +
           ",\"done\":" + std::to_string(meter.done.load()) + ",\"total\":" + std::to_string(meter.total.load()) + ",\"why\":" + quoted(op.why) + ",\"what\":" + quoted(op.what) + "}}";
}

}
