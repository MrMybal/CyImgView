---
id: installation
title: Install CyImgView
section: Guides
order: 5
revision: 7
description: Install the app, keep a portable copy and remove it when needed.
parent: overview
---

This installation guide describes Windows. See the [native Linux preview](doc:linux#installation) for Linux packages and differences.

## Installation {#installation}

You can choose a different installation folder if you have the required permissions.

Starting with 1.12.0, releases use CyInstaller. Download `CyImgView-<version>-win-x64-setup.exe` from the official [releases](https://github.com/MrMybal/CyImgView/releases) when available. This full installer works offline.

- **Current user**: `%LOCALAPPDATA%\Programs\CyImgView`, without administrator rights. A machine-wide installation is also offered and requires elevation.
- **Windows integration**: Start menu shortcut, optional desktop shortcut, and “Open with” handlers for supported formats. Existing default applications are preserved.
- **Updates and recovery**: [CyInstaller updates](updates.md), normal closure before replacement, startup confirmation and rollback.
- **Uninstall**: Windows **Settings > Apps**, through CyInstaller. Configuration/data are retained unless you explicitly request their removal.
- **Silent setup**: `CyImgView-<version>-win-x64-setup.exe --silent`. The former `/S` switch belongs to the old installer.

Download `CyImgView-<version>-win-x64-portable.zip` and extract it completely into a folder of your choice. When moving the copy, keep `_cyinstall/`, `UserData/` and `Documentation/` with the executable. Press **Ctrl+U** to update this copy through its own engine. Its settings live in `UserData/config/`.

**Already using 1.11.1 or earlier?** Follow the [first migration procedure](updates.md#migration) before installing. Older public releases retain their original filenames and installer; this guide describes the new distribution.

## Recognize CyImg projects {#documents}

Editable `.cyimg` projects use a document icon with a folded corner, stacked image layers and a CYIMG label. The round CyImgView logo identifies the application itself.

The setup registers a separate managed project handler. If another application is your default, use **Open with** or Windows **Default apps** to select CyImgView for `.cyimg`. Portable copies do not register themselves. The old installer’s separate handler is left intact during the first migration.
