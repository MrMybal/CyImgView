---
id: privacy
title: Privacy and local files
description: Understand local settings, temporary files and optional update connections.
section: Guides
order: 120
revision: 4
parent: settings
---


## Privacy and local files {#privacy}

- **No telemetry**, account or advertising.
- **Optional update connections**: installed CyInstaller queries public GitHub releases and downloads update metadata, engine and application packages. Automatic checks are limited to a 20-hour interval; disable them in Settings. Images, documents and settings are not uploaded. GitHub sees normal network request information, including your IP address. Offline cached results are identified. Managed portable copies use the same setting for automatic checks, with a separate configuration for each copy. Development builds disable updates.
- **Local files**: settings in `%APPDATA%\CyImgView\settings.ini` (and `develop_last.ini`
  for Develop settings), optional crash log in `%LOCALAPPDATA%\CyImgView\crash.txt`
  (never sent), and temporary “Open with” exports in `%TEMP%\CyImgView` (deleted after 24 hours).
- **DICOM**: patient-identifying data (name, ID, date of birth) is never displayed.
- “Open with” launches only applications you selected or that Windows associates with the format.




CyInstaller keeps installation receipts, update cache and recovery state under `%LOCALAPPDATA%\CyInstaller`, or the machine-wide equivalent. Its installed engine is in `_cyinstall`. These are installation data, not image documents.

## Local manual {#manual}

The reader contacts no service. External links open only when you follow them. The browser may save the theme, language, bookmarks, notes and personal annotations in its local storage. These can be unavailable or lost if storage is blocked or the manual moves to a different path.
