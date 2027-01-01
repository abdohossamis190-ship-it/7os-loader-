from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
entry = (root / "port/dll/entry.cpp").read_text(encoding="utf-8")
loader = (root / "port/pe/loader.cpp").read_text(encoding="utf-8")
core = (root / "port/pe/vise_core.cpp").read_text(encoding="utf-8")

match = re.search(r"static int DllMain\\([^)]*\\)\\s*\\{(.*?)\\n\\}", entry, re.S)
assert match, "could not find the host DllMain"
body = match.group(1)
assert "vp::pe::load_mods(" in body, "DllMain must still initialize the mod loader"
assert re.search(r"\\breturn\\s+1\\s*;", body), "DllMain must report successful host attachment"
assert not re.search(r"\\breturn\\s+vp::pe::load_mods\\s*\\(", body), (
    "a zero mod count must not be treated as DllMain attach failure"
)

assert re.search(r"constexpr int kDlls = 32\\s*;", loader), "PE mod limit must match upstream's 32-module limit"
assert "kDlls + kWindowsCount + 4 <= kModules" in loader, "module registry capacity must be checked"
assert re.search(r"constexpr int kPlugins = 32, kSlots = 256\\s*;", core), (
    "VISE callback slots must match upstream's 256-slot capacity"
)
assert 'image_export(g_images[at], "vise_plugin_init")' in loader, (
    "loose VISE plugins in mods/ must still be detected"
)
print("VISE loader port contracts passed")
