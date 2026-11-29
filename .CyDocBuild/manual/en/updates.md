---
id: updates
title: Keep CyImgView up to date
description: Check for a new release and install it from the application.
section: Guides
order: 220
revision: 6
parent: settings
---

## Check and install an update {#updates}

Press **Ctrl+U**, or use the check button in Settings. Installed copies delegate updates to **CyInstaller**. When a version is available, click **Update X.Y.Z** to open its window: read the changes, download and install, or skip an optional version.

Automatic checking starts a few seconds after successful startup. CyInstaller enforces the 20-hour interval and the selected channel. Disable automatic checks in Settings; a manual check still works. Downloads are verified against SHA-256 hashes listed in the GitHub release metadata. A failed network request or integrity check is an error, not proof that the application is up to date. Cached information is marked as such.

Opening the update window leaves your editing session open. When installation requests closure, the usual save/cancel prompt protects unsaved work. Cancel to keep working; save a `.cyimg` project to retain layers and objects. The engine waits for normal closure, applies the update and reopens the last image or saved project. Modified or personal HLSL files in `plugins/effects` are preserved.

## First migration from 1.11.1 or earlier {#migration}

This distribution uses CyInstaller’s GitHub mode. The engine downloads files over HTTPS and verifies their SHA-256 hashes. A test installation already configured for Ed25519 or a root authority cannot switch to this mode through a normal update. Back up your settings and install the new package in a separate directory.

The old updater cannot consume CyInstaller releases. This first transition is **manual**:

1. Save all work and close the old application. Back up `%APPDATA%\CyImgView` outside both program folders; keep a separate copy of important projects.
2. Download `CyImgView-1.12.0-win-x64-setup.exe` from the official release **when published**. Do not use an old in-app update prompt for this transition.
3. Install into an **empty folder**. The default is `%LOCALAPPDATA%\Programs\CyImgView`. If the legacy application occupies it, uninstall the legacy app while keeping its data before running setup, or choose another empty folder. Existing settings are reused.
4. Launch the new shortcut, check your settings, open a project and test **Ctrl+U**. Only after verification, remove the old installation if desired. Its uninstaller must **keep settings**: both versions share the configuration folder.

Existing managed installations keep their current location when updated. To relocate one, back up your data, uninstall through CyInstaller while keeping configuration, then reinstall in your chosen folder with the same scope.

Do not copy `_cyinstall` from another computer or create it manually. An occupied unmanaged destination is refused. Managed portable copies update using the engine alongside the app. For a legacy portable copy, extract the new official archive into a separate directory. A damaged managed installation directs you to setup/repair guidance instead of falling back to the old downloader.

```diagram
{"type":"flow","title":"Update handoff","nodes":[{"id":"0","label":"Editor: save or cancel","x":0,"y":20,"width":245},{"id":"1","label":"CyInstaller: verify + install","x":265,"y":20,"width":245},{"id":"2","label":"Restart + healthy confirmation","x":530,"y":20,"width":245}],"edges":[{"from":"0","to":"1"},{"from":"1","to":"2"}],"description":"Save your work before CyInstaller verifies and installs the update. The restarted application confirms successful initialization."}
```

## Recovery {#recovery}

CyInstaller records startup before plugins and graphics initialization. A new version is confirmed only once the application initializes successfully. After repeated unconfirmed starts, its recovery window offers the previous version. It can also repair an installation. Keep your independent configuration backup: rollback restores the program, not the history of your documents or settings.

GitHub mode relies on the configured GitHub repository, HTTPS and SHA-256. The release metadata carries no Ed25519 signature.
