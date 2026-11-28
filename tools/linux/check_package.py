#!/usr/bin/env python3
"""Verify the Linux payload and signed release, on Linux or the Windows signing host."""
from pathlib import Path, PurePosixPath
import argparse
import hashlib
import json
import re
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--payload', default='dist/linux-x64')
    parser.add_argument('--release-dir')
    args = parser.parse_args()
    payload = ROOT / args.payload
    files = {f.relative_to(payload).as_posix(): f for f in payload.rglob('*') if f.is_file()}
    allowed = {'CyImgView', 'plugins', 'lib', 'qtplugins', 'translations', 'resources',
               'licenses', 'Documentation', 'LICENSE', 'README.md', 'README.fr.md', 'qt.conf'}
    assert files and 'CyImgView' in files
    elf_files = []
    for name, file in files.items():
        path = PurePosixPath(name)
        assert path.parts[0] in allowed, name
        assert not {'_cyinstall', '.git', 'testplugins', 'node_modules'}.intersection(path.parts), name
        assert not re.search(r'(publisher\.key|settings\.ini|windows\.cyimg|editor-test\.cyimg|\.pdb$|\.cpp$)', name, re.I), name
        if file.open('rb').read(4) == b'\x7fELF':
            data = file.read_bytes()
            assert data[4:6] == b'\x02\x01' and data[18:20] == b'\x3e\x00', name
            elf_files.append(name)
    for name in ('CyImgView', 'plugins/libmetadata_exiv2.so', 'plugins/libraw.so',
                 'plugins/libfx_extra.so', 'plugins/libbw_mode.so', 'qtplugins/platforms/libqxcb.so'):
        assert name in elf_files, name
    assert 'translations/qtbase_fr.qm' in files
    assert len([n for n in files if n.startswith('licenses/')]) > 20
    build = json.loads(files['resources/linux-build.json'].read_bytes())
    header = (ROOT / 'src/version.h').read_text(encoding='utf-8-sig')
    version = '.'.join(re.search(rf'CYIMG_VERSION_{part} (\d+)', header)[1] for part in ('MAJOR','MINOR','PATCH'))
    assert build['version'] == version and build['arch'] == 'x86_64'
    assert tuple(map(int, build['requiredGlibc'].split('.'))) <= (2,35)
    info = json.loads(files['Documentation/DocData/build-info.json'].read_bytes())
    assert info['version'] == version and info['modules'] == ['image','gallery'] and info['publicApiOnly']
    manual = json.loads(files['Documentation/DocData/manifest.json'].read_bytes())
    assert [item['code'] for item in manual['locales']] == ['en','fr']
    assert len([p for p in manual['pages'] if p['id']=='linux']) == 2
    assert {n for n in files if re.fullmatch(r'Documentation/DocData/media-.+\.js',n)} == {
        'Documentation/DocData/media-image.js','Documentation/DocData/media-gallery.js'}
    if args.release_dir:
        release = ROOT / args.release_dir
        update = json.loads((release / 'update.json').read_bytes())
        assert update['app_id'] == 'mrmybal.cyimgview' and update['version'] == version
        subprocess.run(['node', str(ROOT / 'tools/verify_cyinstaller_signature.mjs'), str(release)], check=True)
        sums = {}
        for line in (release / 'SHA256SUMS.txt').read_text().splitlines():
            digest, name = line.split(maxsplit=1)
            name = name.lstrip(' *')
            assert Path(name).name == name and name not in sums
            sums[name] = digest
        assert set(sums) == {f.name for f in release.iterdir() if f.is_file()} - {'SHA256SUMS.txt'}
        for name, digest in sums.items():
            assert hashlib.sha256((release / name).read_bytes()).hexdigest() == digest, name
        def asset(record):
            name=record['file']
            assert Path(name).name == name
            file=release/name
            assert file.stat().st_size==record['size'] and hashlib.sha256(file.read_bytes()).hexdigest()==record['sha256'], name
            return file
        contract=json.loads(asset(update['manifest']).read_bytes())
        assert contract==json.loads((ROOT/'.cyinstaller/cyinstaller.json').read_bytes())
        linux=update['assets']['linux-x64']
        asset(linux['portable_payload'])
        assert (release / f'CyImgView-{version}-linux-x64.deb').read_bytes().startswith(b'!<arch>\n')
        with zipfile.ZipFile(release / f'CyImgView-{version}-linux-x64-portable.zip') as portable:
            assert portable.testzip() is None
            receipt = json.loads(portable.read('_cyinstall/app-install.json'))
            assert receipt['app_id'] == update['app_id'] and receipt['portable'] and receipt['install_dir'] == '.'
        setup = asset(linux['setup']).read_bytes()
        assert setup[:4] == b'\x7fELF' and setup[-8:] == b'CYISETUP'
        with zipfile.ZipFile(asset(linux['engine'])) as archive:
            assert set(archive.namelist())=={'cyinstall','cyinstall-ui'} and archive.testzip() is None
            assert all(archive.read(name)[:4]==b'\x7fELF' for name in archive.namelist())
        with zipfile.ZipFile(asset(linux['payload'])) as archive:
            names=[name for name in archive.namelist() if not name.endswith('/')]
            assert len(names)==len(set(names)) and set(names)==set(files) and archive.testzip() is None
            for name in names:
                path=PurePosixPath(name)
                assert not path.is_absolute() and '..' not in path.parts and '\\' not in name
                assert archive.read(name)==files[name].read_bytes(), name
            assert (archive.getinfo('CyImgView').external_attr >> 16) & 0o111
    print(f'Linux package verified: {version}; {len(files)} files; {len(elf_files)} x64 ELF files; Qt {build["qt"]}; glibc {build["requiredGlibc"]}; complete EN/FR reader.')


if __name__=='__main__':
    main()
