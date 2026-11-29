---
id: linux
title: Linux native preview
description: Install and use the native Linux desktop, with its current platform differences.
section: Guides
parent: overview
order: 6
revision: 4
---

## Native desktop {#linux}

CyImgView 1.12.0 introduces a **Linux x64 preview**, built with C++ and Qt 6. It runs natively, without Wine. The Linux interface is available in English and French; select a language in **Settings** (gear button), then restart. The complete offline manual remains available in both languages.

The native workspace follows the Windows compact toolbar, mode tabs, tool column, layers panel and embedded gallery. Shared sources define their colours, geometry, tool order, templates and effect parameters. Rendering and event handling remain platform-specific. Full Windows UI and feature parity is not yet achieved; see the limitations below.

```image
{"id":"linux-editor","src":"assets/screenshots/linux-editor-en.png","alt":"Native Linux editor with editable objects and layers","title":"Linux retouch workspace","controls":"minimal"}
```

## Install or keep a portable copy {#installation}

You can choose a different installation folder if you have the required permissions.

When the Linux release is published, download `CyImgView-<version>-linux-x64-setup.run` from the official [release page](https://github.com/MrMybal/CyImgView/releases). This full installer works offline. Make it executable and run it:

```sh
chmod +x CyImgView-<version>-linux-x64-setup.run
./CyImgView-<version>-linux-x64-setup.run
```

The default per-user location is `~/.local/opt/CyImgView`. Configuration lives in `~/.config/CyImgView`, data in `~/.local/share/CyImgView/data`. CyInstaller registers application and project launchers while preserving existing default applications. Use **Settings > Check now** or **Ctrl+U** for updates and maintenance. A managed portable copy updates through its own engine and keeps settings in `UserData/config/`. Install the verified local Debian package with `apt install ./CyImgView-1.12.0-linux-x64.deb`. The setup also accepts `--silent`.

The portable `CyImgView-<version>-linux-x64.zip` includes Qt, image plugins, licenses and the offline manual. Extract the entire archive, preserve executable permissions, then run `./CyImgView`. Keep its `lib`, `qtplugins`, `plugins`, `translations`, `resources` and `Documentation` folders together. Do not run the application as root for everyday editing.

The package targets **x86-64 and glibc 2.35 or newer**, using an Ubuntu 22.04 build environment. An X11 session or XWayland and the distribution's graphics libraries are required. Native Wayland plugins are included, but Wayland sessions have not yet been validated. Other distributions, ARM64 and machine-wide installation still require separate validation.

## View, create and edit {#editing}

The gallery shows six previews per page on the Windows test scene. Selecting an effect previews it on the document before applying it. Develop currently exposes the thirteen Base adjustments; its advanced Tone Curve, HSL, Colour Grading, Detail, Effects and Geometry panels are explicitly unavailable. Its CPU rendering is not equivalent to Windows Direct2D/HLSL. Black & white uses the existing plugin, including its presets, colour/channel mixer, tone, toning and grain controls.

- Open images or `.cyimg` projects, browse the folder filmstrip, zoom around the pointer and play supported animated GIF/WebP files.
- **Ctrl+N** opens templates for screens, photos, print or a custom canvas. Select an opaque or transparent background.
- Paint or erase on raster layers. Keep text, rectangles, ellipses, lines and arrows as editable objects; rasterize explicitly before painting on them.
- Right-drag, middle-drag or Space-drag pans the view. Left-drag with the Move tool changes an object or layer. The image initially fits the space between the actual interface panels.
- Right-click the layers panel to create, duplicate, rename, reorder or merge layers, adjust blend modes, and add or edit masks.
- Save as `.cyimg` to retain objects, layers and masks across Windows and Linux. Flattened export uses PNG, JPEG, BMP and the WebP/TIFF encoders present in the package. PSD export is currently Windows-only.

**Develop** and **Black & white** show a temporary preview; **Original** displays the unchanged image. **Cancel** preserves the original; **Apply** creates an undoable edit. The gallery shows effects on the shared test scene, then previews the selected effect on the document, targeting the active layer or the entire image. Applying to the entire image merges its layers; applying to an object rasterizes it. Undo restores the previous document.

```image
{"id":"linux-effects","src":"assets/screenshots/linux-effects-en.png","alt":"Linux effects gallery with test-image thumbnails and before and after previews","title":"Preview before applying","controls":"minimal"}
```

## Metadata and native plugins {#plugins}

**Ctrl+I** opens searchable metadata, typed editing, adding and deleting fields, JSON export and save-as-copy. Replacing a source keeps a backup. Structural fields and formats without an appropriate writer remain read-only. Metadata edits concern the file on disk independently of unsaved canvas edits.

The package includes Qt image codecs, LibRaw, Exiv2, additional CPU effects and the black-and-white mode plugin. The actual Qt codec set determines the supported common image formats; LibRaw adds supported camera RAW files. Decoding, metadata callbacks and native effects execute in separate worker processes so a crashing extension does not take down the editor.

Plugins must be compiled **for Linux x64** as shared objects (`.so`) and placed in `plugins` beside the executable. Windows DLLs cannot be loaded. Decoder, metadata and CPU effect/mode entry points retain the public C SDK. Use `CYIMG_PLUGIN_EXPORT` from `cyimg_export.h`. ABI strings use the platform's `wchar_t`: UTF-16 on Windows, UTF-32 on Linux. This does not change the `.cyimg` file format, which always stores UTF-16 text.

The Linux preview supports CPU effect/mode processing and its parameter controls. Other Windows host actions, editing tools and host document callbacks beyond translation/cancellation are not implemented in the Linux plugin host. HLSL/Direct3D effects and the Windows-specific technical decoder collection have not been ported. Do not infer Linux support from the Windows format list or its screenshots.

## Help, recovery and current limits {#help}

**F1** opens `Documentation/Documentation.html` in the default browser using a local `file://` URL. No server or network is required. The **?** button opens contextual help; its contents link to this Linux guide. Keep all `DocData` resources with the reader.

Close normally before moving or replacing the application. The managed update flow asks the application to close; the normal save/cancel dialog remains active. A successful restart confirms the new version to CyInstaller. Failed confirmations can offer rollback. Uninstall through the installed CyInstaller maintenance interface; choose whether to keep configuration and data.

The preview uses CPU canvas rendering. It does not yet reproduce every Windows viewer, color-management, photo-development or advanced export feature. Large images and slow third-party effects may take time; save your editable project regularly. Linux font metrics can change text appearance across platforms, while object text and geometry remain editable. The native automated tests cover project interchange, drawing, masks, undo, previews, plugin failures and graceful closure; platform-specific validation results belong to the build's validation report.
