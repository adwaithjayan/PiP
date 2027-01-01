// The settings port and the ROM flashing port must never be open together.
const fields=PROFILE_FIELDS;
const defaults=Array.from({length:18},(_,i)=>i+1).concat([1,100,0,0,0,0,0,0,0,0]);
const initial={name:'PiP',...Object.fromEntries(Object.entries(fields).map(([k,v])=>[k,v[0]]))};
const pinNames=['Action','Mic WS','Mic SCK (fixed)','Mic SD','Amp DIN','Amp BCLK','Amp LRC','I²C SDA','I²C SCL','Volume +','Volume −','Touch A','Case LED','SD SCK','SD MOSI','SD MISO','SD CS','Touch B'];
const options=['pixels','brightness','extra','sd','second','zone','weather','lat','lon','startpage'];
const bounds=[[1,8],[5,100],[0,1],[0,1],[0,1],[-720,840],[0,1],[-9000,9000],[-18000,18000],[0,2]];
const cardStates=['Idle','Playing','Card error','Check audio file','Checking','Card ready','Folders ready','Folder error','No tracks','Pet sound'];
let device=null,port=null,reader,writer,reading,exchange,pollTimer,sequence=0,opening=false,closing=false,dirty=false,saving=false;
let legacy=false,rxAllowed=false;
function allowRX(enabled){
  rxAllowed=enabled;
  const s=pinSelects[17];
  const opt=s.querySelector('option[value="44"]');
  if(enabled&&!opt)s.add(new Option('RX · GPIO 44',44));
  if(!enabled&&opt)opt.remove();
}
function note(msg,fail=false){
  $('usbstatus').hidden=!msg;
  $('usbstatus').textContent=msg;
  $('usbstatus').className=fail?'error':'';
}
function changed(){
  dirty=true;
  $('saved').textContent='Unsaved changes';
  $('confirm').checked=false;
  $('save').disabled=true;
}
function drawMap(){
  $('wiring').replaceChildren();
  for(const [i,select] of pinSelects.entries()){
    const row=document.createElement('div');
    row.className='wire';
    row.style.setProperty('--wire',['#1b8067','#cb7439','#4273a2','#8875b1'][i%4]);
    row.innerHTML='<span></span><i></i><span></span>';
    row.firstChild.textContent=select.value==='44'?'RX · 44':'GPIO '+select.value;
    row.lastChild.textContent=pinNames[i];
    $('wiring').append(row);
  }
}
const pinSelects=pinNames.map((name,i)=>{
  const label=document.createElement('label'),select=document.createElement('select');
  label.textContent=name;
  select.id='pin'+i;
  for(let p=1;p<=18;p++)if((i===2)===(p===3))select.add(new Option('GPIO '+p,p));
  select.disabled=i===2;
  label.append(select);$('pinlist').append(label);
  select.onchange=()=>{
    const other=pinSelects.find(el=>el!==select&&el.value===select.value);
    if(other){
      // RX belongs exclusively to Touch B. Keep the 1–18 map unique when
      // swapping back from RX with a pin already in use.
      const unused=defaults.slice(0,18).find(v=>!pinSelects.some(el=>Number(el.dataset.value)===v));
      other.value=select.dataset.value==='44'?String(unused):select.dataset.value;
      other.dataset.value=other.value;
      note('Swapped '+name+' and '+pinNames[pinSelects.indexOf(other)]+'. Check both wires.');
    }
    select.dataset.value=select.value;
    changed();drawMap();
  };
  return select;
});
for(const [key,[,low,high]] of Object.entries(fields)){
  const el=$(key);
  if(el.type!=='number')continue;
  el.min=low;el.max=high;el.required=true;
  const hint=document.createElement('span');
  hint.className='limits';hint.textContent=low+' – '+high;
  el.after(hint);
}
function validate(config,profile){
  if(!Array.isArray(config)||config.length!==28||!config.every(Number.isInteger))throw Error('Expected 28 whole-number settings.');
  const pins=config.slice(0,18);
  if(pins[2]!==3||new Set(pins).size!==18||pins.some((v,i)=>!(rxAllowed&&i===17&&v===44)&&(v<1||v>18)))throw Error('Duplicate or reserved pin.');
  bounds.forEach(([low,high],i)=>{if(config[i+18]<low||config[i+18]>high)throw Error('Invalid '+options[i]);});
  if(legacy)return;
  if(!profile||typeof profile.name!=='string'||profile.name.length>16||!/^[a-z]+( [a-z]+)*$/i.test(profile.name))throw Error('Use 1–16 letters and single spaces for the pet name.');
  for(const [key,[,low,high]] of Object.entries(fields)){
    if(!Number.isInteger(profile[key])||profile[key]<low||profile[key]>high)throw Error('Invalid '+key);
  }
}
function loadLayout(config,profile=initial){
  validate(config,profile);
  pinSelects.forEach((el,i)=>el.dataset.value=el.value=String(config[i]));
  function fill(key,v){
    const el=$(key);
    if(el.type==='checkbox')el.checked=!!v;
    else el.value=String(['lat','lon'].includes(key)?v/100:v);
  }
  options.forEach((key,i)=>fill(key,config[18+i]));
  for(const key of Object.keys(initial))fill(key,profile[key]);
  drawMap();
  $('confirm').checked=false;
  $('save').disabled=true;
  dirty=false;
}
function settings(){
  for(const el of $('controls').querySelectorAll('input,select')){
    if((legacy&&el.closest('[data-v2]'))||el.validity.valid)continue;
    tab(el.closest('article').id);
    el.reportValidity();throw Error('Check the highlighted field.');
  }
  function read(key){
    const el=$(key);
    if(el.type==='checkbox')return Number(el.checked);
    return Math.round(Number(el.value)*(['lat','lon'].includes(key)?100:1));
  }
  const config=pinSelects.map(s=>Number(s.value)).concat(options.map(read));
  const profile={name:$('name').value};
  for(const key of Object.keys(fields))profile[key]=read(key);
  validate(config,profile);
  return legacy?{config}:{schema:2,config,profile};
}
function metrics(id,values){
  $(id).replaceChildren();
  for(const [label,value] of Object.entries(values)){
    const box=document.createElement('div'),b=document.createElement('b');
    b.textContent=value??'—';
    box.append(label,b);$(id).append(box);
  }
}
// The library belongs to the card. Never send a user-supplied file path over USB.
let revision=-1,pageStart=0,audioDirty=false;
const keys=['order','style','gain','custom'];
function audioValues(){
  return Object.fromEntries(keys.map(k=>[k,k==='custom'?Number($(k).checked):Number($(k).value)]));
}
function audioChanged(){
  $('gainValue').textContent=$('gain').value+'%';
  const values=audioValues();
  audioDirty=keys.some(k=>values[k]!==device?.player?.[k]);
  $('applyAudio').disabled=!audioDirty;
  $('audioResult').textContent=audioDirty?'Unsaved sound settings':'';
}
$('audioSettings').oninput=event=>{event.stopPropagation();audioChanged();};
async function control(cmd,extra={}){
  try{
    const reply=await request(cmd,extra);
    state(reply);
    note('');
    return reply;
  }catch(e){note(e.message,true);}
}
$('applyAudio').onclick=async()=>{
  const cfg=audioValues();
  const reply=await control('sound',cfg);
  if(!reply)return;
  if(keys.some(k=>reply.player?.[k]!==cfg[k]))return note('Sound settings could not be verified. Reconnect to check.',true);
  audioChanged();
  if(!audioDirty)$('audioResult').textContent='Saved to PiP. Sound settings are active.';
};
for(const [index,name] of ['Happy','Love','Wink','Surprise','Dizzy','Sleep','Wake','Timer','Curious','Purr','Bounce','Yawn'].entries()){
  const button=document.createElement('button');
  button.type='button';
  button.textContent=name;
  if(index>=8)button.dataset.personality='';
  button.onclick=()=>control('cue',{index});
  $('cues').append(button);
}
for(const btn of document.querySelectorAll('[data-player-action]')){
  btn.onclick=()=>control(btn.dataset.playerAction);
}
$('playPause').onclick=()=>control(device.live.card===1?'pause':'music');
$('backPage').onclick=()=>control('list',{start:pageStart-4});
$('morePage').onclick=()=>control('list',{start:pageStart+4});
function renderTracks(p){
  pageStart=p.start;
  $('tracks').replaceChildren();
  for(const [offset,title] of p.tracks.entries()){
    const index=pageStart+offset;
    const btn=document.createElement('button');
    btn.type='button';
    btn.dataset.index=String(index);
    for(const value of [index+1,title,'Play']){
      const span=document.createElement('span');
      span.textContent=value;
      btn.append(span);
    }
    btn.onclick=()=>control('play',{index,revision:p.revision});
    $('tracks').append(btn);
  }
  $('range').textContent=(pageStart+1)+' – '+(pageStart+p.tracks.length)+' of '+p.count;
  $('backPage').disabled=pageStart===0;
  $('morePage').disabled=pageStart+p.tracks.length>=p.count;
  $('pager').hidden=p.count<=4;
}
function playerState(data,first){
  const p=data?.player;
  for(const el of document.querySelectorAll('[data-player]'))el.hidden=!p;
  $('singleSong').hidden=!!p;
  if(!p){revision=-1;audioDirty=false;$('tracks').replaceChildren();return;}
  if(first){
    for(const k of keys)if(k==='custom')$(k).checked=!!p[k];else $(k).value=String(p[k]);
    audioChanged();
  }
  if(revision!==p.revision){
    revision=p.revision;
    pageStart=0;
    $('tracks').replaceChildren();
    $('pager').hidden=true;
  }
  if(Array.isArray(p.tracks))renderTracks(p);
  const live=data.live, playing=live.card===1;
  const allowed=live.sd&&!data.pending&&(!live.busy||playing);
  const hint=!live.sd?'Enable microSD, save and restart.':
    live.card===4?'Scanning card…':live.card===2?'Check the card and wiring.':live.card===3?'Check the audio format.':
    live.card===8||(!p.count&&[5,6].includes(live.card))?'No tracks found.':p.count?'Choose a track':'Check the card to load tracks.';
  $('playState').textContent=playing?(p.paused?'PAUSED':'NOW PLAYING'):'STOPPED';
  $('nowPlaying').textContent=playing?(p.title||'Opening track…'):hint;
  $('trackCount').textContent=p.count+(p.count===1?' track':' tracks');
  $('playPause').textContent=playing?(p.paused?'Resume':'Pause'):'Play';
  $('playPause').disabled=!playing&&!allowed;
  for(const btn of document.querySelectorAll('[data-player-action]'))btn.disabled=!playing;
  $('limited').hidden=!p.truncated;
  for(const btn of $('tracks').children){
    const active=playing&&Number(btn.dataset.index)===p.index;
    btn.setAttribute('aria-current',String(active));
    btn.lastChild.textContent=active?(p.paused?'Paused':'Playing'):'Play';
    btn.disabled=!allowed;
  }
  const hintText=!p.effects?'Enable pet sounds, save and restart.':
    live.busy?'Wait for audio or card activity to finish.':p.gain===0?'Raise expression volume under MicroSD.':'';
  $('cueHint').textContent=hintText;
  for(const btn of $('cues').children)btn.disabled=!!hintText;
}
// Alarm edits have their own USB command and never submit the wiring form.
const hhmm=m=>[Math.floor(m/60),m%60].map(v=>String(v).padStart(2,'0')).join(':');
const edits=[];
const alarmDirty=()=>edits.some(entry=>entry.dirty);
for(let slot=0;slot<3;slot++){
  const card=$('alarmTemplate').content.firstElementChild.cloneNode(true);
  const get=selector=>card.querySelector(selector);
  card.id='alarm'+slot;
  get('h2').textContent='Alarm '+(slot+1);
  get('option[value="1"]').textContent='ALARM'+(slot+1)+' file';
  const entry={card,dirty:false,selection:null,saving:false};
  const time=get('.ringTime'), enabled=get('.enabled'),source=get('.ringSource');
  const save=get('.saveAlarm'),test=get('.tryAlarm'),pick=get('.pickTrack'),result=get('.alarmResult');
  const boxes=['Mon','Tue','Wed','Thu','Fri','Sat','Sun'].map(day=>{
    const label=document.createElement('label'),box=document.createElement('input');
    box.type='checkbox';label.append(box,day);get('.days').append(label);
    return box;
  });
  function values(){
    const [h,m]=time.value.split(':').map(Number);
    return {slot,enabled:Number(enabled.checked),minute:h*60+m,
      days:boxes.reduce((bits,b,i)=>bits|(Number(b.checked)<<i),0),source:Number(source.value)};
  }
  function render(){
    const a=device?.alarms;
    if(!a)return;
    const current=device.player;
    const song=source.value==='2';
    const title=entry.selection?.title||a.slots[slot].track;
    get('.trackSelection span').textContent=song?(title||'Play a track under MicroSD to choose it.'):'';
    pick.disabled=!current||current.index<0||entry.saving;
    pick.hidden=!song&&pick.disabled;
    get('.trackSelection').hidden=pick.hidden;
    const ready=time.validity.valid&&values().days>0&&(!song||!!title);
    save.disabled=entry.saving||!entry.dirty||!ready||a.ring>=0;
    test.disabled=entry.saving||entry.dirty||a.ring>=0||device.live.busy;
    if(entry.dirty&&!entry.saving)result.textContent=ready?'Unsaved changes':!time.validity.valid?'Choose a time':!values().days?'Choose at least one day':'Select a track';
  }
  entry.refresh=first=>{
    if(first){
      const alarm=device.alarms.slots[slot];
      entry.selection=null;entry.saving=false;entry.dirty=false;
      time.value=hhmm(alarm.minute);enabled.checked=!!alarm.enabled;
      source.value=String(alarm.source);result.textContent='';
      boxes.forEach((box,i)=>box.checked=!!(alarm.days&(1<<i)));
    }
    render();
  };
  card.oninput=()=>{entry.dirty=true;render();};
  pick.onclick=()=>{
    const {title,index,revision}=device.player;
    if(index<0)return;
    entry.selection={title,index,revision};
    source.value='2';entry.dirty=true;render();
  };
  save.onclick=async()=>{
    const cfg=values(),picked=entry.selection;
    if(cfg.source===2&&picked)Object.assign(cfg,{index:picked.index,revision:picked.revision});
    entry.saving=true;
    card.querySelectorAll('input,select,button').forEach(el=>el.disabled=true);
    const reply=await control('alarmSave',cfg);
    entry.saving=false;
    card.querySelectorAll('input,select').forEach(el=>el.disabled=false);
    const back=reply?.alarms?.slots?.[slot];
    if(back&&['enabled','minute','days','source'].every(k=>cfg[k]===back[k])&&
        (cfg.source!==2||!picked||back.track===picked.title)){
      entry.refresh(true);
      result.textContent=cfg.enabled?'Saved and enabled':'Saved and disabled';
    }else{
      render();result.textContent='Could not verify. Check the connection and track.';
    }
  };
  test.onclick=()=>control('alarmTest',{slot});
  edits.push(entry);
  $('slots').append(card);
}
for(const cmd of ['dismiss','snooze','cancelSnooze'])$(cmd).onclick=()=>control(cmd);
function alarmState(data,first){
  const a=data?.alarms;
  $('timerDue').textContent=a?.timer>0?'Timer '+Math.floor(a.timer/60)+':'+String(a.timer%60).padStart(2,'0'):'Triple-tap Touch A to start a five-minute timer.';
  $('alarmNeeded').hidden=!!a;$('alarms').hidden=!a;
  $('alarmAlert').hidden=!a||(a.ring<0&&a.snoozed<0);
  if(!a){edits.forEach(e=>e.dirty=false);return;}
  const offset=(a.zone<0?'−':'+')+hhmm(Math.abs(a.zone));
  $('deviceTime').textContent=(a.minute<0?'--:--':hhmm(a.minute))+' · UTC'+offset;
  $('timeNote').textContent=a.minute<0?'Clock unset. Sync now before relying on alarms.':
    data.pending?'Restart for pending settings to apply. Check the time again after restart.':
    'Check this time before enabling alarms. After a power loss, sync again if the clock is unset.';
  $('alarmMode').textContent=data.live.sd?'PiP uses the chime if the selected song cannot play.':'SD is disabled. All alarms use the built-in chime.';
  const ringing=a.ring>=0;
  $('alarmAlert').classList.toggle('ringing',ringing);
  $('dismiss').hidden=$('snooze').hidden=!ringing;
  $('cancelSnooze').hidden=ringing;
  $('alarmStatus').textContent=ringing?(a.ring===3?'One-time alarm':'Alarm '+(a.ring+1))+' is ringing':
    a.snoozed>=0?(a.snoozed===3?'One-time alarm':'Alarm '+(a.snoozed+1))+' snoozed · '+Math.floor(a.remaining/60)+':'+String(a.remaining%60).padStart(2,'0'):'';
  edits.forEach(e=>e.refresh(first));
}
// The browser sends direct links only in the explicit USB save command.
// State polling and profile exports contain no track URLs.
let streamDirty=false,streamSaving=false,libraryKey='';
const songDirty=()=>streamDirty||streamSaving||!!$('streamName').value||!!$('streamURL').value;
const streamLabels=['STOPPED','BUFFERING','PLAYING','FINISHED','CONNECTION FAILED','CHECK LINK','CHECK AUDIO','LOW MEMORY','EMPTY SLOT'];
const streamMessages=[
  'Choose a track to start playback.','Connecting to the audio host…','',
  'Playlist finished.','Check Wi-Fi, the board clock and the server certificate.',
  'Use a direct HTTPS audio URL without redirects or login.','Use an MP3 or 16-bit PCM WAV. Check that the file plays from the direct link.',
  'Stop playback and restart PiP.','Save a track to that slot first.'
];
function streamPrefs(){
  return {order:Number($('streamOrder').value)};
}
function streamChange(){
  const s=device?.stream,cfg=streamPrefs();
  streamDirty=!!s&&(cfg.order!==s.order);
  $('applyStream').disabled=!streamDirty;
  $('streamResult').textContent=streamDirty?'Unsaved changes':'';
}
$('streamOrder').onchange=streamChange;
$('applyStream').onclick=async()=>{
  const cfg=streamPrefs();
  const reply=await control('streamOptions',cfg);
  if(!reply)return;
  streamChange();
  if(!streamDirty)$('streamResult').textContent='Playback settings saved.';
};
function streamList(s){
  const selected=$('streamSlot').value;
  $('streamSlot').replaceChildren();
  $('streamTracks').replaceChildren();
  for(const [slot,title] of s.titles.entries()){
    $('streamSlot').add(new Option((slot+1)+' · '+(title||'Empty'),slot));
    if(!title)continue;
    const row=document.createElement('div');
    row.className='streamRow';row.dataset.slot=String(slot);
    const position=document.createElement('small'),label=document.createElement('b');
    position.textContent=String(slot+1).padStart(2,'0');
    label.textContent=title;
    const play=document.createElement('button'),remove=document.createElement('button');
    play.textContent='Play';remove.textContent='Remove';
    play.setAttribute('aria-label','Play '+title);
    remove.setAttribute('aria-label','Remove '+title);
    play.onclick=()=>control('streamPlay',{slot});
    remove.onclick=async()=>{
      if(!confirm('Remove “'+title+'” from PiP? The original file stays on your server.'))return;
      const reply=await control('streamErase',{slot});
      if(reply&&!reply.stream.titles[slot]){
        $('streamSlot').value=String(slot);
        $('songResult').textContent='Removed from PiP.';
      }
    };
    row.append(position,label,play,remove);
    $('streamTracks').append(row);
  }
  const first=s.titles.indexOf('');
  $('streamSlot').value=selected||String(first<0?0:first);
}
function streamState(data,first){
  const s=data?.stream;
  playlistPanel.refresh(data,first);
  $('streamNeeded').hidden=!!s;$('streamControls').hidden=!s;
  if(!s){
    $('songEditor').reset();$('streamTracks').replaceChildren();$('streamSlot').replaceChildren();
    libraryKey='';streamDirty=streamSaving=false;
    $('songResult').textContent=$('streamResult').textContent='';return;
  }
  const key=JSON.stringify(s.titles);
  if(libraryKey!==key){libraryKey=key;streamList(s);}
  if(first){
    $('streamOrder').value=String(s.order);
    streamChange();
  }
  const active=s.state===1||s.state===2, count=s.titles.filter(Boolean).length;
  const available=data.streaming!==false&&!data.local&&data.ready&&data.clockValid!==false&&!data.pending&&(!data.live.busy||active);
  $('songCount').textContent=count+' of '+s.titles.length+' slots';
  $('streamState').textContent=s.paused?'PAUSED':streamLabels[s.state]||'STOPPED';
  $('streamTitle').textContent=active?s.titles[s.index]||'Opening track…':count?'Your music':'Add your first track';
  $('elapsed').textContent=active?Math.floor(s.seconds/60)+':'+String(s.seconds%60).padStart(2,'0'):'';
  $('streamHelp').textContent=data.streaming===false?'Enable Wi-Fi playback above to start a track.':data.local?'Enable Wi-Fi in Overview to stream. You can save tracks while offline.':
    data.clockValid===false?'Sync time in Alarms or wait for the network clock.':!available?'Wait for PiP to be online and idle.':streamMessages[s.state]||'';
  $('streamPlayPause').textContent=active?(s.paused?'Resume':'Pause'):'Play';
  $('streamPlayPause').disabled=!active&&(!available||!count);
  for(const id of ['streamStop','streamPrev','streamNext'])$(id).disabled=!active;
  for(const row of $('streamTracks').children){
    const here=active&&Number(row.dataset.slot)===s.index;
    row.setAttribute('aria-current',String(here));
    row.children[2].disabled=!available||here;
    row.children[2].textContent=here?(s.paused?'Paused':'Playing'):'Play';
    row.children[3].disabled=active||streamSaving||playlistPanel.busy;
  }
  $('storeTrack').disabled=active||streamSaving||playlistPanel.busy;
}
$('streamPlayPause').onclick=()=>[1,2].includes(device.stream.state)?control('streamPause'):control('streamPlay',{slot:6});
for(const cmd of ['streamPrev','streamNext','streamStop'])$(cmd).onclick=()=>control(cmd);
$('songEditor').onsubmit=async e=>{
  e.preventDefault();
  if(!device?.stream||streamSaving||playlistPanel.busy)return;
  const title=$('streamName').value.trim(),url=$('streamURL').value.trim();
  const slot=Number($('streamSlot').value),old=device.stream.titles[slot];
  const message=$('songResult');
  const issue=trackProblem(title,url);
  if(issue){message.textContent=issue;return;}
  if(old&&!confirm('Replace “'+old+'” in slot '+(slot+1)+'?'))return;
  streamSaving=true;message.textContent='Saving over USB…';
  for(const el of $('songEditor').elements)el.disabled=true;
  const reply=await control('streamSave',{slot,title,url});
  streamSaving=false;
  for(const el of $('songEditor').elements)el.disabled=false;
  if(reply?.stream?.titles[slot]!==title){
    message.textContent='Could not verify. Check the link and device status.';return;
  }
  $('streamURL').value=$('streamName').value='';
  const next=reply.stream.titles.indexOf('');
  if(next>=0)$('streamSlot').value=String(next);
  message.textContent='Saved in slot '+(slot+1)+'.';
};
const hex=value=>Array.from(new TextEncoder().encode(value),n=>n.toString(16).padStart(2,'0')).join('');
$('networkSave').onclick=async()=>{
 const ssidHex=hex($('networkName').value),passHex=hex($('networkKey').value);
 const result=$('networkResult');
 if(!ssidHex||ssidHex.length>64||passHex.length>126||(passHex.length&&passHex.length<16)){
   result.textContent='Use a 1–32 byte name and an 8–63 byte password, or leave it empty for an open network.';return;
 }
 if(!passHex&&!confirm('Save an open network without a password?'))return;
 $('networkSave').disabled=true;
 try{
   const r=await control('wifi',{ssidHex,passHex});
   result.textContent=r?'Saved. Press RESET with Action released to try this network.':'Could not save. Check the USB connection.';
 }finally{$('networkKey').value='';$('networkSave').disabled=false;}
};
for(const id of ['onboardLight','streamAllowed']){
 $(id).oninput=e=>e.stopPropagation();
 $(id).onchange=async()=>{
  const change=Number($(id).checked);
  $(id).disabled=true;
  const cfg={onboard:Number(device.onboard),streaming:Number(device.streaming)};
  cfg[id==='onboardLight'?'onboard':'streaming']=change;
  const reply=await control('switches',cfg);
  $(id).disabled=false;
  if(device)state(reply||device);
 };
}
$('stripPicker').oninput=e=>e.stopPropagation();
for(const b of document.querySelectorAll('[data-tint]')){
 b.onclick=()=>control('strip',{color:b.dataset.tint==='custom'?$('stripPicker').value:b.dataset.tint});
}
function stripLights(data){
  for(const el of document.querySelectorAll('[data-b3]'))el.hidden=!data;
  if(!data)return;
  const live=data.live||{};
  for(const b of document.querySelectorAll('[data-tint]'))b.disabled=!live.external;
  $('stripStatus').textContent=!live.external?'Enable the external strip below, save and restart first.':
    live.strip===0x1000000?'Following status':live.strip===0x1000001?'Rainbow':live.strip===0x1000002?'Pulse':
    !live.strip?'Off':'Colour #'+live.strip.toString(16).padStart(6,'0').toUpperCase();
}
const commandNames=['Show clock','Pet mode','Show weather','Start five-minute timer'];
const suggestions=['Show the clock','Pet mode','Weather today','Five minute timer'];
const commandRows=commandNames.map((name,slot)=>{
  const row=document.createElement('div');
  row.className='releaseRow';
  row.innerHTML='<b></b><div><h3></h3><p></p></div><div class="actions"><button type="button">Teach</button><button type="button">Forget</button></div>';
  row.querySelector('h3').textContent=name;
  row.querySelector('p').textContent='Try “'+suggestions[slot]+'”';
  const [teach,forget]=row.querySelectorAll('button');
  teach.setAttribute('aria-label','Teach '+name);
  forget.setAttribute('aria-label','Forget '+name);
  teach.onclick=()=>control('voiceTeach',{slot});
  forget.onclick=()=>{
    if(confirm('Remove the stored pattern for '+name+'?'))control('voiceForget',{slot});
  };
  $('commandRows').append(row);
  return {tag:row.querySelector('b'),teach,forget};
});
$('cancelTeach').onclick=()=>control('voiceCancel');
function commandState(data){
  const v=data?.voice;
  $('localCommands').hidden=data?!v:selected.tag==='v2.0.0-alpha.1';
  $('micGain').parentElement.hidden=$('localCommands').hidden;
  for(const [index,{tag,teach,forget}] of commandRows.entries()){
    const trained=Boolean(v?.mask & (1<<index));
    tag.textContent=trained?'Saved':'Empty';
    teach.disabled=!v||data.gestures?.slot>=0||data.rhythms?.slot>=0||data.pending||data.hotspot||data.live?.busy||v.busy||v.slot>=0;
    forget.disabled=!trained||v.busy||v.slot>=0;
  }
  $('cancelTeach').hidden=!v||(!v.busy&&v.slot<0);
  $('commandState').textContent=!v?'Connect Alpha 2 or later by USB to teach PiP.':
    (v.slot>=0?commandNames[v.slot]+' · '+v.takes+'/3 accepted · ':'')+v.status;
}
function trainer({key,prefix,section,cancel,pause,names,suggestions,touch}){
  const rows=names.map((name,slot)=>{
    const row=document.createElement('div');
    row.className='releaseRow';
    row.innerHTML='<b></b><div><h3></h3><p></p></div><div class="actions"><button type="button">Teach</button><button type="button">Forget</button></div>';
    row.querySelector('h3').textContent=name;
    const [teach,forget]=row.querySelectorAll('button');
    teach.setAttribute('aria-label','Teach '+name);
    forget.setAttribute('aria-label','Forget '+name);
    teach.onclick=()=>control(prefix+'Teach',{slot});
    forget.onclick=()=>{
      if(confirm('Forget the '+(touch?'rhythm':'movement')+' for '+name+'?'))control(prefix+'Forget',{slot});
    };
    $(prefix+'Rows').append(row);
    return {row,tag:row.querySelector('b'),tip:row.querySelector('p'),teach,forget};
  });
  $(cancel).onclick=()=>control(prefix+'Cancel');
  $(pause).onclick=()=>control(prefix+(device[key].paused?'Resume':'Pause'));
  const hints={
    'HOLD STILL':'Hold still at the starting angle.',
    'TILT NOW':'Tilt gently about 30° and come back in one second.',
    'RETURN TO START':'Return to the starting angle and hold still.',
    'TOUCH TWICE':'Touch twice. Release fully for about 0.2 seconds in between.',
    'KEEP THE BEAT':'Finish both touches, then leave a second of quiet.',
    'GOOD':'Example accepted. Wait for the next prompt.',
    'MOVE GENTLY':'Slower this time. Avoid shaking.',
    'TOO SIMILAR':touch?'Try a different rhythm or pad sequence.':'That matches another reaction. Try a different direction.',
    'REPEAT FIRST MOVE':touch?'Match the timing and pad order of your first example.':'Repeat your first example in the same direction.',
    'TRY AGAIN':touch?'Make two separate touches, each under a second.':'Wait for the prompt and try a smooth tilt.',
    'SAVED':touch?'Repeat your rhythm when PiP is idle.':'Try your new gesture when PiP is idle.',
    'STORAGE ERROR':'Could not save. Your previous model is still active.',
    'TIMED OUT':'Choose Teach to start again.',
    'INTERRUPTED':'Training stopped. Finish other activities and try again.',
    'CANCELLED':'Your previous gestures are unchanged.',
    'NO MATCH':touch?'Check your timing, pad order and tilt.':'Try the movement again from the same starting position.'
  };
  const noun=touch?'Rhythms':'Gestures';
  const progress=$(prefix+'Progress');
  return data=>{
    const g=data?.[key];
    $(section).hidden=data?!g:![currentTag,'v2.0.0-alpha.4'].includes(selected.tag)&&(touch||selected.tag!=='v2.0.0-alpha.3');
    const learning=g?.slot>=0;
    const reason=!g?'Connect PiP by USB':!touch&&!data.live?.imu?'MPU6050 not detected':
      !data.live?.oled?'OLED not detected':data.pending?'Restart PiP to apply settings':
      data.hotspot?'Exit phone setup first':data.voice?.slot>=0?'Finish voice training first':
      data[touch?'gestures':'rhythms']?.slot>=0?'Finish the other lesson first':
      data.live.busy||data.voice?.busy?'Wait for audio to stop':'';
    $(prefix+'State').textContent=reason || (learning?names[g.slot]+' · '+g.takes+'/3 accepted':
      g.paused?noun+' paused':g.status==='MATCHED'?'Recognized '+names[g.match]:
      g.status==='STORAGE ERROR'?'Save failed':g.mask?noun+' active':'Ready to learn');
    $(prefix+'Tip').textContent=!g?(touch?'Use Alpha 4 or later with a TTP223 and OLED.':'Use Alpha 3 or later with an MPU6050 and OLED.'):
      reason?'Check Diagnostics and finish setup before training.':
      hints[g.status]||(g.paused?'Resume without retraining.':'Choose Teach and follow the prompts on PiP.');
    progress.hidden=!learning;
    progress.setAttribute('aria-valuenow',String(g?.takes||0));
    Array.from(progress.children).forEach((bar,i)=>bar.classList.toggle('accepted',i<g?.takes));
    for(const [slot,{row,tag,tip,teach,forget}] of rows.entries()){
      const saved=Boolean(g?.mask & (1<<slot)), active=g?.slot===slot;
      row.classList.toggle('learning',active);
      tag.textContent=active?'Learning':saved?'Saved':'Empty';
      tip.textContent=saved&&!active?'Trained on this PiP':suggestions[slot];
      teach.disabled=!!reason||learning||!!g?.paused;
      forget.disabled=!saved||learning;
    }
    $(cancel).hidden=!learning;
    $(pause).hidden=!g?.mask||learning;
    $(pause).textContent=(g?.paused?'Resume ':'Pause ')+noun.toLowerCase();
  };
}
const motionState=trainer({key:'gestures',prefix:'motion',section:'gestureTraining',cancel:'cancelGesture',pause:'pauseGestures',
  names:['Peekaboo','Dance','Kiss'],suggestions:['Tilt left and return','Tilt right and return','Nod forward and return']});
