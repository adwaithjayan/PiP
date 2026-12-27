import {readFileSync, writeFileSync, mkdirSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {build} from 'esbuild';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('.',import.meta.url)));
const bin=readFileSync(process.env.PIP_IMAGE || '../.build/xiaozhi/build/merged-binary.bin');
if (bin.length>0x400000 || bin.length<=0x300000 || bin[0]!==0xe9 || bin[12]!==9 || bin[0x10000]!==0xe9 ||
    bin[0x1000c]!==9 || !bin.includes('pip-zero-096') || !bin.includes('lumi-s3-zero') || !bin.includes('1.2.0-beta.1')) throw Error('Expected the merged Pip S3-Zero image at offset 0.');
const sha=createHash('sha256').update(bin).digest('hex');
const catalog=JSON.parse(readFileSync('releases.json','utf8'));
const tags=catalog.filter(r=>r.tag!=='v1.2.0-beta.1').map(({tag,sha256})=>({tag,sha256}));
tags.push({tag:'v1.2.0-beta.1',sha256:sha});
const js=await build({stdin:{contents:readFileSync('client.js','utf8')+'\n'+readFileSync('studio.js','utf8'),resolveDir:process.cwd(),loader:'js'},bundle:true,write:false,format:'iife',platform:'browser',
  target:'chrome110',minify:true,legalComments:'inline',define:{RELEASES:JSON.stringify(tags)}});
const notices=['../LICENSE','../tools/WIFI-LICENSE.txt','node_modules/esptool-js/LICENSE',
'node_modules/esp-flasher-stub/LICENSE-APACHE','node_modules/esp-flasher-stub/LICENSE-MIT',
'node_modules/pako/LICENSE','node_modules/atob-lite/LICENSE.md'];
const licenses=notices.map(f=>f+'\n'+readFileSync(f,'utf8')).join('\n\n').replaceAll('&','&amp;').replaceAll('<','&lt;');
const values={
  GIF:readFileSync('Pip.gif').toString('base64'), BINARY:bin.toString('base64'), HASH:sha,
  JS:js.outputFiles[0].text.replaceAll(/<\/script/gi,'<\\/script'), LICENSES:licenses
};
mkdirSync('out',{recursive:true});
writeFileSync('out/releases.json',JSON.stringify(tags,null,2)+'\n');
for (const file of ['Install-Pip.html', 'index.html']) {
  if(file==='index.html')values.BINARY='';
  writeFileSync('out/'+file,readFileSync('index.html','utf8').replace(/__(GIF|HASH|BINARY|JS|LICENSES)__/g,(_,key)=>values[key]));
}
console.log('Packaged',bin.length,'bytes, SHA-256',sha);
