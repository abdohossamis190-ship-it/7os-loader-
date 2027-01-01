from pathlib import Path

root = Path(__file__).resolve().parents[1]
entry = (root / "port/dll/entry.cpp").read_text(encoding="utf-8")
loader = (root / "port/pe/loader.cpp").read_text(encoding="utf-8")
core = (root / "port/pe/vise_core.cpp").read_text(encoding="utf-8")

start = entry.index("static int DllMain")
end = entry.index(chr(10) + "}", start)
body = entry[start:end]
assert "vp::pe::load_mods(" in body, "DllMain must still initialize the mod loader"
assert "return 1;" in body, "DllMain must report successful host attachment"
assert "return vp::pe::load_mods" not in body, (
    "a zero mod count must not be treated as DllMain attach failure"
)

assert "constexpr int kDlls = 32;" in loader, "PE mod limit must match upstream's 32-module limit"
assert "kDlls + kWindowsCount + 4 <= kModules" in loader, "module registry capacity must be checked"
assert "constexpr int kPlugins = 32, kSlots = 256;" in core, (
    "VISE callback slots must match upstream's 256-slot capacity"
)
assert 'image_export(g_images[at], "vise_plugin_init")' in loader, (
    "loose VISE plugins in mods/ must still be detected"
)
print("VISE loader port contracts passed")
