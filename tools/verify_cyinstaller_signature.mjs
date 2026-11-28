// Verify raw update.json bytes with the application's pinned public Ed25519 identity.
import { readFileSync } from 'node:fs';
import { createPublicKey, verify } from 'node:crypto';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
export function verifyPublisherDocument(raw, signatureText, publisherKey) {
  if(!/^ed25519:[A-Za-z0-9+/]{43}=$/.test(publisherKey)||! /^[A-Za-z0-9+/]{86}==$/.test(signatureText.trim())) throw Error('Invalid Ed25519 key/signature encoding');
  const bytes=Buffer.from(publisherKey.slice(8),'base64');
  const signature=Buffer.from(signatureText.trim(),'base64');
  const key=createPublicKey({key:Buffer.concat([Buffer.from('302a300506032b6570032100','hex'),bytes]),format:'der',type:'spki'});
  if(bytes.length!==32||signature.length!==64||!verify(null,raw,key,signature)) throw Error('Invalid publisher signature');
}
if(process.argv[1]&&resolve(process.argv[1])===fileURLToPath(import.meta.url)) {
  const folder=resolve(process.argv[2]);
  const contract=JSON.parse(readFileSync(new URL('../.cyinstaller/cyinstaller.json',import.meta.url),'utf8'));
  verifyPublisherDocument(readFileSync(join(folder,'update.json')),readFileSync(join(folder,'update.json.sig'),'utf8'),contract.signing.publisher_key);
  console.log('Publisher Ed25519 signature verified.');
}
