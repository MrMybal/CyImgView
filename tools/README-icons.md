# CyImg document icon

`src/cyimg-document.svg` is the editable vector source. The paper silhouette, folded corner,
stacked image layers and CYIMG label distinguish native `.cyimg` editing projects from the
round CyImgView application icon. It has no linked fonts or images.

`src/cyimg-document.ico` contains transparent 32-bit PNG frames at 16, 20, 24, 32, 40, 48,
64, 96, 128 and 256 pixels. `docs/cyimg-document.png` is a 512-pixel transparent preview.
These generated files are committed; normal builds require no graphics dependency.
To regenerate, with the optional `sharp` maintainer dependency available:

```powershell
node tools/build_document_icon.mjs
# Or pass an existing sharp installation without adding a build dependency:
node tools/build_document_icon.mjs C:\path\to\node_modules\sharp
```

The application keeps icon resource 1; native documents retain resource 101. CyInstaller
registers `CyImgView.ManagedProject` with `CyImgView.exe,-101`, separately from the legacy
installer's `CyImgView.Project`. Built-in file associations provide Open With entries and
preserve existing default handlers. Portable/developer copies do not alter registration.

Resource coverage is in `cyimg_updater_tests`; real installation/update/rollback/uninstall
association checks run through `tools/test_cyinstaller.ps1` in its isolated sandbox. See the
[CyInstaller integration guide](README-cyinstaller.md) for build and test commands.
