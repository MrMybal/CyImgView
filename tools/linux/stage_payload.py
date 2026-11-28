#!/usr/bin/env python3
"""Build the self-contained Linux desktop payload; never creates _cyinstall state."""
from pathlib import Path
import argparse, hashlib, json, os, platform, re, shutil, subprocess

ROOT = Path(__file__).resolve().parents[2]

def run(*args):
    return subprocess.check_output(args, text=True).strip()

def version():
    text = (ROOT / 'src/version.h').read_text(encoding='utf-8-sig')
    return '.'.join(re.search(rf'CYIMG_VERSION_{part} (\d+)', text)[1] for part in ('MAJOR','MINOR','PATCH'))

def guarded_output(path):
    candidate = Path(path).absolute()
    for part in (candidate, *candidate.parents):
        if part.is_symlink():
            raise ValueError(f"Symlink in output path: {part}")
    path = candidate.resolve()
    if not any(path.is_relative_to(ROOT / name) and path != ROOT / name for name in ('dist','build')):
        raise ValueError('Generated payload must be a child of this project’s dist/ or build/.')
    for part in (path, *path.parents):
        if part == ROOT:
            break
        if part.is_symlink():
            raise ValueError(f'Symlink in generated output path: {part}')
    return path

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build-dir',default='build/linux-release')
    p.add_argument('--output',default='dist/linux-x64')
    p.add_argument('--max-glibc',default='2.35')
    args=p.parse_args()
    build=Path(args.build_dir).resolve(); out=guarded_output(ROOT / args.output)
    assert platform.machine()=='x86_64','This payload target is Linux x64.'
    cache=(build/'CMakeCache.txt').read_text()
    assert re.search(r'^CYIMG_DEVELOPMENT_BUILD:BOOL=OFF$',cache,re.M), 'Use a production build.'
    binary=build/'bin/CyImgView'
    assert run(str(binary),'--version')==version(), 'Native binary and source versions differ.'
    if out.exists():
        shutil.rmtree(out)
    for name in ('plugins','lib','qtplugins','translations','resources','licenses'):
        (out/name).mkdir(parents=True,exist_ok=True)
    shutil.copy2(binary,out/'CyImgView')
    for name in ('metadata_exiv2','raw','fx_extra','bw_mode'):
        shutil.copy2(build/f'bin/plugins/lib{name}.so',out/f'plugins/lib{name}.so')
    documentation=build/'bin/Documentation'
    info=json.loads((documentation/'DocData/build-info.json').read_text())
    assert info['version']==version() and info['modules']==['image','gallery'] and info['publicApiOnly']
    shutil.copytree(documentation,out/'Documentation')
    for name in ('LICENSE','README.md','README.fr.md'):
        if (ROOT/name).is_file():shutil.copy2(ROOT/name,out/name)
    shutil.copy2(ROOT/'docs/logo.png',out/'resources/app.png')
    shutil.copy2(ROOT/'src/cyimg-document.svg',out/'resources/cyimg-document.svg')
    qt=shutil.which('qmake6')
    assert qt,'Qt paths tool missing.'
    plugin_root=Path(run(qt,'-query','QT_INSTALL_PLUGINS'))
    for group in ('platforms','imageformats','wayland-graphics-integration-client','wayland-shell-integration','platforminputcontexts','accessiblebridge'):
        for source in (plugin_root/group).glob('*.so'):
            if group=='platforms' and source.name not in {'libqxcb.so','libqoffscreen.so','libqminimal.so','libqwayland-egl.so','libqwayland-generic.so'}:continue
            target=out/'qtplugins'/group/source.name;target.parent.mkdir(exist_ok=True)
            shutil.copy2(source,target)
    for name in ('platforms/libqxcb.so','platforms/libqoffscreen.so'):
        assert (out/'qtplugins'/name).is_file(), f'Missing Qt plugin: {name}'
    translations=Path(run(qt,'-query','QT_INSTALL_TRANSLATIONS'))
    assert (translations/'qtbase_fr.qm').is_file(),'Install qt6-translations-l10n.'
    shutil.copy2(translations/'qtbase_fr.qm',out/'translations/qtbase_fr.qm')
    (out/'qt.conf').write_text('[Paths]\nPrefix=.\nLibraries=lib\nPlugins=qtplugins\nTranslations=translations\n')
    # Keep glibc and graphics drivers owned by the distribution. Bundle Qt, image
    # codecs, ICU, font shaping, XCB/Wayland clients and their ordinary dependencies.
    system=re.compile(r'^(linux-vdso|ld-linux|lib(?:c|m|pthread|dl|rt|resolv|util)\.so|lib(?:GL|GLX|EGL|OpenGL|GLdispatch|drm|gbm)\.)')
    queue=[out/'CyImgView',*(out/'plugins').glob('*.so'),*(out/'qtplugins').rglob('*.so')]
    dependencies={}
    for file in queue:
        assert file.read_bytes()[18:20]==b'\x3e\x00',f'Foreign architecture: {file}'
        listing=run('ldd',str(file))
        assert 'not found' not in listing, f'Missing build dependency: {file}\n{listing}'
        for line in listing.splitlines():
            match=re.match(r'\s*(\S+)\s+=>\s+(/\S+)',line)
            if not match:continue
            soname,source=match.groups()
            if system.match(soname):continue
            if soname in dependencies:continue
            source=Path(source).resolve();dependencies[soname]=source
            destination=out/'lib'/soname;shutil.copy2(source,destination);queue.append(destination)
    for file in queue:
        relative=file.relative_to(out)
        rpath='$ORIGIN/lib' if relative==Path('CyImgView') else '$ORIGIN' if relative.parts[0]=='lib' else '$ORIGIN/../lib' if relative.parts[0]=='plugins' else '$ORIGIN/../../lib'
        subprocess.run(['patchelf','--set-rpath',rpath,str(file)],check=True)
        subprocess.run(['strip','--strip-unneeded',str(file)],check=True)
    # Record exact distro packages and ship their installed copyright/source notices.
    packages={}
    for name,source in dependencies.items():
        search=subprocess.run(['dpkg-query','-S',str(source)],text=True,capture_output=True)
        if search.returncode:continue
        package=search.stdout.split(': ',1)[0].split(', ')[0]
        packages[package]=run('dpkg-query','-W','-f=${Version}',package)
        notice=Path('/usr/share/doc')/package.split(':')[0]/'copyright'
        if notice.is_file():shutil.copy2(notice,out/'licenses'/(package.replace(':','-')+'.copyright'))
    for name in ('COPYING','LICENSE.txt','doc/COPYING-XMPSDK'):
        shutil.copy2(ROOT/'third_party/exiv2'/name,out/'licenses'/('exiv2-'+name.replace('/','-')))
    shutil.copy2(ROOT/'third_party/selawik/LICENSE.txt',out/'licenses/Selawik-OFL-1.1.txt')
    for source in (ROOT/'.cyinstaller/notices').glob('*'):
        if source.is_file():shutil.copy2(source,out/'licenses'/('CyInstaller-'+source.name))
    glibc=set()
    for file in queue:
        symbols=run('readelf','--version-info',str(file))
        glibc.update(re.findall(r'\bGLIBC_(\d+\.\d+)',symbols))
    max_glibc=max(glibc,key=lambda v:tuple(map(int,v.split('.'))))
    assert tuple(map(int,max_glibc.split('.'))) <= tuple(map(int,args.max_glibc.split('.'))), f'Build requires glibc {max_glibc}; target is {args.max_glibc}'
    (out/'resources/linux-build.json').write_text(json.dumps({'version':version(),'arch':platform.machine(),'requiredGlibc':max_glibc,'qt':run(qt,'-query','QT_VERSION'),'packages':packages},indent=2)+'\n')
    assert not (out/'_cyinstall').exists()
    forbidden={'settings.ini','publisher.key','editor-test.cyimg','windows.cyimg'}
    assert not any(f.name in forbidden for f in out.rglob('*'))
    print(f'Linux payload: {out}; {len(dependencies)} bundled libraries; glibc <= {max_glibc}')

if __name__=='__main__':main()
