# 7OS Loader DLL smoke test

The CI workflow publishes a minimal x86-64 Windows PE DLL as the
`smoke-test-dll` artifact. It has no imported Windows APIs or CRT
dependencies. Its entry point returns success for process attach.

1. Download the `loader` and `smoke-test-dll` artifacts from the same
   successful Actions run.
2. Deploy the matching `7OSML.elf` using the normal loader procedure.
3. Put `7os_smoke_test.dll` in `/data/7osloader/mods/`.
4. Start the loader and inspect its log for
   `[pe] 7os_smoke_test.dll: ... DllMain bien`.

This checks basic PE mapping and the DLL process-attach entry point only.
It does not prove general Windows API compatibility or gameplay behavior.
