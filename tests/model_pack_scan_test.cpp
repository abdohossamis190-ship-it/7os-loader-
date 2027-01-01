#include "payload/convert/find.h"
#include "payload/manage/catalog.h"
#include "payload/modloose.h"

#include <algorithm>
#include <chrono>
#include <cassert>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

namespace fs = std::filesystem;

static void write_file(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    assert(out.good());
    out << text;
    out.close();
    assert(out.good());
}

static void put16(std::ofstream& out, uint16_t value) {
    const char bytes[] = {static_cast<char>(value), static_cast<char>(value >> 8)};
    out.write(bytes, sizeof bytes);
}
static void put32(std::ofstream& out, uint32_t value) {
    const char bytes[] = {static_cast<char>(value), static_cast<char>(value >> 8),
                         static_cast<char>(value >> 16), static_cast<char>(value >> 24)};
    out.write(bytes, sizeof bytes);
}
static uint32_t crc32_of(const std::string& data) {
    uint32_t crc = 0xffffffffu;
    for (unsigned char byte : data) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}
static void write_index_zip(const fs::path& path, const std::string& index) {
    const std::string name = "opensix-lite.txt";
    const uint32_t crc = crc32_of(index);
    std::ofstream out(path, std::ios::binary);
    assert(out.good());
    put32(out, 0x04034b50); put16(out, 20); put16(out, 0); put16(out, 0);
    put16(out, 0); put16(out, 0); put32(out, crc);
    put32(out, static_cast<uint32_t>(index.size())); put32(out, static_cast<uint32_t>(index.size()));
    put16(out, static_cast<uint16_t>(name.size())); put16(out, 0);
    out.write(name.data(), static_cast<std::streamsize>(name.size()));
    out.write(index.data(), static_cast<std::streamsize>(index.size()));
    const uint32_t central = static_cast<uint32_t>(out.tellp());
    put32(out, 0x02014b50); put16(out, 20); put16(out, 20); put16(out, 0); put16(out, 0);
    put16(out, 0); put16(out, 0); put32(out, crc);
    put32(out, static_cast<uint32_t>(index.size())); put32(out, static_cast<uint32_t>(index.size()));
    put16(out, static_cast<uint16_t>(name.size())); put16(out, 0); put16(out, 0);
    put16(out, 0); put16(out, 0); put32(out, 0); put32(out, 0);
    out.write(name.data(), static_cast<std::streamsize>(name.size()));
    const uint32_t end = static_cast<uint32_t>(out.tellp());
    put32(out, 0x06054b50); put16(out, 0); put16(out, 0); put16(out, 1); put16(out, 1);
    put32(out, end - central); put32(out, central); put16(out, 0);
    out.close();
    assert(out.good());
}

