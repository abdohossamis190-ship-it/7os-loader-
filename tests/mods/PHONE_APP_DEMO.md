# 7OS VISE phone app demo

This sample is a small PE DLL that exercises the current PS5 phone bridge.

## Build

The GitHub Actions workflow builds `PhoneAppDemo.dll` as the `phone-app-demo` artifact. It links against a generated import library for the built-in `ViceHook.dll` module and uses `sdk/7osphoneapi.h`.

## What it does

- Registers a script thread with `scriptRegister`.
- Creates a 128x128 RGBA icon with `phoneAppIconAdd`.
- Adds a phone tile with `phoneAppAdd`.
- Waits for the tile's selected event with `phoneAppPoll`.
- Draws a small test screen into a 7OS layer and displays it with `phoneScreenShow`.
- Uses `phoneHomeFocus` to clear the app layer when focus returns to a tile on the phone home grid.

The tile label is currently blank because the PS5 title's custom text-label registration path has not been implemented. The sample proves only that the plugin can be compiled and linked against the compatibility imports. It does not prove PS5 runtime behaviour; that still requires testing on the target console with the matching loader build.

## Test on console

Install the DLL using the normal 7OS mod installation flow. Open the in-game phone and look for the icon tile. Select it once. If the bridge works on the tested game build, the 7OS layer should appear on the phone screen. Return to the home grid and verify that the layer disappears, then select the tile again. Close the phone and reopen it to check that the layer is cleared and the tile remains available.

If the icon does not appear, collect the loader log lines around `phoneAppAdd`, `phone_app_icon_add`, and the phone-list watcher. Do not treat a successful GitHub Actions build as a successful in-game test.
