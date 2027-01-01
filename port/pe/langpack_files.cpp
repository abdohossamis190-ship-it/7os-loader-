#include <string.h>
#include <strings.h>

#include "../rt/vfs.h"
#include "../rt/vfs_disk.h"
#include "langpack.h"

namespace vp {
namespace pe {
namespace {

bool is_pack(const char* name) {
    const size_t n = name ? strlen(name) : 0;
    return n > 7 && !strcasecmp(name + n - 7, ".vilang");
}
void note(PackFile* out, int most, int at, const char* path, uint64_t size, const uint8_t* memory, int disk) {
    if (at >= most) return;
    const char* const slash = strrchr(path, '/');
    PackFile& f = out[at];
    strncpy(f.name, slash ? slash + 1 : path, sizeof f.name - 1), f.name[sizeof f.name - 1] = 0;
    f.size = size, f.memory = memory, f.disk = disk;
}

}

int pack_files(PackFile* out, int most) {
    int count = 0;
    VfsFile* const table = vfs_table();
    for (int i = 0; table && i < kVfsFiles; i++) {
        const VfsFile& v = table[i];
        if (!v.name[0] || v.removed || !v.data || !is_pack(v.name)) continue;
        note(out, most, count++, v.name, v.size, reinterpret_cast<const uint8_t*>(v.data), -1);
    }
    for (int i = 0; i < disk_count(); i++) {
        const VpDiskFile* const d = disk_at(i);
        if (!d || (d->flags & VP_DISK_HIDDEN) || !is_pack(disk_name(i))) continue;
        note(out, most, count++, disk_name(i), d->size, nullptr, i);
    }
    return count;
}
int pack_ask(int disk, uint64_t at, uint32_t n) { return disk_ask(disk, at, n); }
int pack_look(int ticket, const void** out) { return disk_look(ticket, out); }
void pack_drop(int ticket) { disk_drop(ticket); }

}
}
