import {execFileSync} from 'node:child_process';
import {readFileSync} from 'node:fs';

// Read just the archived editor. No legacy firmware, compiler or AI service
// is needed to publish the website. The offline installer stays v2-only.
const stable='4b2488e83842d76a4ec8b79aeca61f59fa85cc02';
const archived=name=>execFileSync('git',['show',stable+':flasher/'+name],{encoding:'utf8'});
const current=name=>readFileSync(name,'utf8');
const json=name=>JSON.parse(current(name));

function replaceOnce(text,marker,replacement){
  if(text.split(marker).length!==2)throw Error('Missing or ambiguous Studio hook: '+marker);
  return text.replace(marker,()=>replacement);
}

export function onlineStudio(){
  const tags=json('releases.json').map(({tag,label,sha256})=>({tag,label,sha256}));
  const oldHashes=json('upgrade-sources.json').map(item=>item.sha256);
  const pet='v'+json('package.json').version;
  const supported=[pet,'v2.0.0-alpha.4','v2.0.0-alpha.3','v2.0.0-alpha.2','v2.0.0-alpha.1','v1.5.0','v1.0.0','v0.5.0'];
  if(tags.length!==supported.length||new Set(tags.map(r=>r.sha256)).size!==tags.length||
     tags.some((r,i)=>!r.label||r.tag!==supported[i])||
     [...oldHashes,...tags.map(r=>r.sha256)].some(x=>!/^[a-f0-9]{64}$/.test(x)))
    throw Error('Check the public release catalog and firmware hashes.');
  const [transport,...client]=current('client.js').split('\n');
  if(!transport.includes("from 'esptool-js'"))throw Error('Expected a Web Serial transport import');
  function editor(name,read){
    let settings=read('studio.js');
    // Adapt the frozen v1 editor to the shared picker without modifying its source branch.
    if(read===archived){
      settings=replaceOnce(settings,'const on=!!device;', 'const on=!!device;lockPicker(on||opening||busy||!!loader);');
      settings=replaceOnce(settings,'await navigator.serial.requestPort()', 'await site.requestDevice()');
      settings=replaceOnce(settings,'allowRX(typeof data.onboard', 'if(await routeDevice(data,p))return;allowRX(typeof data.onboard');
    }
    const code=[read('layout.js'),client.join('\n'),current('playlist.js'),settings].join('\n');
    // Both editors register a menu and navigation guards. Clean these up
    // when changing firmware, including any stale unsaved-change warnings.
    const scoped=code.replace(/\b(document|window)\.addEventListener\(/g,'studioHost.listen($1,');
    return 'function '+name+'(studioHost){\n'+scoped+'\n}';
  }
  const entry=[transport,editor('startPet',current),editor('startClassic',archived),current('site.js')].join('\n');
  const template=(id,read)=>{
    const body=read('index.html').split('<body>')[1].split('<script>__JS__')[0];
    if(!body.includes('__GUIDE__')||!body.includes('__BINARY__'))throw Error('Check Studio template');
    return '<template id="'+id+'">'+body.replace('__GUIDE__',()=>read('guide.html'))
      .replace('Branch notes','Release notes').replace('Test firmware','Firmware releases')
      .replace('The firmware is bundled in this file.','The website uses verified copies of GitHub release attachments.')
      .replace('__BINARY__','')+'</template>';
  };
  const html=current('index.html').split('<body>')[0]+'<body>'+
    template('petPageTemplate',current)+template('classicPage',archived)+
    '<script>__JS__</script>\n</body></html>';
  return {entry,html,tags,oldHashes};
}
