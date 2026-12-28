import {readFileSync, writeFileSync, mkdirSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {build} from 'esbuild';
import {fileURLToPath} from 'node:url';
process.chdir(fileURLToPath(new URL('.',import.meta.url)));
const site=process.argv.includes('--site');
const version=JSON.parse(readFileSync('package.json','utf8')).version;
const catalog=JSON.parse(readFileSync('releases.json','utf8'));
const tags=catalog.map(({tag,label,sha256})=>({tag,label,sha256}));
const upgrades=JSON.parse(readFileSync('upgrade-sources.json','utf8')).map(r=>r.sha256);
const releaseTag='v'+version;
if(!tags.some(r=>r.tag===releaseTag)||new Set(tags.map(r=>r.sha256)).size!==tags.length||
    tags.some(r=>!r.label||!/^v[0-9]+[.][0-9]+[.][0-9]+$/.test(r.tag))||
    [...upgrades,...tags.map(r=>r.sha256)].some(x=>!/^[a-f0-9]{64}$/.test(x)))
  throw Error('Check the release labels, stable versions and firmware hashes.');
let binary='';
if(!site){
  const bin=readFileSync(process.env.PIP_IMAGE || '../.build/xiaozhi/build/merged-binary.bin');
  if (bin.length>0x400000 || bin.length<=0x300000 || bin[0]!==0xe9 || bin[12]!==9 ||
      bin[0x10000]!==0xe9 || bin[0x1000c]!==9 || !bin.includes('pip-zero-096') ||
      !bin.includes('pip-s3-zero') || !bin.includes('PIP V'+version+'\0') || !bin.includes(version+'\0')) throw Error('Expected a merged PiP S3-Zero image at offset 0.');
  const sha256=createHash('sha256').update(bin).digest('hex');
  // Custom images belong only to the self-contained installer.
  const current=tags.find(r=>r.tag===releaseTag);
  if(current.sha256!==sha256){
    upgrades.push(current.sha256);
    current.sha256=sha256;
  }
  binary=bin.toString('base64');
  console.log('Packaged',bin.length,'bytes, SHA-256',sha256);
}
const fields={};
for(const line of readFileSync('../firmware/profile_fields.inc','utf8').split('\n')){
  const field=line.match(/^PIP_FIELD\((\w+), (\d+), (\d+), (\d+)\)/);
  if(field)fields[field[1]]=field.slice(2).map(Number);
}
if(!fields.wake)throw Error('Missing device calibration schema');
const js=await build({stdin:{contents:['layout.js','client.js','playlist.js','studio.js'].map(f=>readFileSync(f,'utf8')).join('\n'),resolveDir:process.cwd(),loader:'js'},bundle:true,write:false,format:'iife',platform:'browser',
  target:'chrome110',minify:true,legalComments:'inline',define:{RELEASES:JSON.stringify(tags),UPGRADE_HASHES:JSON.stringify(upgrades),PROFILE_FIELDS:JSON.stringify(fields),VERSION:JSON.stringify(version)}});
const notices=['../LICENSE','../tools/WIFI-LICENSE.txt','node_modules/esptool-js/LICENSE',
'node_modules/esp-flasher-stub/LICENSE-APACHE','node_modules/esp-flasher-stub/LICENSE-MIT',
'node_modules/pako/LICENSE','node_modules/atob-lite/LICENSE.md'];
const licenses=notices.map(f=>f+'\n'+readFileSync(f,'utf8')).join('\n\n').replaceAll('&','&amp;').replaceAll('<','&lt;');
const values={
  LOGO:readFileSync('mark.svg').toString('base64'), BOARD:readFileSync('board.svg').toString('base64'),
  CSS:readFileSync('studio.css','utf8'), GUIDE:readFileSync('guide.html','utf8'), BINARY:binary,
  JS:js.outputFiles[0].text.replaceAll(/<\/script/gi,'<\\/script'), LICENSES:licenses
};
mkdirSync('out',{recursive:true});
writeFileSync('out/releases.json',JSON.stringify(tags,null,2)+'\n');
for (const file of site?['index.html']:['Install-Pip.html','index.html']) {
  if(file==='index.html')values.BINARY='';
  writeFileSync('out/'+file,readFileSync('index.html','utf8').replace(/__(LOGO|BOARD|CSS|GUIDE|BINARY|JS|LICENSES)__/g,(_,key)=>values[key]));
}
