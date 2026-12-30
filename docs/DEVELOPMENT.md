# Development

## Source tree

The 0.8.8 native source was restored from the author's local source backup and checked against the published mod files. It is a C++17 plugin for the DK2ML native loader.

| Path | Purpose |
| --- | --- |
| `CMakeLists.txt` | CMake project for the x64 `dk2_coalition` DLL |
| `src/Plugin.cpp` | Multi-squad deployment, persistence, UI binding, and DK2ML entry points |
| `dk2ml/dk2ml.h`, `dk2ml/dk2ml.hpp` | Pinned DK2ML interface headers |
| `dk2ml/LICENSE` | MIT license for the DK2ML headers |
| `gui/jsotf.xml` | Mod interface layout |
| `mod.xml` | Workshop metadata and in-game description |
| `native/dk2_coalition.dll` | Published 0.8.8 binary |

Source files are UTF-8 with LF line endings. The internal DLL name remains `dk2_coalition` because DK2ML uses it for settings, saved-state compatibility, and duplicate detection; the public name in `mod.xml` is `JSOTF-Joint Operation`.

## Verified snapshot

- The restored `src/Plugin.cpp` declares the DK2ML manifest with name `JSOTF`, version `0.8.8`, author `SuperMaxLightningBall`, and game build `116`.
- A local Release x64 build with MSVC 19.52/CMake/Ninja completed successfully. The built DLL is native PE32+ x64, exports `DK2ML_PluginInit` and `DK2ML_PluginManifest`, and contains the expected JSOTF version and game-build markers.
- The checked-in `native/dk2_coalition.dll` is the published artifact with SHA-256 `12605a63d9921f79c9f7636acd1a0f81d5c708fade67f4cff19a529f2a8cb1bd`.
- A fresh build's full-file SHA-256 can differ from the published binary because PE timestamps and embedded debug paths are not normalized. Compare behavior, exports, and version metadata when validating a rebuild rather than assuming byte-for-byte reproducibility across machines.
- Automated checks do not launch Door Kickers 2. In-game smoke testing remains a manual release step.

## Rebuild requirements

- Windows x64.
- Visual Studio 2022 or Visual Studio Build Tools with the **Desktop development with C++** workload.
- CMake and Ninja. The build script uses the MSVC environment from `vcvars64.bat`.
- PowerShell 7.

Build the native plugin:

```powershell
pwsh ./scripts/build.ps1 -Configuration Release
```

The output is `build/dk2_coalition.dll`; `build/` is ignored by Git. The CMake project forces a static MSVC runtime so players do not need a separate Visual C++ redistributable. Use Release for play: the project notes that Debug uses different `std::` type layouts and adds runtime checks unsuitable for distribution.

The build script does not modify `native/` or create a release archive.

## Runtime constraints

- Game build 116. The source checks the running game build and contains diagnostics for unsupported roster and trooper layouts.
- Standard single-player missions only. Campaigns, co-op, and replays are outside the supported scope.
- Added squad and deployment-position state is saved per map through the plugin's configuration directory. When testing, cover restart persistence, revisiting a map, withdrawing an added squad, and **Clear Saved**.
- DK2ML is a separate project. Its loader binaries are not part of this repository. The pinned interface headers are vendored under `dk2ml/` with their MIT license.

## Updating a release

1. Change `src/Plugin.cpp` and, when needed, `CMakeLists.txt` or the DK2ML headers.
2. Build Release x64 with `scripts/build.ps1`.
3. Test the resulting DLL in the supported game build and loader version, including save/restore behavior.
4. Update `VERSION`, the manifest in `src/Plugin.cpp`, `CMakeLists.txt`, `CHANGELOG.md`, and user-facing descriptions.
5. Copy the tested Release output to `native/dk2_coalition.dll`.
6. Refresh the payload checksums, validate, and package.

`SHA256SUMS` covers the four distributed payload files. Regenerate it from the repository root after an intentional payload change:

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

## Continuous integration

The GitHub Actions workflow runs on Windows and:

1. configures and compiles the native plugin in Release x64 mode;
2. validates the manifest, GUI XML, required files, and payload checksums;
3. builds `dist/JSOTF-0.8.8.zip` from the checked-in payload;
4. uploads the ZIP and its SHA-256 file as workflow artifacts.

CI confirms that the source compiles and the package is internally consistent. It does not run the game or claim runtime validation. Publishing a tag as a GitHub Release is a manual maintainer step unless a separate release workflow is added.
