# Development and source status

## Current snapshot

The repository was assembled from the supplied `mods_upload/JSOTF` folder. That folder contained:

- `mod.xml`
- `gui/jsotf.xml`
- `native/dk2_coalition.dll`
- `mod_image.jpg`
- two generated Workshop title text files, omitted from the repository as duplicate metadata

It did **not** contain a build project, source files, loader headers, or debug symbols. The DLL is therefore an existing build artifact, not an output that CI can reproduce.

## Verified binary facts

| Property | Value |
| --- | --- |
| Architecture | x86-64 / PE32+ DLL |
| Runtime | Native C++ (no CLR header) |
| Linker family | MSVC 14.x, linker version 14.52 |
| Size | 430,592 bytes |
| Plugin version string | `0.8.8` |
| Required game build | `116` |
| Exports | `DK2ML_PluginInit`, `DK2ML_PluginManifest` |
| Runtime imports | `KERNEL32.dll`, `USER32.dll` |
| Loader dependency | DK2ML; loader files are not bundled |
| SHA-256 | `12605a63d9921f79c9f7636acd1a0f81d5c708fade67f4cff19a529f2a8cb1bd` |

The binary also contains diagnostics for missing stock squad controls, unsupported roster layouts, failed formation saves, and unsupported game builds. These strings describe behavior but are not authoritative source code.

## What a buildable source tree needs

Restore the author's original native project rather than treating a native decompilation as equivalent source. A complete tree should contain at least:

```text
CMakeLists.txt
src/
  Plugin.cpp            # or the original split across multiple source files
dk2ml/                  # pinned loader headers, with their license
  dk2ml.h
  dk2ml.hpp
```

The exact original file names and split are unknown for this snapshot. The layout above follows the public DK2ML ecosystem conventions and is an example, not a recovered layout.

Useful reference material:

- [DK2ML v2.1.0 release](https://github.com/gabrweu/doorkickers-modloader/releases/tag/v2.1.0)
- [Helmet Cam example plugin and CMake setup](https://github.com/Petellius/helmet_cam)

## Rebuild constraints

- Build a 64-bit Release DLL for Door Kickers 2 build 116.
- Use a compatible MSVC x64 toolchain. The supplied binary reports linker 14.52.
- Match the loader ABI and exported entry points used by this mod.
- Follow the loader template's advice for static MSVC runtime settings so players do not need an extra redistributable.
- Test with DK2ML v2.1.0 or the exact loader version named by the source project.
- Test standard single-player deployment, restart persistence, map revisit, squad removal, and **Clear Saved**. Campaigns, co-op, and replays are outside the stated support scope.
- Keep changes to game-layout offsets isolated and documented; those offsets are what make a game update require maintenance.

## Adding source

1. Add the original project files under a clear layout, such as `CMakeLists.txt`, `src/`, and `dk2ml/`.
2. Add only files you wrote or have permission to redistribute. Include the loader license when vendoring its headers.
3. Never add `DoorKickers2.exe`, `DoorKickers2.pdb`, other game files, the loader binaries, or copied game assets.
4. Update the README source-status sections and this document once `cmake --build` and in-game testing succeed.
5. Replace `native/dk2_coalition.dll` with the reproducible Release output.
6. Update `VERSION`, `docs/DEVELOPMENT.md`, `CHANGELOG.md`, `README.md`, `README.zh-CN.md`, and `SHA256SUMS`.

## Updating checksums

`SHA256SUMS` covers the four distributed payload files. After an intentional change to the mod payload, regenerate it from the repository root with PowerShell 7:

```powershell
$files = 'mod.xml', 'gui/jsotf.xml', 'native/dk2_coalition.dll', 'mod_image.jpg'
$lines = $files | ForEach-Object {
    $hash = (Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $_"
}
[System.IO.File]::WriteAllLines((Join-Path $PWD 'SHA256SUMS'), $lines)
```

Then run:

```powershell
pwsh ./scripts/validate.ps1
pwsh ./scripts/package.ps1
```

## Continuous integration scope

The GitHub Actions workflow validates XML and metadata, checks payload hashes, and builds a ZIP artifact from the checked-in files. It does not compile the native plugin and does not launch Door Kickers 2. A passing workflow confirms package integrity only.
