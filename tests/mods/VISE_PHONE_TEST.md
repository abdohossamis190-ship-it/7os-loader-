# VISE PS5 phone bridge test

This test checks the first usable VISE-to-7OS phone path. It does not test arbitrary Windows VISE plugins or the upstream WebView2 phone renderer.

## Files

Download the loader and vise-phone-plugin artifacts from the same successful GitHub Actions run. The plugin artifact contains VisePhonePlugin.dll.

## Install

1. Use the loader ELF from that exact Actions run.
2. Put VisePhonePlugin.dll in the loader's scanned root mods directory: /7osloader/mods/VisePhonePlugin.dll.
3. Keep the filename and directory spelling unchanged.
4. Start 7OS and launch GTA VI normally.

## Expected result

1. The GTA phone home grid should gain two custom icon tiles. Their text labels are not implemented yet, so blank/default labels are expected.
2. Select the first tile. The phone screen should identify “VISE APP A”.
3. Return to the phone home grid, then select the second tile. The screen should identify “VISE APP B”.
4. Repeat A, then B, several times. Each tile must launch its own app event and display the matching title; one app's launch must not be mistaken for the other's.
5. Return to the phone home grid or close the phone. The custom screen should disappear and its layer should be released by the test plugin.
6. Select either tile again. Its launch should be received again and the screen should reappear.

The loader log should include a VISE startup line identifying 7OS VISE Phone Test 1.0.0.

## Report

If any step fails, preserve the loader log and report the last visible step. In particular, distinguish:
- DLL not found or failed to map.
- VISE plugin entry rejected.
- Tile not registered or not visible.
- Tile visible but launch not received.
- Launch received but screen not drawn.
- Screen not cleared when returning home.
- A and B display the wrong title or trigger each other's launch.
- Repeated selections appear to be dropped or delayed.

A passing PC build or CI run is not proof of PS5 runtime success. This test is specifically for the target console.