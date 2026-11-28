# CyInstaller release integration

CyImgView uses the permanent application ID `mrmybal.cyimgview` and the release repository `MrMybal/CyImgView`. The manifest selects GitHub mode. CyInstaller uses HTTPS and the SHA-256 hashes in the release metadata. Online update checks require assets readable without GitHub credentials.

## Build locally

Use the engine archives pinned in [engine.lock.json](../.cyinstaller/engine.lock.json). Compare their SHA-256 digests with the GitHub release before extracting or running them. Build Windows with `build.ps1 -Distribution`, then use `tools/package.ps1` with the Windows x64 engine. Build and stage Linux on Ubuntu 22.04 x64, then run `tools/linux/package.py` with the Linux x64 engine. Merge the outputs with `tools/merge_cyinstaller_release.ps1` to regenerate a common `update.json` and `SHA256SUMS.txt`.

Publish both setups, the Debian package, both engines, installation payloads, managed portable ZIPs, portable payloads and metadata together. A portable ZIP is the runnable distribution. Its portable payload is used by the updater.

## Data and migration

Portable copies store settings in `UserData/config`. Keep `UserData`, `Projects` and `_cyinstall` with the app when moving a copy. A normal update preserves the current trust policy. Follow the [manual migration](../.CyDocBuild/manual/en/updates.md#migration) for the first managed installation or for a test installation already using Ed25519.

Run native and installation tests and scan the source changes and extracted release contents with Gitleaks before publishing.
