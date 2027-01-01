from pathlib import Path

root = Path(__file__).resolve().parents[1]
loader = (root / "port/pe/loader.cpp").read_text(encoding="utf-8")
board = (root / "payload/manage/board.cpp").read_text(encoding="utf-8")
module_api = (root / "port/pe/win_module.cpp").read_text(encoding="utf-8")
module_loader = (root / "port/pe/loader.cpp").read_text(encoding="utf-8")
api_header = (root / "sdk/7osmodapi.h").read_text(encoding="utf-8")
page = (root / "payload/screen/page.html").read_text(encoding="utf-8")

start = loader.index("static void inventory_folder(")
end = loader.index("\nvoid load_vise()", start)
inventory = loader[start:end]

assert 'inventory_folder("plugins", &count, &bytes);' in inventory
assert 'folder_item("packages", &at, &item)' in inventory
assert 'snprintf(folder, sizeof folder, "packages/%s/plugins", item.name)' in inventory
assert 'ends_with(item.name, ".dll")' in inventory
assert 'ends_with(item.name, ".asi")' in inventory
assert '[inventory] total:' in inventory

for forbidden in ("load(", "load_plugin(", "load_package(", "module_add(", "folder_add(", "vfs_write(", "vfs_remove("):
    assert forbidden not in inventory, f"inventory must remain read-only: found {forbidden}"

vise = loader[end:]
assert vise.index("log_plugin_inventory();") < vise.index('next_dll("plugins/'), (
    "inventory should run before the existing VISE plugin loading pass"
)
assert 'start(), load_plugin(c);' in vise, "existing plugin loading must remain enabled"
assert 'start(), load_package(folder);' in vise, "existing package plugin loading must remain enabled"

# board.cpp emits JSON keys inside escaped C++ string literals.
for field in (r'\"description\"', r'\"descriptionSource\"', r'\"descriptionVerified\"', r'\"modules\"', r'\"moduleCount\"'):
    assert field in board, f"mod inventory API field missing: {field}"

# The existing secondary row line displays only verified manifest descriptions.
about_start = page.index("function about(m)")
about_end = page.index("\nfunction showMod", about_start)
about = page[about_start:about_end]
assert "m.moduleCount" in about, "existing mod row should expose detected module count"
assert "m.descriptionVerified && m.description" in about, "only verified manifest descriptions may be displayed"
assert "clean(m.description)" in about, "manifest descriptions must be rendered as text-safe content"

# The 7OS API must be reachable through the existing Windows module resolver.
for symbol in ("SevenOS_GetModCount", "SevenOS_GetModId", "SevenOS_FindMod", "SevenOS_GetModProcAddress"):
    assert symbol in module_api, f"7OS API symbol missing from module resolver: {symbol}"
    assert f"ROW_MS({symbol})" in module_api, f"7OS API export row missing: {symbol}"
    assert symbol in api_header, f"SDK declaration missing: {symbol}"
assert '"7osmodapi.dll"' in module_loader, "7OS API module name must remain registered"
assert "module_table()" in module_api, "7OS API export table must remain part of Windows module resolution"
assert "mod_id_of" in module_api and "prior_mod_id" in module_api, "mod IDs must remain grouped and deduplicated"


# Keep VIModLoader's existing automatic inventory polling and USB discovery.
manager = (root / "payload/manage/manage.cpp").read_text(encoding="utf-8")
assert "constexpr milliseconds kTurn{50}, kLookEvery{2000}, kPatience{3000};" in manager
assert 'constexpr ManagePaths kConsole = {"/data/GTAVI-MODS", "/data/GTAVI-MODS-apagados", "/mnt/usb%d"' in manager
run_start = manager.index("void run()")
run_end = manager.index("\n\n", manager.index("if (mods || usb) publish();", run_start))
polling = manager[run_start:run_end]
assert "look_at_all();" in polling, "initial automatic inventory scan must remain enabled"
assert "next = Clock::now() + kLookEvery;" in polling, "automatic scan interval must remain intact"
assert "const DriveSnapshot drives = drives_now();" in polling, "automatic USB change detection must remain enabled"
assert "drives.bits != g->drives_seen" in polling, "USB mount-state comparison must remain enabled"
assert "stamp_now() != g->stamp" in polling, "automatic console-mod change detection must remain enabled"
assert "if (usb) look_at_usb(drives);" in polling, "USB inventory refresh must remain enabled"
assert "if (mods || usb) look_at_mods(drives);" in polling, "console inventory refresh must remain enabled"
assert "if (mods || usb) publish();" in polling, "updated inventory must continue reaching the UI"

# One poll snapshot is shared by the USB inventory and dependency checks.
assert "struct DriveSnapshot" in manager and "std::vector<std::string> homes;" in manager
assert "g->drives_seen = drives.bits;" in manager
assert "for (const std::string& home : drives.homes)" in manager
assert "look_at_mods(drives);" in manager and "look_at_usb(drives);" in manager

# Catalog grouping should classify each directory entry with one lstat call.
catalog = (root / "payload/manage/catalog.cpp").read_text(encoding="utf-8")
group_start = catalog.index("void group(")
group_end = catalog.index("\nbool in_unit(", group_start)
grouping = catalog[group_start:group_end]
assert grouping.count("lstat(path.c_str(), &st)") == 1, "catalog grouping should stat each entry once"
assert "is_real_folder(path)" not in grouping, "catalog grouping must not repeat the directory-entry stat"

# Version metadata must reuse PE reads already performed during the matching-code pass.
version_source = (root / "payload/manage/version.cpp").read_text(encoding="utf-8")
metadata_start = version_source.index("ModMetadata metadata_of(")
metadata_end = version_source.index("std::string version_of(", metadata_start)
metadata_body = version_source[metadata_start:metadata_end]
assert "cards.emplace(path, v)" in metadata_body, "matching PE version reads should be cached"
assert "cards.find(path)" in metadata_body, "fallback PE version pass should reuse cached reads"
assert "manifest_text(u, path, &manifest_cache)" in metadata_body, "manifest reads should be shared by version and description parsing"
assert catalog.count("metadata_of(*u, leaves)") == 2, "catalog paths should compute version and description metadata together"

print("Loader diagnostics and metadata contracts passed")