int main() {
    assert(loose_prepared_model_name("vehicle.pft"));
    assert(loose_prepared_model_name("vehicle.PFT"));
    assert(!loose_prepared_model_name("vehicle.pftx"));
    assert(!loose_prepared_model_name(nullptr));

    char temp[] = "/tmp/7os-model-pack-XXXXXX";
    char* made = mkdtemp(temp);
    assert(made);
    const fs::path root(made);
    const fs::path prepared_resource = root / "vehicle.pft";
    {
        std::ofstream out(prepared_resource, std::ios::binary);
        const uint32_t header[4] = {0x38435352u, 0x1F62u, 16u, 0u};
        const char body[16] = {};
        out.write(reinterpret_cast<const char*>(header), sizeof header);
        out.write(body, sizeof body);
        out.close();
        assert(out.good());
    }
    const uint64_t prepared_size = fs::file_size(prepared_resource);
    assert(loose_prepared_model_file("vehicle.pft", prepared_resource.c_str(), prepared_size));
    assert(!loose_prepared_model_file("vehicle.pftx", prepared_resource.c_str(), prepared_size));
    assert(!loose_prepared_model_file("vehicle.pft", prepared_resource.c_str(), prepared_size - 1));

    const fs::path outside = root / "outside";
    fs::create_directories(root / ".part1");
    fs::create_directories(root / ".part2");
    fs::create_directories(outside / ".part1");

    write_file(root / "opensix-lite.txt", "model-pack-test\n");
    write_file(root / ".part1" / "vehicle.o6tail.part1", "first");
    write_file(root / ".part2" / "vehicle.o6tail.part2", "second");
    write_file(root / ".part2" / "orphan.o6tail.part2", "orphan");
    write_file(outside / "opensix-lite.txt", "must-not-follow-link\n");
    write_file(outside / ".part1" / "outside.o6tail.part1", "outside");
    fs::create_directory_symlink(outside, root / "linked-directory");
    fs::create_symlink(outside / ".part1" / "outside.o6tail.part1",
                       root / "linked.o6tail.part1");

    const std::vector<convert::File> files = convert::look({root.string()});
    bool saw_index = false, saw_part1 = false, saw_part2 = false;
    for (const convert::File& file : files) {
        assert(file.path.find("linked-directory") == std::string::npos);
        assert(file.path.find("linked.o6tail") == std::string::npos);
        saw_index |= file.path == (root / "opensix-lite.txt").string();
        saw_part1 |= file.path == (root / ".part1" / "vehicle.o6tail.part1").string();
        saw_part2 |= file.path == (root / ".part2" / "vehicle.o6tail.part2").string();
    }
    assert(saw_index && saw_part1 && saw_part2);

    const std::vector<convert::Source> sources = convert::sources_of(files);
    const auto found = std::find_if(sources.begin(), sources.end(), [](const convert::Source& source) {
        return source.index == "model-pack-test\n";
    });
    assert(found != sources.end());
    assert(found->tails.size() == 1);
    assert(found->tails[0].size() == 2);
    assert(found->tail_files.size() == 2);
    assert(convert::print_of(*found, 1) != 0);

    // Match VIModLoader's documented Real Vehicles Pack layout: one named
    // folder containing the index and the split tail files side by side.
    // This is the real-world USB shape, not just the synthetic hidden-folder
    // layout covered above.
    const fs::path vehicle_pack = root / "Real Vehicles Pack";
    fs::create_directories(vehicle_pack);
    write_file(vehicle_pack / "levels.o6tail.part1", "vehicle-tail-part-one");
    write_file(vehicle_pack / "levels.o6tail.part2", "vehicle-tail-part-two");
    // Current VIModLoader Real Vehicles Pack layout stores the index inside
    // pack-extras.zip, alongside split .o6tail files kept outside the archive.
    // The filesystem scanner reports the ZIP as a file; sources_of extracts
    // the index metadata from it without inventing a loose file path.
    write_index_zip(vehicle_pack / "pack-extras.zip", "real-vehicles-pack-index\\n");

    const std::vector<convert::File> vehicle_files = convert::look({root.string()});
    bool saw_vehicle_index = false, saw_vehicle_part1 = false, saw_vehicle_part2 = false;
    for (const convert::File& file : vehicle_files) {
        if (file.top != vehicle_pack.string()) continue;
        saw_vehicle_index |= file.path == (vehicle_pack / "pack-extras.zip").string();
        saw_vehicle_part1 |= file.path == (vehicle_pack / "levels.o6tail.part1").string();
        saw_vehicle_part2 |= file.path == (vehicle_pack / "levels.o6tail.part2").string();
    }
    assert(saw_vehicle_index && saw_vehicle_part1 && saw_vehicle_part2);
    const std::vector<convert::Source> vehicle_sources = convert::sources_of(vehicle_files);
    const auto vehicle = std::find_if(vehicle_sources.begin(), vehicle_sources.end(), [](const convert::Source& source) {
        return source.name == "Real Vehicles Pack" && source.index == "real-vehicles-pack-index\\n";
    });
    assert(vehicle != vehicle_sources.end());
    assert(vehicle->has_index_archive);
    assert(vehicle->index_archive.path == (vehicle_pack / "pack-extras.zip").string());
    assert(vehicle->tails.size() == 1 && vehicle->tails[0].size() == 2);
    assert(vehicle->tail_files.size() == 2);
    const uint64_t vehicle_stamp = convert::print_of(*vehicle, 1);
    assert(vehicle_stamp != 0);
    // The ZIP is a required member of this bundle. Changing the archive
    // metadata must invalidate the cached conversion even when the loose
    // split model files remain untouched.
    fs::last_write_time(vehicle_pack / "pack-extras.zip",
        fs::last_write_time(vehicle_pack / "pack-extras.zip") + std::chrono::seconds(5));
    const std::vector<convert::File> changed_vehicle_files = convert::look({root.string()});
    const std::vector<convert::Source> changed_vehicle_sources = convert::sources_of(changed_vehicle_files);
    const auto changed_vehicle = std::find_if(changed_vehicle_sources.begin(), changed_vehicle_sources.end(), [](const convert::Source& source) {
        return source.name == "Real Vehicles Pack" && source.has_index_archive;
    });
    assert(changed_vehicle != changed_vehicle_sources.end());
    assert(convert::print_of(*changed_vehicle, 1) != vehicle_stamp);

    // The installed catalogue must still expose a model-only entry if the
    // planner recognises its model parts but the converter cannot recover the
    // optional index. This is the regression that previously left the pack
    // out of My Mods.
    manage::Unit installed;
    installed.kind = manage::Kind::Other;
    installed.name = "Real Vehicles Pack";
    installed.key = "real vehicles pack";
    manage::Plan model_plan;
    model_plan.models = true;
    model_plan.name = "Real Vehicles Pack";
    manage::apply_model_plan(&installed, model_plan);
    assert(installed.kind == manage::Kind::Models);
    assert(installed.target == "Real Vehicles Pack");

    manage::Unit executable;
    executable.kind = manage::Kind::Code;
    executable.modules.push_back("example.dll");
    manage::apply_model_plan(&executable, model_plan);
    assert(executable.kind == manage::Kind::Code);

    // Verify the exact VIModLoader USB root: <USB>/GTAVI-MODS, with
    // vehicle packs discovered from its nested mods/ directory.
    const fs::path usb = root / "usb";
    const fs::path usb_pack = usb / "GTAVI-MODS" / "mods" / "Real Vehicles Pack";
    fs::create_directories(usb_pack);
    write_file(usb_pack / "levels.o6tail.part1", "vehicle-tail-part-one");
    write_file(usb_pack / "levels.o6tail.part2", "vehicle-tail-part-two");
    write_index_zip(usb_pack / "pack-extras.zip", "real-vehicles-pack-index\\n");
    const std::vector<manage::Unit> usb_units = manage::units_on_drive(usb.string(), "GTAVI-MODS");
    const auto usb_vehicle = std::find_if(usb_units.begin(), usb_units.end(), [](const manage::Unit& unit) {
        return unit.kind == manage::Kind::Models && unit.name == "Real Vehicles Pack";
    });
    assert(usb_vehicle != usb_units.end());
    assert(usb_vehicle->target == "Real Vehicles Pack");

    fs::remove_all(root);
    return 0;
}
