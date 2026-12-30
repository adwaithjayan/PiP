// The online Studio has two editors but only one active USB session. Switching
// families replaces the entire editor to keep controls and defaults isolated.
const catalog=RELEASES;
const pet=catalog.find(r=>r.tag==='v'+VERSION);
const classic=catalog.find(r=>r.tag==='v1.5.0');
const legacyHashes=new Set([...OLD_HASHES,...catalog.filter(r=>!r.tag.startsWith('v2.')).map(r=>r.sha256)]);
const templates=[document.getElementById('classicPage'),document.getElementById('petPageTemplate')];
const requested=new URLSearchParams(location.search).get('version');
const aliases={'v1.1':'v1.0.0','v1.5':classic.tag,'v2':pet.tag,'v2.0':pet.tag};
const match=catalog.find(r=>r.tag===(aliases[requested]||requested)||r.label===requested);
let listeners;
function remember(release){
  const url=new URL(location.href);
  url.searchParams.set('version',release.tag);
  url.searchParams.delete('view');
  history.replaceState(null,'',url);
}
function mount(selection,file=null,serial=null,initial=false){
  listeners?.abort();
  listeners=new AbortController();
  const current=selection.tag.startsWith('v2.');
  document.body.classList.remove('open');
  document.body.replaceChildren(templates[Number(current)].content.cloneNode(true));
  if(!initial)remember(selection);
  const studioHost={
    catalog,selection,file,mount,remember,legacyHashes,pet,classic,
    listen:(target,type,cb)=>target.addEventListener(type,cb,{signal:listeners.signal}),
    async requestDevice(){
      if(!serial)return navigator.serial.requestPort();
      const picked=serial;
      serial=null;
      return picked;
    }
  };
  if(current)startPet(studioHost);
  else startClassic(studioHost);
  if(serial)document.getElementById('configConnect').click();
}
mount(match||(requested?classic:pet),null,null,true);
if(requested&&(!match||requested==='v1.0'||requested==='v1.1')){
  const notice=document.getElementById('releaseNotice');
  notice.hidden=false;
  notice.textContent=match?'The RGB build is now v1.0. For the original pet without lighting, choose v0.5.':
    'This version is no longer listed. Studio selected v1.5.0 Stable. Check the version before flashing.';
}
