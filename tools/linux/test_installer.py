#!/usr/bin/env python3
"""Exercise the real native app/setup/update in an isolated CyInstaller sandbox.

Run under xvfb-run on a Linux x64 desktop or CI runner. Only this script's child
processes and fresh build/ directory are touched. Publisher keys are ephemeral.
"""
from pathlib import Path
import argparse
import base64
import hashlib
import json
import os
import shutil
import signal
import subprocess
import time
import uuid

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--payload', default='dist/linux-x64')
    parser.add_argument('--engine-dir', required=True)
    parser.add_argument('--next-executable', required=True)
    parser.add_argument('--capture-setup', action='store_true', help='Exercise the real graphical setup using its built-in capture/autopilot mode')
    args = parser.parse_args()
    payload = (ROOT / args.payload).resolve()
    cli = Path(args.engine_dir).resolve() / 'cyinstall'
    next_executable = Path(args.next_executable).resolve()
    work = ROOT / 'build' / ('linux-installer-acceptance-' + uuid.uuid4().hex)
    work.mkdir(parents=True)
    sandbox, releases = work / 'sandbox', work / 'releases'
    home = sandbox / 'home'
    config = home / '.config/CyImgView'
    documents = home / 'Documents'
    install = home / '.local/opt/CyImgView-CyInstaller'
    state = home / '.local/share/cyinstaller/apps/mrmybal.cyimgview'
    for directory in (config, documents, sandbox / 'tmp', home / '.local/share/applications'):
        directory.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, CYI_SANDBOX=str(sandbox), CYI_RELEASES_DIR=str(releases),
               CYI_TEST_NO_ELEVATION='1', XDG_CONFIG_HOME=str(home / '.config'),
               XDG_DATA_HOME=str(home / '.local/share'), XDG_CACHE_HOME=str(home / '.cache'),
               TMPDIR=str(sandbox / 'tmp'), QT_QPA_PLATFORM='xcb')
    checks, children = [], []
    installed = False

    def check(condition, name):
        if not condition:
            raise AssertionError(name)
        checks.append(name)
        print('PASS ' + name, flush=True)

    def command(arguments, executable=cli, allowed=(0,)):
        process = subprocess.run([str(executable), *map(str, arguments)], env=env,
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                 text=True, timeout=600)
        with (work / 'engine.log').open('a', encoding='utf-8') as log:
            # No signing key contents or credentials enter command output.
            log.write(process.stdout + '\n')
        result = {}
        for line in process.stdout.splitlines():
            try:
                item = json.loads(line)
                if item.get('type') == 'result':
                    result = item
            except (ValueError, AttributeError):
                pass
        if process.returncode not in allowed:
            raise RuntimeError(f'CyInstaller exit {process.returncode}: {process.stdout[-6000:]}')
        return process.returncode, result

    def wait(predicate, seconds=120):
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            if predicate():
                return True
            time.sleep(.1)
        return False

    def digest(file):
        return hashlib.sha256(file.read_bytes()).hexdigest()

    def text(file):
        return file.read_text(encoding='utf-8') if file.exists() else ''

    def native_version(binary):
        version_env = dict(env, LD_LIBRARY_PATH=str(payload / 'lib'))
        return subprocess.check_output([str(binary), '--version'], env=version_env, text=True).strip()

    def stop_our_applications():
        # Follow relaunch by executable path, never by a global process name.
        for directory in Path('/proc').iterdir():
            if not directory.name.isdigit():
                continue
            try:
                if (directory / 'exe').resolve() == install / 'CyImgView':
                    os.kill(int(directory.name), signal.SIGTERM)
            except (FileNotFoundError, PermissionError, ProcessLookupError):
                pass
        for child in children:
            if child.poll() is None:
                child.terminate()
                child.wait(timeout=30)

    try:
        settings = config / 'settings.ini'
        settings.write_text('[settings]\nlanguage=fr\ncustom_marker=preserve-me\n[update]\nauto=0\n', encoding='utf-8')
        personal = config / 'personal.ini'
        personal.write_text('Personal photo presets: preserve', encoding='utf-8')
        project = documents / 'Projet été 日本 "test" \\ original.cyimg'
        shutil.copy2(ROOT / 'linux/tests/fixtures/windows.cyimg', project)
        project_hash, personal_hash = digest(project), digest(personal)
        mimeapps = home / '.config/mimeapps.list'
        mimeapps.write_text('[Default Applications]\nimage/png=existing-viewer.desktop;\n', encoding='utf-8')
        defaults = digest(mimeapps)
        manifest_dir = work / 'manifest'
        shutil.copytree(ROOT / '.cyinstaller/assets', manifest_dir / 'assets')
        manifest = json.loads((ROOT / '.cyinstaller/cyinstaller.json').read_text(encoding='utf-8'))
        manifest['install']['launch_after_install'] = False
        # The real release's Debian package is installed separately through APT.
        manifest['linux_packages']['deb']['enabled'] = False
        manifest_file = manifest_dir / 'cyinstaller.json'
        manifest_file.write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding='utf-8')
        base, next_version = native_version(payload / 'CyImgView'), native_version(next_executable)
        check(tuple(map(int, next_version.split('.'))) > tuple(map(int, base.split('.'))),
              'two real native application binaries have increasing versions')
        next_payload = work / 'next-payload'
        shutil.copytree(payload, next_payload)
        shutil.copy2(next_executable, next_payload / 'CyImgView')
        changelog = work / 'CHANGELOG.md'
        changelog.write_text(f'# Acceptance\n\n## [{next_version}] - 2026-11-27\n<!-- cyinstaller: severity=recommended -->\n- Next native app.\n\n## [{base}] - 2026-11-27\n- Base native app.\n', encoding='utf-8')
        repo = releases / 'MrMybal/CyImgView'
        first, second = repo / ('v' + base), repo / ('v' + next_version)
        for app, version, out, previous in ((payload, base, first, None), (next_payload, next_version, second, first / 'update.json')):
            arguments = ['--json', 'release', '--manifest', manifest_file, '--changelog', changelog,
                         '--app-dir', app, '--version', version, '--platform', 'linux-x64',
                         '--out', out, '--no-websetup']
            if previous:
                arguments += ['--previous', previous]
            command(arguments)
        check(not (second / 'update.json.sig').exists(), 'two GitHub-mode Linux releases generated by the pinned engine')
        portable_a, portable_b = work / 'portable-a', work / 'portable-b'
        portable_zip = first / f'CyImgView-{base}-linux-x64-portable.zip'
        for copy in (portable_a, portable_b):
            subprocess.run(['unzip', '-q', str(portable_zip), '-d', str(copy)], check=True)
        moved = work / 'portable-moved'
        portable_a.rename(moved)
        marker = moved / 'UserData/config/portable-test.txt'
        marker.parent.mkdir(parents=True, exist_ok=True)
        marker.write_text('keep this setting', encoding='utf-8')
        marker_hash = digest(marker)
        local_engine = moved / '_cyinstall/cyinstall'
        command(['--json', 'update', '--apply'], local_engine)
        check(native_version(moved / 'CyImgView') == next_version and
              native_version(portable_b / 'CyImgView') == base and digest(marker) == marker_hash,
              'moved portable updates independently and keeps its data')
        command(['--json', 'rollback'], local_engine)
        check(native_version(moved / 'CyImgView') == base and digest(marker) == marker_hash,
              'portable rollback restores version and keeps data')
        occupied = sandbox / 'occupied'
        occupied.mkdir()
        marker = occupied / 'existing.txt'
        marker.write_text('Preserve this directory', encoding='utf-8')
        before = digest(marker)
        code, _ = command(['--json', 'install', '--manifest', manifest_file, '--payload', first / f'CyImgView-{base}-linux-x64.zip',
                           '--version', base, '--dir', occupied, '--defaults', '--no-launch'], allowed=tuple(range(1, 104)))
        check(code != 0 and digest(marker) == before, 'occupied destination rejected without changing its files')
        setup = first / f'CyImgView-{base}-linux-x64-setup.run'
        setup.chmod(0o755)
        command(['--lang', 'fr', '--capture-dir', work / 'setup-captures'] if args.capture_setup else ['--silent'], setup)
        if args.capture_setup:
            check(len(list((work / 'setup-captures').glob('*.png'))) >= 3, 'graphical native setup visits and captures its real installation pages')
        installed = True
        check((install / '_cyinstall/app-install.json').is_file() and (install / '_cyinstall/cyinstall-ui').is_file(),
              'real offline .run setup installs native app, engine, UI and receipt')
        installed_cli = install / '_cyinstall/cyinstall'
        application = install / 'CyImgView'
        check('custom_marker=preserve-me' in text(settings), 'pre-existing configuration preserved')
        check(digest(mimeapps) == defaults, 'existing default image application preserved')
        desktop_files = list((home / '.local/share/applications').glob('*.desktop'))
        check(bool(desktop_files) and any(str(application) in text(file) for file in desktop_files), 'native desktop launcher registered')
        check(any('cyimg-document' in text(file) for file in desktop_files), 'project association uses its separate document icon')
        mutable = install / 'plugins/effects/Personal.hlsl'
        mutable.parent.mkdir(parents=True, exist_ok=True)
        mutable.write_text('// Personal file retained for Windows interoperability; not executed on Linux.\n', encoding='utf-8')
        mutable_hash = digest(mutable)
        log = (work / 'application.log').open('ab')
        child = subprocess.Popen([str(application), str(project)], env=env, stdout=log, stderr=log)
        children.append(child)
        check(wait(lambda: 'preferences_migrated=1' in text(settings)) and child.poll() is None,
              'real native app starts and migrates automatic update preference')
        _, preference = command(['--json', 'config', 'get', 'auto_check'], installed_cli)
        check(preference.get('value') is False, 'disabled automatic checks retained by CyInstaller')
        code, available = command(['--json', 'check'], installed_cli, allowed=(100,))
        check(code == 100 and available.get('latest_version') == next_version, 'next native version discovered')
        update = json.loads((second / 'update.json').read_text(encoding='utf-8'))
        archive = second / update['assets']['linux-x64']['payload']['file']
        archive_bytes = archive.read_bytes()
        try:
            changed = bytearray(archive_bytes)
            changed[0] ^= 1
            archive.write_bytes(changed)
            code, _ = command(['--json', 'update', '--download-only'], installed_cli, allowed=(4,))
            check(code == 4 and digest(project) == project_hash, 'tampered payload rejected with personal project intact')
        finally:
            archive.write_bytes(archive_bytes)
        code, _ = command(['--json', 'update', '--download-only'], installed_cli, allowed=(102,))
        check(code == 102, 'complete native update downloaded and verified')
        # Engine protocol uses Windows-style argument quoting on both platforms.
        relaunch_args = subprocess.list2cmdline([str(project)])
        command(['--json', 'update', '--apply', '--wait-pid', child.pid, '--relaunch', '--relaunch-args', relaunch_args], installed_cli)
        check(wait(lambda: f'last_updated_from={base}' in text(settings) and not (state / 'startup.json').exists()),
              'updated native app relaunches and confirms healthy startup')
        check(native_version(application) == next_version, 'installed executable matches the signed next version')
        check(digest(project) == project_hash and digest(personal) == personal_hash, 'Unicode project and personal presets preserved')
        check(digest(mutable) == mutable_hash, 'user-added mutable plugin files preserved')
        command(['--json', 'verify'], installed_cli)
        check(True, 'installed files verify after update and mutable file addition')
        stop_our_applications()
        command(['--json', 'rollback'], installed_cli)
        check(native_version(application) == base, 'rollback restores the previous native executable')
        command(['--json', 'update', '--apply'], installed_cli)
        suggested = False
        for _ in range(manifest['update']['confirm_attempts'] + 1):
            code, _ = command(['--json', 'startup'], installed_cli, allowed=(0, 103))
            if code == 103:
                suggested = True
                break
        check(suggested, 'unconfirmed startup attempts trigger recovery code 103')
        command(['--json', 'rollback'], installed_cli)
        check(not (state / 'startup.json').exists(), 'rollback clears pending startup confirmation')
        command(['--json', '--yes', 'uninstall', '--clean', '--keep', 'config,data', '--include', 'user_files'], installed_cli)
        installed = False
        check(wait(lambda: not install.exists(), 25), 'native test installation fully uninstalled')
        check(digest(project) == project_hash and digest(personal) == personal_hash and settings.exists(),
              'uninstall preserves personal project and selected configuration')
        check(digest(mimeapps) == defaults, 'uninstall preserves the existing image default')
        check(not any(file.exists() for file in desktop_files), 'managed desktop launchers removed')
        print(f'{len(checks)} native installer acceptance checks passed: {work}', flush=True)
    finally:
        stop_our_applications()
        if installed and (install / '_cyinstall/cyinstall').exists():
            try:
                command(['--json', '--yes', 'uninstall', '--clean', '--keep', 'config,data', '--include', 'user_files'], install / '_cyinstall/cyinstall')
            except Exception as error:
                print(f'Test installation retained at {install}: {error}', flush=True)
        (work / 'report.json').write_text(json.dumps({'checks': checks, 'passed': len(checks),
            'platform': os.uname()._asdict() if hasattr(os.uname(), '_asdict') else list(os.uname())}, indent=2), encoding='utf-8')


if __name__ == '__main__':
    main()
