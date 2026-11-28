"""Verify the pure app payload and the complete CyInstaller release export."""
from pathlib import Path, PurePosixPath
import argparse
import hashlib
import json
import re
import sys
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--payload-dir", default="dist/win-x64")
parser.add_argument("--build-dir", default="build/Release")
parser.add_argument("--release-dir")
parser.add_argument("--native-dir", help="Reference native payload; CI packaging uses the artifact already checked by the build job")
args = parser.parse_args()
header = (ROOT / "src/version.h").read_text(encoding="utf-8-sig")
version = ".".join(re.search(rf"CYIMG_VERSION_{part} (\d+)", header)[1] for part in ("MAJOR", "MINOR", "PATCH"))
payload = ROOT / args.payload_dir
native = ROOT / args.native_dir if args.native_dir else ROOT / args.build_dir / "bin"
files = {p.relative_to(payload).as_posix(): p for p in payload.rglob("*") if p.is_file()}
assert files and "CyImgView.exe" in files, "Application payload missing"
allowed_root = {"CyImgView.exe", "README.md", "README.fr.md", "LICENSE", "plugins", "licenses", "Documentation"}
for name in files:
    path = PurePosixPath(name)
    assert path.parts[0] in allowed_root, f"Unexpected payload file: {name}"
    assert not {"testplugins", "node_modules", "_cyinstall", ".git", ".CyDocBuild"}.intersection(path.parts), name
    assert not re.search(r"(publisher\.key|settings\.ini|develop_last\.ini|editor-test\.cyimg|metadata-fixtures|crashtest)", name, re.I), name
    assert not re.search(r"\.(pfx|p12|pdb|obj|lib)$", name, re.I), name
    if path.parts[0] == "plugins":
        assert (len(path.parts) == 2 and path.suffix == ".dll") or (len(path.parts) == 3 and path.parts[1] == "effects" and path.suffix == ".hlsl"), name
        assert not path.name.startswith("oo2core"), name
for name in ("CyImgView.exe", "plugins/metadata_exiv2.dll", "plugins/raw.dll", "plugins/vcomp140.dll"):
    assert files[name].read_bytes() == (native / name).read_bytes(), f"Stale native file: {name}"
expected_help = {p.relative_to(native / "Documentation").as_posix(): p for p in (native / "Documentation").rglob("*") if p.is_file()}
help_files = {n.removeprefix("Documentation/"): p for n, p in files.items() if n.startswith("Documentation/")}
assert expected_help and help_files.keys() == expected_help.keys(), "Incomplete offline reader"
for name, path in help_files.items():
    assert path.read_bytes() == expected_help[name].read_bytes(), f"Stale documentation: {name}"
assert {n.split("/")[0] for n in help_files} == {"Documentation.html", "DocAI.md", "DocData"}
info = json.loads(help_files["DocData/build-info.json"].read_bytes())
assert info["version"] == version and info["modules"] == ["image", "gallery"]
assert info["publicApiOnly"]
assert not any(re.search(r"\.(cpp|h|hpp|hlsl|ts|py|ps1|tgz)$", n) for n in help_files), "Implementation source exported"
assert {n for n in help_files if re.fullmatch(r"DocData/media-.+\.js", n)} == {"DocData/media-image.js", "DocData/media-gallery.js"}
manifest = json.loads(help_files["DocData/manifest.json"].read_bytes())
assert [x["code"] for x in manifest["locales"]] == ["en", "fr"]
assert not any(x.get("kind") == "source" for x in manifest["pages"])
for notice in ("exiv2-COPYING", "exiv2-LICENSE.txt", "exiv2-doc-COPYING-XMPSDK", "expat-expat-COPYING", "zlib-LICENSE", "nlohmann-LICENSE.MIT", "cyinstaller-client-LICENSE"):
    assert "licenses/" + notice in files, f"License missing: {notice}"
