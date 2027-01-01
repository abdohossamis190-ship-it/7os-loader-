from pathlib import Path

root = Path(__file__).resolve().parents[1]
entry = (root / "port/dll/entry.cpp").read_text(encoding="utf-8")
loader = (root / "port/pe/loader.cpp").read_text(encoding="utf-8")
core = (root / "port/pe/vise_core.cpp").read_text(encoding="utf-8")
build = (root / "port/dll/build.sh").read_text(encoding="utf-8")
head = (root / "payload/head.h").read_text(encoding="utf-8")
blob = (root / "payload/blob/blob.cpp").read_text(encoding="utf-8")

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
assert "vp::modkeys::start();" in entry, "per-mod input profiles must initialize"
assert "vp::keys_set_routes(vp::modkeys::routes());" in entry, "controller routing must be installed"
assert 'port_cc "$VP/port/dll/mod_keys.cpp" p_mod_keys' in build, "upstream per-mod input source must be built"
assert "modkeys::told(modkeys::of_module(owner->name), vk, is_up)" in core, (
    "VISE key callbacks must use the owning mod's input profile"
)
assert "guard_add(name, &image)" in loader, "loaded modules must be registered for attribution"
assert "Inside in(mod_of(s, Use::Key), VP_DOES_KEY)" in core, (
    "VISE callbacks must retain their owning module attribution"
)
assert "#define VP_HEAD_ABI 24u" in head and "struct VpGuard" in head, (
    "the host ABI must expose module attribution state"
)
assert "g_head.guard = (uint64_t)&vp_guard;" in blob, (
    "the PS5 host must publish its module attribution state"
)
print("VISE loader port contracts passed")
