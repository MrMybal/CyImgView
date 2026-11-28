#!/usr/bin/env python3
"""Assemble Linux assets with CyInstaller in GitHub mode."""
from pathlib import Path
import argparse, hashlib, json, subprocess
from stage_payload import ROOT, guarded_output, version

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--payload',default='dist/linux-x64')
    p.add_argument('--engine-dir',required=True)
    p.add_argument('--output',default='')
    p.add_argument('--previous')
    args=p.parse_args();v=version();payload=(ROOT/args.payload).resolve();engine=Path(args.engine_dir).resolve()
    out=guarded_output(ROOT/(args.output or f'dist/cyinstaller-linux/v{v}'))
    assert not out.exists() or not any(out.iterdir()),'Use a new release output directory.'
    out.mkdir(parents=True,exist_ok=True)
    for name in ('cyinstall','cyinstall-ui'):
        assert (engine/name).read_bytes()[:4]==b'\x7fELF' and (engine/name).read_bytes()[18:20]==b'\x3e\x00', f'Native Linux x64 engine missing: {name}'
    cli=engine/'cyinstall';lock=json.loads((ROOT/'.cyinstaller/engine.lock.json').read_text())
    assert subprocess.check_output([str(cli),'--version'],text=True).strip()==lock['version']
    manifest=ROOT/'.cyinstaller/cyinstaller.json'
    subprocess.run([str(cli),'--json','manifest','validate',str(manifest)],check=True)
    command=[str(cli),'release','--manifest',str(manifest),'--changelog',str(ROOT/'CHANGELOG.md'),'--app-dir',str(payload),'--version',v,'--platform','linux-x64','--out',str(out),'--no-websetup']
    if args.previous:command+=['--previous',args.previous]
    subprocess.run(command,check=True)
    for name in out.glob('*.run'):name.chmod(0o755)
    sums=''.join(hashlib.sha256(f.read_bytes()).hexdigest()+'  '+f.name+'\n' for f in sorted(out.iterdir()) if f.is_file() and f.name!='SHA256SUMS.txt')
    (out/'SHA256SUMS.txt').write_text(sums)
    print(f'Linux release: {out}')

if __name__=='__main__':main()
