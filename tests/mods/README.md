# 7OS Loader two-mod API test

This test pack contains two Windows PE DLLs that must be installed together:

```text
/data/GTAVI-MODS/mods/
  TestModA/
    TestModA.dll
  TestModB/
    TestModB.dll
```

TestModA exports `SevenOS_TestModA_Value`. TestModB imports the 7OS Mod API and checks all of the following during process attach:

1. The API reports at least two loaded mods.
2. Mod enumeration returns both `TestModA` and `TestModB`.
3. `SevenOS_FindMod("TestModA")` returns a module handle.
4. `SevenOS_GetModProcAddress` finds and calls TestModA's exported function.
5. The function returns the expected test marker.

The loader loads mods in alphabetical virtual-path order, so TestModA is loaded before TestModB. A successful TestModB `DllMain` log indicates that all checks passed. If it reports that DllMain rejected the attach, inspect the preceding PE/API log lines.

This is an integration test for the loader's mod identity and cross-mod export API, not a general compatibility certification. Use it only with the matching 7OS Loader build from the same GitHub Actions run.
