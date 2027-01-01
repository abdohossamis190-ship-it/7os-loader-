from pathlib import Path

root = Path(__file__).resolve().parents[1]
loader = (root / "port/pe/loader.cpp").read_text(encoding="utf-8")
board = (root / "payload/manage/board.cpp").read_text(encoding="utf-8")

start = loader.index("static void inventory_folder(")
end = loader.index("\\nvoid load_vise()", start)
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

print("Loader diagnostics and metadata contracts passed")
