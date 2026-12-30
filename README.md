# JSOTF — Joint Operation

**English** | [简体中文](README.zh-CN.md)

![JSOTF cover](mod_image.jpg)

JSOTF is a native-code mod for **Door Kickers 2: Task Force North** that lets you deploy members of multiple existing squads in one mission. Pick the squads you want, switch between their rosters, and keep every operator you have already placed.

[Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3862783839) · [Report an issue](../../issues) · [Contributing](CONTRIBUTING.md)

> [!NOTE]
> **Source included.** The repository contains the full native C++ plugin source in `src/Plugin.cpp`, its `CMakeLists.txt`, and the MIT-licensed DK2ML interface headers under `dk2ml/`. Version 0.8.8 builds with MSVC x64; see [Build from source](#build-from-source) and [Development status](docs/DEVELOPMENT.md).

## Features

- Add several existing squads to one standard single-player mission.
- Switch rosters with the arrows on the squad banner without moving deployed operators.
- Keep the game's normal equipment editing, deployment restrictions, and supply limits.
- Carry added squads between supported missions and through game restarts.
- Restore eligible deployment positions when returning to the same map.
- Withdraw an added squad with the red **X** on its banner; it then stops joining future missions.

## Requirements

- **Door Kickers 2**, game build **116**.
- [DK2ML v2.1.0](https://github.com/gabrweu/doorkickers-modloader/releases/tag/v2.1.0) or a compatible loader. The loader is a separate project and is **not included** in this repository or the mod archive.

To install the loader, close the game and copy `dk2ml.dll` and `dbghelp.dll` from `dk2ml-loader-v2.1.0.zip` into the game folder containing `DoorKickers2.exe`. Follow the loader release notes if an older loader left a `dk2ml-symbols-*.dk2sym` file behind.

## Installation

### Release archive

1. Close Door Kickers 2 and install the loader as described above.
2. Download `JSOTF-0.8.8.zip` from the repository's Releases page and verify it with its `.sha256` file.
3. Extract it so the manifest ends up at:

   ```text
   %LOCALAPPDATA%\KillHouseGames\DoorKickers2\mods_upload\JSOTF\mod.xml
   ```

4. Start the game, enable **JSOTF-Joint Operation** in the Mods menu, and approve the native-plugin prompt.

### From this repository

Copy `mod.xml`, `gui/`, `native/`, and `mod_image.jpg` into `%LOCALAPPDATA%\KillHouseGames\DoorKickers2\mods_upload\JSOTF\`. Do not copy `.github/`, `docs/`, or `scripts/` into the game folder.

If you subscribe through the [Steam Workshop page](https://steamcommunity.com/sharedfiles/filedetails/?id=3862783839), Steam supplies the mod files; the loader is still required.

## Usage

1. During deployment, click **+ Add Squad**, choose a squad, and click **Join Mission**.
2. Use the arrows on the squad banner to switch rosters. Deployment rules and supplies work as they do for the original squad.
3. Open **Added Squads** to select or remove a squad.
4. Use the red **X** to withdraw an added squad and stop it from joining future missions.
5. Use **Clear Saved** in the squad picker to clear the current map's saved squad list. The current deployment and other maps stay unchanged.

## Scope and known limitations

- Standard single-player missions only.
- Campaigns, co-op, and replays are not supported.
- The plugin is tied to game build 116 and the corresponding game layouts. A game update may require a new build.
- The loader, Door Kickers 2 game files, and game artwork are not distributed here.
- This repository snapshot has been checked for package integrity, but the mod has not been run by this repository's automated checks.

## Repository layout

| Path | Purpose |
| --- | --- |
| `CMakeLists.txt` | Native CMake project for the x64 plugin |
| `src/Plugin.cpp` | Complete JSOTF native C++ implementation |
| `dk2ml/` | Pinned DK2ML interface headers and their MIT license |
| `mod.xml` | Workshop metadata and in-game description |
| `gui/jsotf.xml` | Interface layout for squad selection, roster controls, and tooltips |
| `native/dk2_coalition.dll` | Compiled x64 native plugin loaded by DK2ML |
| `mod_image.jpg` | Workshop cover image |
| `VERSION` | Version reported by the packaged plugin |
| `SHA256SUMS` | Checksums for the distributed mod payload |
| `scripts/build.ps1` | Configures and builds the native Release DLL |
| `scripts/validate.ps1` | Validates metadata, XML, payload presence, and checksums |
| `scripts/package.ps1` | Builds a clean Workshop-style ZIP from the existing payload |
| `docs/DEVELOPMENT.md` | Architecture, rebuild requirements, and update workflow |
| `.github/workflows/validate.yml` | GitHub Actions source build, validation, and packaging job |

## Build from source

Requirements:

- Windows x64
- Visual Studio 2022 or Visual Studio Build Tools with the **Desktop development with C++** workload
- CMake and Ninja, as provided by that Visual Studio workload or installed separately
- PowerShell 7

From the repository root:

```powershell
pwsh ./scripts/build.ps1 -Configuration Release
```

The script locates MSVC through Visual Studio Installer, configures CMake with Ninja, and writes `build/dk2_coalition.dll`. The project keeps the internal DLL name `dk2_coalition` for DK2ML settings and saved-state compatibility, and uses the static MSVC runtime. Use a Release build for play; the project's CMake notes explain why Debug is unsuitable for Workshop distribution.

The build script does not overwrite the checked-in payload. After changing source, test the built DLL in game, update `VERSION`, replace `native/dk2_coalition.dll` with the verified Release build, and refresh the checksums as described in [Development notes](docs/DEVELOPMENT.md).

## Verify and package

Run the checks with PowerShell 7:

```powershell
pwsh ./scripts/validate.ps1
```

The expected SHA-256 of the compiled plugin in this snapshot is:

```text
12605A63D9921F79C9F7636ACD1A0F81D5C708FADE67F4CFF19A529F2A8CB1BD  native/dk2_coalition.dll
```

Create a release archive from the checked-in payload:

```powershell
pwsh ./scripts/package.ps1
```

This writes `dist/JSOTF-0.8.8.zip` and its `.sha256` checksum. Packaging copies the verified DLL in `native/`. Run `scripts/build.ps1` separately to verify the source build.

## Development status

The restored 0.8.8 source tree was checked against the published binary: it compiles successfully with MSVC x64 and produces a native PE32+ DLL exporting `DK2ML_PluginInit` and `DK2ML_PluginManifest`, with plugin version `0.8.8` and the expected game-build-116 guard. The source build reports the same version and exports; the checked-in binary is the published artifact whose hash is pinned in `SHA256SUMS`.

CI builds the native plugin, validates the manifest, XML, payload, and checksums, and packages the checked-in payload. It does not launch Door Kickers 2, so in-game validation remains a manual release step. [Development notes](docs/DEVELOPMENT.md) describe the project layout, build constraints, and update checklist.

## Contributing

Ideas, bug reports, documentation fixes, and a clean source-tree contribution are welcome. Read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request.

## Credits and license

Created by **SuperMaxLightningBall**. Repository documentation, scripts, source, and original mod content are available under the [MIT License](LICENSE), unless a file states otherwise. The DK2ML interface headers retain their own MIT notice in `dk2ml/LICENSE`. Door Kickers 2 names, logos, and game imagery belong to their respective owners; see [NOTICE.md](NOTICE.md) for the exclusions.