assert any(n.startswith("licenses/CyInstaller-") for n in files), "Engine notices missing"
if sys.platform == "win32":
    import ctypes
    import _ctypes
    with tempfile.TemporaryDirectory(prefix="package-native-", dir=ROOT / "build") as folder:
        isolated = Path(folder)
        for name in ("metadata_exiv2.dll", "raw.dll", "vcomp140.dll"):
            (isolated / name).write_bytes(files["plugins/" + name].read_bytes())
        for name, entry in (("metadata_exiv2.dll", "CyImg_GetMetadataPlugin"), ("raw.dll", "CyImg_GetPlugin")):
            library = ctypes.WinDLL(str(isolated / name), winmode=0x100 | 0x800)
            try:
                assert getattr(library, entry), name
            finally:
                _ctypes.FreeLibrary(library._handle)
    print("Isolated metadata and RAW DLL loading passed.")

if args.release_dir:
    release = ROOT / args.release_dir
    update = json.loads((release / "update.json").read_bytes())
    assert update["app_id"] == "mrmybal.cyimgview" and update["version"] == version
    assert update["engine"]["min_protocol"] == 1 and update["engine"]["version"] == "0.1.0"
    assert not (release / "update.json.sig").exists()
    sums = {}
    for line in (release / "SHA256SUMS.txt").read_text().splitlines():
        digest, name = line.split(maxsplit=1)
        name = name.lstrip(" *")
        assert Path(name).name == name and name not in sums
        sums[name] = digest.lower()
    actual = {p.name for p in release.iterdir() if p.is_file()} - {"SHA256SUMS.txt"}
    assert set(sums) == actual, "Hash manifest does not cover every release asset"
    for name, digest in sums.items():
        assert hashlib.sha256((release / name).read_bytes()).hexdigest() == digest, name
    def verify_asset(asset):
        name = asset["file"]
        assert Path(name).name == name
        data = (release / name).read_bytes()
        assert len(data) == asset["size"] and hashlib.sha256(data).hexdigest() == asset["sha256"], name
        return release / name
    verify_asset(update["manifest"])
    contract = json.loads((release / update["manifest"]["file"]).read_bytes())
    assert contract["app"]["id"] == "mrmybal.cyimgview"
    assert contract["signing"] == {"mode": "github"}
    assets = update["assets"]["win-x64"]
    archive = verify_asset(assets["payload"])
    verify_asset(assets["portable_payload"])
    with zipfile.ZipFile(release / f"CyImgView-{version}-win-x64-portable.zip") as portable:
        assert portable.testzip() is None
        marker = json.loads(portable.read("_cyinstall/portable.json"))
        assert marker["app_id"] == update["app_id"] and marker["portable_format"] == 1
        receipt = json.loads(portable.read("_cyinstall/app-install.json"))
        assert receipt["portable"] is True and receipt["install_dir"] == "."
    setup = verify_asset(assets["setup"])
    assert setup.read_bytes()[:2] == b"MZ"
    engine = verify_asset(assets["engine"])
    with zipfile.ZipFile(engine) as z:
        assert set(z.namelist()) == {"cyinstall.exe", "cyinstall-ui.exe"} and z.testzip() is None
        assert all(z.read(n)[:2] == b"MZ" for n in z.namelist())
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        names = [n for n in z.namelist() if not n.endswith("/")]
        assert len(names) == len(set(names)) and set(names) == set(files), "Wrong ZIP layout or contents"
        for name in names:
            path = PurePosixPath(name)
            assert not path.is_absolute() and ".." not in path.parts and "\\" not in name
            assert z.read(name) == files[name].read_bytes(), f"Stale ZIP file: {name}"
    print(f"Complete CyInstaller export: {len(sums)} hashed assets; root payload ZIP identical; GitHub verification mode.")
print(f"Payload checks: {version}; {len(files)} files; {len(help_files)} reader resources; {len(manifest['pages'])} EN/FR pages; image + gallery.")
