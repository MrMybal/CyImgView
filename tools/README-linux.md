# Native Linux build and validation

CyImgView 1.12.0 adds a Linux x64 **preview**, using Qt Widgets and CPU canvas rendering. The Windows renderer is unchanged. `.cyimg` uses the same CYE1 layout, including UTF-16 text, float32 geometry, layers and masks. Native plugin strings use the platform's `wchar_t`; compile Linux `.so` providers separately from Windows DLLs.

The user-facing [Linux chapter](../.CyDocBuild/manual/en/linux.md) records supported features and the current gaps. The complete generated CyDoc reader is bundled, with only `image` and `gallery`. Windows HLSL/Direct3D effects, host editing tools/actions, advanced photo/export controls and the Windows-only decoder collection are not claimed as Linux features. Native Wayland, ARM64, other distributions and machine-wide installation need separate validation.

The former Qt menu/dock redesign has been removed. `src/presentation.h` and `src/develop_schema.h` hold the shared Windows/Linux layout, tool order, templates, effect definitions and Develop parameter identities. Platform painting remains separate. Complete parity is still pending; see [the UI correction report](../docs/validation/linux-ui-parity.md).

## Build on Ubuntu 22.04 x64

Use a clean checkout and Node.js 22 or later. Distribution builds must set `CYIMG_DEVELOPMENT_BUILD=OFF`; ordinary development builds intentionally disable managed updates.

```sh
sudo bash tools/linux/install_build_dependencies.sh
npm --prefix .CyDocBuild ci --no-audit --no-fund
node .CyDocBuild/build.mjs --check
cmake -S . -B build/linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCYIMG_DEVELOPMENT_BUILD=OFF
cmake --build build/linux-release -j2
QT_QPA_PLATFORM=offscreen ctest --test-dir build/linux-release --output-on-failure
python3 tools/linux/stage_payload.py
python3 tools/linux/check_package.py
```

`tools/linux/Containerfile` reproduces the Ubuntu 22.04 environment with CMake 3.31.6. Build it from the repository root using Docker or Podman, explicitly targeting `linux/amd64` to avoid an ARM64 image cached by another project:

```sh
podman build --platform linux/amd64 -t cyimgview-build -f tools/linux/Containerfile .
```

A validated prebuilt `Documentation/` export can be used for an offline source build. CMake checks its version and public module count; the release pipeline always regenerates and validates it first. No Node runtime is included in the application. The stager checks production build identity, x64 ELF architecture and the glibc symbol floor (maximum 2.35), gathers Qt/image/RAW dependencies and their distribution copyright notices, sets relative runtime paths and writes `resources/linux-build.json`. System glibc and graphics drivers stay owned by the distribution. No user settings, test files, source listings or `_cyinstall` state enter the payload.

## Assemble and verify the Linux release

Use the Linux x64 CyInstaller release archive pinned in `.cyinstaller/engine.lock.json`. Verify its SHA-256 against GitHub before extraction and keep the CLI and UI together. Run packaging and acceptance under WSL or another Ubuntu 22.04 x64 environment.

```sh
python3 tools/linux/package.py --engine-dir build/cyinstaller-engine-linux/bin
python3 tools/linux/check_package.py --release-dir dist/cyinstaller-linux/v1.12.0
xvfb-run -a python3 tools/linux/test_installer.py \
  --engine-dir build/cyinstaller-engine-linux/bin \
  --next-executable build/linux-release/integration-next/CyImgView
```

The release contains an offline `.run`, a `.deb` for local APT installation, the managed portable archive, its update payload, the installation payload and engine, and GitHub-mode metadata. See the [local release guide](README-cyinstaller.md) for merging Windows and Linux assets. The Linux acceptance test uses a temporary sandbox and verifies first install, rejection of a modified download, update/relaunch, rollback and configuration retention.

## Reproduce application screenshots

```sh
QT_QPA_PLATFORM=offscreen build/linux-release/bin/CyImgView --qa-capture build/linux-captures/en --lang en
QT_QPA_PLATFORM=offscreen build/linux-release/bin/CyImgView --qa-capture build/linux-captures/fr --lang fr
```

This runs real widgets against a generated landscape and editable shapes/text. It captures the editor, effect gallery, new-document and development dialogs, and writes an editable sample project. It does not load private photos. The four selected Linux screenshots in `.CyDocBuild/assets/screenshots/` belong to the normal offline export.
