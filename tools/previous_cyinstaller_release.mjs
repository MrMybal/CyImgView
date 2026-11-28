// Select by SemVer, not publication date. Only public app-release assets are fetched.
import { readFileSync, writeFileSync, mkdirSync, appendFileSync, existsSync } from 'node:fs';
import { resolve, join } from 'node:path';
import { verifyPublisherDocument } from './verify_cyinstaller_signature.mjs';

export function semver(value) {
  const m = /^v?(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)(?:-([0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*))?(?:\+[0-9A-Za-z-]+(?:\.[0-9A-Za-z-]+)*)?$/.exec(value);
  if (!m) return null;
  const pre = m[4]?.split('.') ?? [];
  if (pre.some(x => /^\d+$/.test(x) && x.length > 1 && x[0] === '0')) return null;
  return { core: m.slice(1,4).map(BigInt), pre };
}
export function compare(a, b) {
  for (let i=0;i<3;i++) if (a.core[i] !== b.core[i]) return a.core[i] > b.core[i] ? 1 : -1;
  if (!a.pre.length || !b.pre.length) return a.pre.length ? -1 : b.pre.length ? 1 : 0;
  for (let i=0;i<Math.min(a.pre.length,b.pre.length);i++) {
    const x=a.pre[i], y=b.pre[i]; if(x===y) continue;
    const xn=/^\d+$/.test(x), yn=/^\d+$/.test(y);
    if(xn&&yn) return BigInt(x)>BigInt(y)?1:-1;
    if(xn!==yn) return xn?-1:1;
    return x>y?1:-1;
  }
  return Math.sign(a.pre.length-b.pre.length);
}
if (process.argv[2] !== '--self-test') {
  const version = process.argv[2], current=semver(version);
  if(!current) throw Error('Expected a SemVer version argument');
  const repo='MrMybal/CyImgView', out=resolve('.cyinstaller-work/previous');
  mkdirSync(out,{recursive:true});
  if(existsSync(join(out,'update.json'))) throw Error('Previous-release output must be fresh');
  async function download(url, limit, api=false) {
    const headers={'User-Agent':'CyImgView-release-builder','Accept':'application/vnd.github+json'};
    if(api&&process.env.GH_TOKEN) headers.Authorization=`Bearer ${process.env.GH_TOKEN}`;
    const response=await fetch(url,{headers,signal:AbortSignal.timeout(30000),redirect:api?'error':'follow'});
    if(!response.ok) throw Error(`GitHub request failed: ${response.status}`);
    let size=0; const chunks=[];
    for await(const part of response.body){size+=part.length;if(size>limit) throw Error('GitHub response exceeds release metadata limit');chunks.push(part);}
    return Buffer.concat(chunks);
  }
  const releases=[];
  for(let page=1;;page++){
    const rows=JSON.parse((await download(`https://api.github.com/repos/${repo}/releases?per_page=100&page=${page}`,16*1024*1024,true)).toString('utf8'));
    releases.push(...rows.filter(r=>!r.draft&&semver(r.tag_name)));
    if(rows.length<100) break;
  }
  const latest=!current.pre.length&&!releases.some(r=>!semver(r.tag_name).pre.length&&compare(semver(r.tag_name),current)>0);
  const previous=releases.filter(r=>compare(semver(r.tag_name),current)<0).sort((a,b)=>compare(semver(b.tag_name),semver(a.tag_name)));
  let found='';
  for(const release of previous){
    const names=new Set(release.assets.map(a=>a.name));
    const metadata=names.has('update.json'), signature=names.has('update.json.sig');
    if(!metadata&&!signature) continue; // historical legacy release, not signed protocol
    if(!metadata||!signature) throw Error(`Incomplete signed release: ${release.tag_name}`);
    for(const name of ['update.json','update.json.sig']){
      const url=release.assets.find(a=>a.name===name).browser_download_url;
      if(!url.startsWith(`https://github.com/${repo}/releases/download/`)) throw Error('Unexpected GitHub asset URL');
      // Public assets are fetched without the API credential, including redirects.
      writeFileSync(join(out,name),await download(url,name.endsWith('.sig')?1024:4*1024*1024));
    }
    const raw=readFileSync(join(out,'update.json')), prior=JSON.parse(raw);
    if(prior.app_id!=='mrmybal.cyimgview'||compare(semver(prior.version),semver(release.tag_name))!==0) throw Error('Previous release identity/version mismatch');
    const manifest=JSON.parse(readFileSync('.cyinstaller/cyinstaller.json','utf8'));
    verifyPublisherDocument(raw,readFileSync(join(out,'update.json.sig'),'utf8'),manifest.signing.publisher_key);
    found=join(out,'update.json'); break;
  }
  const result=`previous=${found}\nlatest=${latest}\n`;
  if(process.env.GITHUB_OUTPUT) appendFileSync(process.env.GITHUB_OUTPUT,result);
  writeFileSync('.cyinstaller-work/previous-selection.json',JSON.stringify({previous:found,latest},null,2));
  console.log(found?`Verified previous release: ${found}`:'First signed release; no previous signed history');
} else {
  const order=['1.0.0-alpha','1.0.0-alpha.1','1.0.0-alpha.beta','1.0.0-beta','1.0.0-beta.2','1.0.0-beta.11','1.0.0-rc.1','1.0.0','1.0.1','1.1.0','2.0.0'];
  for(let i=1;i<order.length;i++) if(compare(semver(order[i-1]),semver(order[i]))!==-1) throw Error('SemVer order');
  if(semver('1.0.0-01')||semver('01.0.0')||compare(semver('v1.2.3+build'),semver('1.2.3'))!==0) throw Error('SemVer validation');
  console.log('Release ordering self-test passed');
}
