#include "payload/convert/find.h"

#include <algorithm>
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

int main() {
    char temp[] = "/tmp/7os-model-pack-XXXXXX";
    char* made = mkdtemp(temp);
    assert(made);
    const fs::path root(made);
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
    write_file(vehicle_pack / "opensix-lite.txt", "real-vehicles-pack-index\\n");
    write_file(vehicle_pack / "levels.o6tail.part1", "vehicle-tail-part-one");
    write_file(vehicle_pack / "levels.o6tail.part2", "vehicle-tail-part-two");
    write_file(vehicle_pack / "pack-extras.zip", "not-a-valid-zip-yet");

    const std::vector<convert::File> vehicle_files = convert::look({root.string()});
    bool saw_vehicle_index = false, saw_vehicle_part1 = false, saw_vehicle_part2 = false;
    for (const convert::File& file : vehicle_files) {
        if (file.top != vehicle_pack.string()) continue;
        saw_vehicle_index |= file.path == (vehicle_pack / "opensix-lite.txt").string();
        saw_vehicle_part1 |= file.path == (vehicle_pack / "levels.o6tail.part1").string();
        saw_vehicle_part2 |= file.path == (vehicle_pack / "levels.o6tail.part2").string();
    }
    assert(saw_vehicle_index && saw_vehicle_part1 && saw_vehicle_part2);
    const std::vector<convert::Source> vehicle_sources = convert::sources_of(vehicle_files);
    const auto vehicle = std::find_if(vehicle_sources.begin(), vehicle_sources.end(), [](const convert::Source& source) {
        return source.index == "real-vehicles-pack-index\\n";
    });
    assert(vehicle != vehicle_sources.end());
    assert(vehicle->tails.size() == 1 && vehicle->tails[0].size() == 2);
    assert(vehicle->tail_files.size() == 2);
    assert(convert::print_of(*vehicle, 1) != 0);

    fs::remove_all(root);
    return 0;
}