const rhythmState=trainer({key:'rhythms',prefix:'rhythm',section:'rhythmTraining',cancel:'cancelRhythm',pause:'pauseRhythms',touch:true,
  names:['Giggle','Nuzzle','Drowse'],suggestions:['Quick tap, then stroke','Stroke, then quick tap','Two longer strokes']});
$('autoTouch').onclick=()=>control('autoTouch',{enabled:Number(!device.autoTouch)});
$('lifeSwitch').onclick=()=>control('personality',{enabled:Number(!device.personality.enabled)});
$('allowSoundPlay').onclick=()=>control('allowSoundPlay',{enabled:Number(!device.personality.soundPlay)});
$('lifeReset').onclick=()=>{
  if(confirm('Reset energy, affection and recent favorites? Taught gestures and commands will stay saved.'))control('resetPersonality');
};
function personalityState(data){
  const life=data?.personality;
  for(const el of document.querySelectorAll('[data-personality]'))el.hidden=data?!life:selected.tag!==currentTag;
  $('lifeMood').textContent=life?life.mood:'Connect PiP by USB';
  $('lifeSummary').textContent=life?life.routine+' · Favorite activity · '+life.favorite:'See how your pet feels and what it likes to play.';
  for(const key of ['bond','energy']){
    $(key).value=life?.[key]||0;
    $(key+'Value').textContent=life?life[key]+'%':'—';
  }
  function setting(id,title,on){
    $(id).disabled=!life;
    $(id).setAttribute('aria-pressed',String(!!on));
    $(id).textContent=title+(life?(on?' · On':' · Off'):'');
  }
  setting('lifeSwitch','Personality',life?.enabled);
  setting('allowSoundPlay','Allow sound play',life?.soundPlay);
  $('lifeReset').disabled=!life;
  $('soundActivity').textContent=!life?'':life.listening?'Mic active on PiP':
    !life.soundPlay?'Disabled':!life.enabled?'Turn on Personality to play':'Triple-press Action to play';
}
function state(data){
  const first=!device;
  device=data;
  commandState(data);
  personalityState(data);
  motionState(data);
  rhythmState(data);
  const auto=$('autoTouch');
  auto.disabled=typeof data?.autoTouch!=='boolean';
  auto.setAttribute('aria-pressed',String(!!data?.autoTouch));
  auto.textContent='Automatic reactions'+(auto.disabled?'':data.autoTouch?' · On':' · Off');
  stripLights(data);
  const b2=typeof data?.onboard==='boolean';
  for(const el of document.querySelectorAll('[data-b2]'))el.hidden=!b2;
  if(!data){$('networkKey').value=$('networkName').value=$('networkResult').textContent='';allowRX(false);}
  if(b2){$('onboardLight').checked=data.onboard;$('streamAllowed').checked=data.streaming;}

  playerState(data,first);
  alarmState(data,first);
  streamState(data,first);
  const live=data?.live||{};
  const memory=v=>Number.isInteger(v)?Math.round(v/1024)+' KiB':null;
  const space=v=>v>=0?v+' MiB':null;
  const mode=data?.hotspot?'Phone setup':data?.local?'Wi-Fi off':data?.ready?'Wi-Fi connected':'Connecting to Wi-Fi';
  $('deviceInfo').textContent=data?'PiP '+data.version+' · '+mode:'Awaiting a USB connection';
  metrics('metrics',{'Wi-Fi':live.rssi!=null?live.rssi+' dBm':data?.hotspot?'Setup hotspot':data?.local?'Offline':null,'Internal RAM free':memory(live.heap),'PSRAM free':memory(live.psram),'Volume':live.volume!=null?live.volume+'%':null,'RGB mode':['Mood','Status','Off'][live.light]});
  metrics('inputs',{'OLED':live.oled?'0x'+live.oled.toString(16).toUpperCase():data?.live?'No response':null,'MPU6050':data?.live?(live.imu?'Detected':'No response'):null,'Touch since last poll':['Idle','Pad A','Pad B','Both pads'][live.touch]});
  metrics('cardInfo',{'Card':data?.live?(live.sd?cardStates[live.card]:'Disabled'):null,'Capacity':space(live.total),'Free space':space(live.free)});
  $('motionLevel').value=live.delta||0;
  $('motionValue').textContent=live.imu?String(live.delta):'—';
  for(const b of document.querySelectorAll('[data-cmd]')){
    const cmd=b.dataset.cmd;
    b.type='button';
    const card=['music','check','prepare'].includes(cmd);
    const test=['display','led','speaker','check','prepare'].includes(cmd);
    const stop=cmd==='music'&&live.card===1;
    b.disabled=!data||saving||(legacy&&test)||
      (cmd==='online'&&(!data.local||data.hotspot||data.pending||live.busy||dirty))||
      (cmd==='setup'&&(data.hotspot||live.busy||dirty||data.pending))||
      (cmd==='pet'&&(data.local||data.pending||dirty||songDirty()||alarmDirty()||audioDirty))||
      (cmd==='speaker'&&live.busy)||
      (card&&(!(legacy?data.config[21]:live.sd)||(!stop&&(live.busy||data.pending))));
  }
}
function connected(){
  const on=!!device;
  lockPicker(on||opening||busy||!!loader);
  $('configConnect').hidden=on;
  $('configDisconnect').hidden=!on;
  $('configDisconnect').disabled=saving;
  $('connect').disabled=$('localFile').disabled=on||opening||busy||!!loader||!available;
  $('configConnect').disabled=opening||!!loader||busy||!available;
  $('connection').textContent=on?'USB connected':opening?'Connecting…':'Disconnected';
  $('connection').className=on?'online':'';
  $('controls').disabled=!on||saving;
  $('savebar').hidden=!on;
  $('factory').disabled=saving;
  $('confirm').disabled=saving;
  $('export').disabled=$('import').disabled=!on||saving;
  document.querySelectorAll('[data-v2]').forEach(el=>el.hidden=legacy);
  $('songInfo').textContent=legacy?'Use a 24 kHz, 16-bit mono or stereo PCM file named /LUMI.WAV.':'Copy a 24 kHz, 16-bit mono or stereo PCM WAV to /PIP/MUSIC/START.WAV. PiP also accepts the original /LUMI.WAV.';
}
function finish(error,data){
  const pending=exchange;
  if(!pending)return;
  clearTimeout(pending.timer);exchange=null;
  if(error)pending.reject(error);else pending.resolve(data);
}
async function listen(){
  const decoder=new TextDecoder();
  let pending='';
  try{
    while(!closing){
      const {value,done}=await reader.read();
      if(done)break;
      pending+=decoder.decode(value,{stream:true});
      const lines=pending.split('\n');pending=lines.pop().slice(-5120);
      for(const line of lines){
        if(!exchange)continue;
        const marker=exchange.old?'@LUMI ':'@PIP ';
        const at=line.indexOf(marker);
        if(at<0)continue;
        let d;
        try{d=JSON.parse(line.slice(at+marker.length));}catch{continue;}
        if(!d||d.device!==(exchange.old?'lumi-s3-zero':'pip-s3-zero'))continue;
        if(!exchange.old&&(d.id!==exchange.id||d.schema!==2))continue;
        if(!['ok','saved'].includes(d.result))finish(Error(String(d.result)));
        else finish(null,d);
      }
    }
  }catch{}finally{
    reader.releaseLock();
    if(!closing){
      finish(Error('USB disconnected.'));
      setTimeout(()=>{if(port&&!closing)shutdown('Board disconnected. Reconnect after it restarts.',true);},0);
    }
  }
}
function send(cmd,extra={},old=legacy,delay=3500){
  return new Promise((resolve,reject)=>{
    if(exchange||closing||!writer)return reject(Error('Wait for the current request.'));
    const id=++sequence;
    const timer=setTimeout(()=>finish(Error('No response. Reset normally and connect a PiP running v2.0.0-alpha.5.')),delay);
    exchange={id,old,resolve,reject,timer};
    const line='\n'+(old?'@LUMI ':'@PIP ')+JSON.stringify({cmd,id,...extra})+'\n';
    writer.write(new TextEncoder().encode(line)).catch(e=>{if(exchange?.id===id)finish(e);});
  });
}
let polling=null;
async function request(cmd,extra){
  if(polling)await polling;
  return send(cmd,extra);
}
async function shutdown(msg,fail=false){
  if(closing)return;
  closing=true;clearInterval(pollTimer);finish(Error('USB disconnected.'));
  try{await reader?.cancel();await reading;}catch{}
  try{writer?.releaseLock();}catch{}
  try{await port?.close();}catch{}
  port=writer=reader=reading=polling=null;
  opening=closing=legacy=saving=false;
  state(null);connected();loadLayout(defaults);
  tab(sectionId);
  note(msg,fail);
}
$('configConnect').onclick=async()=>{
  if(opening||port||busy||loader)return;
  opening=true;connected();note('');
  try{
    const p=site?await site.requestDevice():await navigator.serial.requestPort();
    await p.open({baudRate:115200,bufferSize:8192});
    port=p;
    reader=p.readable.getReader();writer=p.writable.getWriter();reading=listen();
    note('Reading settings from PiP…');
    const data=await send('read',{},false,3500);
    if(site && await routeDevice(data,p))return;
    if(!data.version?.startsWith('2.')||data.schema!==2)throw Error('Open the v1 Studio for this device. This installer edits PiP 2.0 only.');
    allowRX(typeof data.onboard==='boolean');
    validate(data.config,data.profile);
    loadLayout(data.config,data.profile);
    opening=false;state(data);connected();
    $('saved').textContent=data.pending?'Restart required':'Current settings';
    if(['installPage','start','help'].includes(sectionId))tab('dashboard');else tab(sectionId);
    note(data.pending?'Saved changes apply after a power cycle.': '');
    pollTimer=setInterval(()=>{
      if(!device||exchange||closing||saving||polling)return;
      const needTracks=device.player?.count&&!$('tracks').children.length;
      polling=(needTracks?send('list',{start:0}):send('read')).then(state).catch(e=>{
        if(!closing)shutdown(e.message,true);
      }).finally(()=>{polling=null;});
    },800);
  }catch(e){
    await shutdown(e.name==='NotFoundError'?'No port selected.':e.message,e.name!=='NotFoundError');
  }
};
$('configDisconnect').onclick=()=>{
  if(!saving&&(!(dirty||songDirty()||alarmDirty()||audioDirty)||confirm('Discard unsaved edits and disconnect?')))shutdown('USB disconnected.');
};
$('form').onsubmit=async e=>{
  e.preventDefault();
  if(!device||saving||!$('confirm').checked)return;
  try{
    const payload=settings();
    saving=true;connected();$('save').disabled=true;
    const reply=await request('save',payload);
    if(reply.result!=='saved')throw Error('Save was not confirmed.');
    if(!legacy&&(JSON.stringify(reply.config)!==JSON.stringify(payload.config)||
        Object.keys(payload.profile).some(key=>reply.profile?.[key]!==payload.profile[key])))throw Error('Readback differs. Reconnect and check the saved settings.');
    dirty=false;state(reply);
    $('saved').textContent='Saved · restart required';
    note('Saved. Disconnect power, match the wiring to the new layout and restart PiP.');
  }catch(e){note(e.message,true);}
  finally{saving=false;$('confirm').checked=false;$('save').disabled=true;connected();state(device);}
};
$('controls').addEventListener('input',changed);
$('confirm').onchange=()=>{$('save').disabled=!$('confirm').checked;};
$('factory').onclick=()=>{loadLayout(defaults);changed();note('Defaults loaded. Review all settings before saving.');};
$('pinReset').onclick=()=>{pinSelects.forEach((s,i)=>s.dataset.value=s.value=String(i+1));drawMap();changed();};
$('localzone').onclick=()=>{$('zone').value=-new Date().getTimezoneOffset();changed();};
$('export').onclick=()=>{
  try{
    const payload={board:'pip-s3-zero',...settings()};
    const link=document.createElement('a');
    link.href=URL.createObjectURL(new Blob([JSON.stringify(payload,null,2)],{type:'application/json'}));
    link.download='PiP-settings.json';link.click();setTimeout(()=>URL.revokeObjectURL(link.href),30000);
  }catch(e){note(e.message,true);}
};
$('import').onclick=()=>$('load').click();
$('load').onchange=async()=>{
  try{
    const file=$('load').files[0];
    if(!file)return;
    if(file.size>8192)throw Error('Choose a PiP settings JSON file.');
    const payload=JSON.parse(await file.text());
    if(!device||payload.board!=='pip-s3-zero'||(payload.schema??1)!==(legacy?1:2))throw Error('Wrong board or settings version.');
    validate(payload.config,payload.profile);
    loadLayout(payload.config,legacy?initial:payload.profile);
    changed();tab('hardware');note('Settings imported. Check the new wiring map and confirm before saving.');
  }catch(e){note(e.message,true);}
  finally{$('load').value='';}
};
for(const btn of document.querySelectorAll('[data-cmd]')){
  btn.onclick=async()=>{
    const cmd=btn.dataset.cmd;
    const warning={setup:'Restart with a private PiP hotspot for five minutes?',prepare:'Create missing folders on the inserted card?',pet:'Restart and keep Wi-Fi disabled?',online:'Restart and connect to the saved network?'}[cmd];
    if(warning&&!confirm(warning))return;
    try{
      const reply=await request(cmd,cmd==='sync'?{utc:Math.floor(Date.now()/1000)}:{});
      state(reply);
      note(({online:'Connecting to saved Wi-Fi…',setup:'Join the PiP network shown on the OLED.',sync:'Clock synced.',music:'Check the card status and OLED.',pet:'Restarting offline.',display:'Check the OLED for stripes.',led:'Check for red, green and blue.',speaker:'Listen for the speaker test.',prepare:'Check the card status for confirmation.',check:'Reading card information…'})[cmd]||'Display command sent.');
    }catch(e){note(e.message,true);}
  };
}
window.addEventListener('beforeunload',e=>{if(dirty||songDirty()||playlistPanel.unsaved||alarmDirty()||audioDirty||saving){e.preventDefault();e.returnValue=true;}});
setupNavigation();loadLayout(defaults);state(null);connected();tab(new URLSearchParams(location.search).get('view')==='music'?'musicPage':'installPage');
