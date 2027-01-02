# PC plugin compatibility in 7OSML

7OSML runs selected PC mod binaries inside its PS5 compatibility layer. It is not a Windows installation and does not provide the complete Windows operating system.

## Binary formats

- `.dll` and `.asi` files are treated as PE plugin images. The extension does not change the binary format.
- The current image mapper accepts AMD64 / x86-64 PE32+ images.
- Standard PE imports are resolved through 7OSML's Windows-API compatibility tables.
- RVA-based PE delay-import tables are now resolved eagerly during image loading. This avoids depending on Microsoft's Windows delay-load helper.
- Legacy VA-based delay-import descriptors are rejected rather than interpreted unsafely.

## Compatibility limits

A plugin can still fail or behave incorrectly when it needs Windows APIs, services, processes, drivers, audio facilities, graphics facilities, or external applications that 7OSML does not implement. Missing API imports may be represented by diagnostic stubs; a stub is not an implementation of the requested Windows behavior.

In particular, a Windows PC plugin that depends on the Spotify desktop application, Windows media controls, or Windows per-application audio capture cannot become a native PS5 plugin just because its `.asi` or `.dll` file is recognized.

## Testing

Run the focused PE image-loader tests with:

```sh
CXX=clang++ tests/run-pe-image-tests.sh
```

The test covers a valid RVA-based delay-import descriptor and rejection of a legacy VA-based descriptor.

## Runtime diagnostics

- Unsupported named imports are logged when the PE image is mapped, before the plugin entry point runs. The log identifies the importing DLL and symbol and states that a diagnostic stub was installed; a stub is not a Windows API implementation.
- Unsupported ordinal imports are tracked separately by DLL and ordinal, rather than being collapsed into one generic placeholder.
- If a plugin later calls a diagnostic stub, the first call is logged separately. This distinguishes an unresolved import from an import that the plugin actually exercised.

## Current loader path

- The loader scans PE plugins under `mods/` and VISE plugin locations under `plugins/` and package plugin manifests.
- A loaded PE image receives TLS process-attach callbacks and its DLL entry point when present.
- The loader has a bounded module/image budget. Passing PE mapping and import binding does not prove that a plugin's Windows API or PC-game assumptions are compatible.
