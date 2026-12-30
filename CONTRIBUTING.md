# Contributing

Thanks for helping improve JSOTF. Be respectful, keep reports specific, and avoid posting personal information or game installation secrets.

## Reporting a problem

Open an issue with:

- the JSOTF version (`0.8.8` for this snapshot);
- game build (currently required: 116);
- DK2ML version;
- whether the mod was installed from Steam Workshop or a ZIP;
- clear reproduction steps and what you expected to happen;
- relevant lines from `dk2ml.log` and any screenshot of the in-game message.

## Pull requests

1. Keep a pull request focused on one fix or feature.
2. Run `pwsh ./scripts/build.ps1 -Configuration Release`, `pwsh ./scripts/validate.ps1`, and `pwsh ./scripts/package.ps1` before submitting.
3. Update `src/Plugin.cpp`, `CMakeLists.txt`, `VERSION`, `CHANGELOG.md`, and the mod metadata when a release changes them.
4. Refresh `SHA256SUMS` when the distributed payload changes.
5. Describe how the change was tested in game, including the game build and loader version.

Changes to `native/dk2_coalition.dll` should include corresponding changes under `src/` so maintainers can review and rebuild the plugin. Source changes should build in Release x64 mode and keep the exported entry points documented in [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

Do not commit the Door Kickers 2 executable, game data, game debug symbols, the DK2ML loader binary, or third-party code and artwork without clear redistribution permission. Do not commit logs, local paths, tokens, or other secrets.

## Documentation

Keep the English and Chinese README files aligned when installation steps, requirements, or supported modes change. Technical commands and file names should remain literal.
