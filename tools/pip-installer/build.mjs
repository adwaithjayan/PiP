import {readFileSync, writeFileSync, mkdirSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {build} from 'esbuild';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('.',import.meta.url)));
const bin=readFileSync('../../build/merged-binary.bin');
if (bin.length>0x400000 || bin.length<=0x300000 || bin[0]!==0xe9 || bin[12]!==9 || bin[0x10000]!==0xe9 ||
    bin[0x1000c]!==9 || !bin.includes('pip-zero-096')) throw Error('Expected the merged Pip S3-Zero image at offset 0.');
const sha=createHash('sha256').update(bin).digest('hex');
const js=await build({entryPoints:['client.js'],bundle:true,write:false,format:'iife',platform:'browser',
  target:'chrome110',minify:true,legalComments:'inline',define:{EXPECTED_SHA:JSON.stringify(sha)}});
const notices=['../../LICENSE','../../third_party/esp-wifi-connect/LICENSE','node_modules/esptool-js/LICENSE',
'node_modules/esp-flasher-stub/LICENSE-APACHE','node_modules/esp-flasher-stub/LICENSE-MIT',
'node_modules/pako/LICENSE','node_modules/atob-lite/LICENSE.md'];
const licenses=notices.map(f=>f+'\n'+readFileSync(f,'utf8')).join('\n\n').replaceAll('&','&amp;').replaceAll('<','&lt;');
const values={
  GIF:readFileSync('Pip.gif').toString('base64'), BINARY:bin.toString('base64'), HASH:sha,
  JS:js.outputFiles[0].text.replaceAll(/<\/script/gi,'<\\/script'), LICENSES:licenses
};
mkdirSync('out',{recursive:true});
writeFileSync('out/Install-Pip.html',readFileSync('index.html','utf8').replace(/__(GIF|HASH|BINARY|JS|LICENSES)__/g,(_,key)=>values[key]));
console.log('Packaged',bin.length,'bytes, SHA-256',sha);
