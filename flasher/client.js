import { ESPLoader, Transport } from 'esptool-js';


const bytes4MB = 4 * 1024 * 1024;
let loader, transport, image, busy = false, updateOnly = false;
const fullWarning = $('warning').textContent;
const available = Boolean(navigator.serial && globalThis.crypto?.subtle);

const repo = 'https://github.com/adwaithjayan/PiP';
const currentTag = 'v'+VERSION;
const bundled = Boolean($('firmware').textContent.trim());
// The offline kit includes just the current build. The hosted picker also
// switches to the archived editor when it targets a first-generation device.
const site=typeof studioHost==='undefined'?null:studioHost;
const releases = site?.catalog||RELEASES;
let localImage=site?.file||null;
const descriptions = {
  [currentTag]:['Alpha 5','Personality · Local play','PiP picks up favorite games, grows affectionate and gets sleepy. Try animated daily routines, four new chirps and optional sound play. Everything runs on the S3. Hardware testing in progress.'],
  'v2.0.0-alpha.4':['Alpha 4','Touch rhythms · TinyML','Teach two-touch rhythms or try automatic reactions with just one pad. Optional tilt and voice commands run on the S3. Hardware testing in progress.'],
  'v2.0.0-alpha.3':['Alpha 3','TinyML gestures · Offline voice','Teach PiP how to react to your movements with an optional MPU6050. Recognition and training run on the S3. Includes offline voice and faster touch. Hardware testing in progress.'],
  'v2.0.0-alpha.2':['Alpha 2','Offline commands · Faster touch','Teach four commands locally. Press Action to record one sample during training or to give a saved command. No cloud AI. Hardware testing in progress.'],
  'v2.0.0-alpha.1':['Alpha 1','Wi-Fi desk pet · No AI','No microphone or AI. Enable Wi-Fi for weather, time sync and personal music. Alpha 1 is for hardware testing.'],
  'v1.5.0':['Stable','Voice assistant · Final 1.x','Finished 1.5 release with XiaoZhi voice chat, wake phrases, music and alarms. Online chat sends audio to XiaoZhi.'],
  'v1.0.0':['RGB','RGB lighting','Original desk pet with onboard and external lighting, fixed pins and online voice chat.'],
  'v0.5.0':['Original','Original OLED pet','Touch and motion reactions, a timer and online voice chat. Fixed pins, no RGB lighting.']
};
const pickers = [];
let selected=site?.selection||releases[0];
const isPet=r=>r.tag.startsWith('v2.');
function changeVersion(r,file=null) {
  $('version').value=selected.tag;
  if(!r || busy || loader || port || opening || closing)return;
  if(site && isPet(r)!==isPet(selected)){
    if((dirty||songDirty()||playlistPanel.unsaved||alarmDirty()||audioDirty) &&
       !confirm('Switching firmware editors discards unsaved edits. Continue?'))return;
    site.mount(r,file);
    return;
  }
  selectVersion(r,file);
  if(site)site.remember(r);
}
// Only the read handshake has run so far. Reuse the same permitted port
// with the matching editor before enabling any device-specific writes.
async function routeDevice(data,picked){
  const version=String(data.version||'');
  const target=version.startsWith('2.')?releases.find(r=>r.tag==='v'+version)||site.pet:
    version.startsWith('1.')?site.classic:null;
  if(!target)throw Error('Unsupported PiP firmware. Check the version on your device.');
  if(isPet(target)===isPet(selected)){
    if(target.tag!==selected.tag){selectVersion(target);site.remember(target);}
    return false;
  }
  if(playlistPanel.unsaved||songDirty()||dirty||alarmDirty()||audioDirty)
    throw Error('Save your edits, then choose '+target.label+' in Firmware before connecting.');
  await shutdown('');
  site.mount(target,null,picked);
  return true;
}
function lockPicker(locked){
  $('version').disabled=locked;
  for(const b of pickers)b.disabled=locked;
}
for(const r of releases){
  const [, title, summary] = descriptions[r.tag];
  r.notes=repo+'/releases/tag/'+r.tag;
  r.download=site?repo+'/releases/download/'+r.tag+'/Pip-S3-Zero.bin':
    'data:application/octet-stream;base64,'+$('firmware').textContent.trim();
  $('version').add(new Option(r.label+'  ·  '+title, r.tag));
  const card=document.createElement('div');
  card.className='releaseRow';
  card.innerHTML='<b></b><div><h3></h3><p></p></div><div class="actions"><a data-icon="download">.bin</a><button>Choose</button></div>';
  card.querySelector('b').textContent=r.label;
  card.querySelector('h3').textContent=title;
  card.querySelector('p').textContent=summary;
  card.querySelector('a').href=r.download;
  if(bundled)card.querySelector('a').download='PiP-'+VERSION+'.bin';
  card.querySelector('a').setAttribute('aria-label','Download '+r.label+' .bin');
  const btn=card.querySelector('button');
  btn.dataset.tag=r.tag;
  btn.setAttribute('aria-label','Select '+r.label);
  btn.onclick=()=>{
    if(busy||loader)return;
    changeVersion(r);
    $('firmwareChoice').scrollIntoView({block:'center'});
    $('version').focus();
  };
  pickers.push(btn);
  $('releaseList').append(card);
}
function selectVersion(r,file=null) {
  selected=r;
  localImage=file;
  $('localFile').textContent=file?'Clear local file':'Use downloaded .bin';
  image=null;
  $('version').value=r.tag;
  $('target').textContent='PiP '+r.label;
  $('channel').textContent=descriptions[r.tag][0];
  $('channel').className='tag '+(isPet(r)?'beta':r.tag==='v1.5.0'?'':'original');
  for(const b of pickers) {
    b.setAttribute('aria-pressed',b.dataset.tag===r.tag);
    b.textContent=b.dataset.tag===r.tag?'Selected':'Choose';
  }
  $('summary').textContent=descriptions[r.tag][2];
  for(const el of document.querySelectorAll('[data-commands]'))el.hidden=r.tag==='v2.0.0-alpha.1';
  for(const el of document.querySelectorAll('[data-gestures]'))el.hidden=![currentTag,'v2.0.0-alpha.4','v2.0.0-alpha.3'].includes(r.tag);
  for(const el of document.querySelectorAll('[data-rhythms]'))el.hidden=![currentTag,'v2.0.0-alpha.4'].includes(r.tag);
  for(const el of document.querySelectorAll('[data-personality]'))el.hidden=r.tag!==currentTag;
  $('notes').href=r.notes;
  $('binLink').href=r.download;
  if(bundled)$('binLink').download='PiP-'+VERSION+'.bin';
  $('binLink').textContent='Download '+r.label+' .bin';
  $('checksum').textContent=r.sha256;
  const fixed=['v0.5.0','v1.0.0'].includes(r.tag);
  if($('ssid'))$('ssid').textContent=fixed?'Pip-XXXX':'PiP-XXXX';
  $('wireInfo').textContent=fixed?'Fixed pin layout for '+r.label+'. The USB settings editor requires PiP 1.5 or 2.0.':
    'These are the default pins. Check Hardware for any saved changes.';
  chooseWrite(false);
  if(file)info('Verified local PiP '+r.label+' firmware. Connect to flash.','good');
  else if(available)info('Use a USB data cable and desktop Chrome or Edge. Connecting to flash restarts PiP.');
}
$('version').onchange=()=>changeVersion(releases.find(r=>r.tag===$('version').value));
selectVersion(selected,localImage);
$('localFile').onclick=()=>{
  if(busy||loader||port)return;
  if(localImage)selectVersion(selected);
  else $('chooseFile').click();
};
$('chooseFile').onchange=async()=>{
  const file=$('chooseFile').files[0];
  $('chooseFile').value='';
  if(busy||loader||port||!file)return;
  ui(true);
  try {
    if(file.size<=0x10040||file.size>bytes4MB)throw Error('Choose a merged PiP release file.');
    const data=new Uint8Array(await file.arrayBuffer());
    const sha=await hash(data);
    const match=releases.find(r=>r.sha256===sha);
    if(!match)throw Error('This file does not match a supported PiP release.');
    ui(false);
    return changeVersion(match,data);
  } catch(e) {
    info('File rejected. '+e.message,'error');
    ui(false);
  }
};

function info(text, style='') {
  $('info').textContent = text;
  $('info').className = style;
}
function ui(running) {
  busy = running;
  lockPicker(busy||!!loader);
  $('localFile').disabled=busy||!!loader||!available;
  $('configConnect').disabled=busy||!!loader||!available;
  $('connection').textContent=loader?'Flash mode':'Disconnected';
  $('connection').className=loader?'online':'';
  $('connect').hidden = !!loader;
  $('connect').disabled = busy || !available;
  for (const id of ['backup', 'release', 'consent']) $(id).hidden = !loader;
  for (const id of ['backup', 'release', 'agree']) $(id).disabled = busy;
  $('install').disabled = busy || !$('agree').checked || !loader;
  if (!busy) $('bar').hidden = true;
}
function progress(what, written, total) {
  const percent = Math.min(100, Math.floor(100 * written / total));
  $('bar').hidden = false;
  $('bar').value = percent;
  info(what + ' · ' + percent + '%   Keep USB connected.');
}
async function close() {
  try { await transport?.disconnect(); } catch {}
  transport = loader = image = null;
  chooseWrite(false);
  ui(false);
}
function chooseWrite(update) {
  updateOnly = update;
  $('agree').checked = false;
  $('warning').textContent = update
    ? (isPet(selected)?'Compatible PiP found. This writes only the app and keeps settings. Existing data, including inactive v1 settings, remains in flash.':
       'Compatible PiP found. Update PiP keeps settings. PiP 0.5 and 1.0 always use the original pins.')
    : fullWarning;
  $('install').textContent = update ? 'Update PiP' : 'Install PiP';
}
async function hash(data) {
  const digest = new Uint8Array(await crypto.subtle.digest('SHA-256',data));
  return Array.from(digest,b=>b.toString(16).padStart(2,'0')).join('');
}
async function matchesPip(backup) {
  // Check the known v1.5 image (including its bootloader and assets) or this
  // exact build. Never assume an unknown firmware's saved pin layout is safe.
  if(backup.length!==bytes4MB || !image.subarray(0x8000,0x9000).every((v,i)=>backup[0x8000+i]===v))return false;
  if(!isPet(selected)){
    // A v1 image also needs matching speech assets. A v2 board cannot
    // safely downgrade by writing the application alone.
    const previous=backup.slice(0,image.length);
    previous.fill(0xff,0x9000,0x10000);
    const digest=await hash(previous);
    return site.legacyHashes.has(digest) &&
      image.subarray(0,0x9000).every((v,i)=>v===previous[i]) &&
      image.subarray(0x300000).every((v,i)=>v===previous[0x300000+i]);
  }
  const normalized=backup.slice();
  normalized.fill(0xff,0x9000,0x10000);
  if(await hash(normalized.subarray(0,3706829))==='be07662958e539d9d7718f975df3b0065a7c3bf9389c28bcb63abbc0711bf440')return true;
  // Alpha 1 also contains the same v2 layout, without any microphone driver.
  if(await hash(normalized.subarray(0,1418848))==='4feaeb37fd247e665c9ff45de167818086b91ee706d6a12d8f3b45ead7ba63d0')return true;
  const alpha1App=await hash(backup.subarray(0x10000,1418848))==='e5b840d72ed7edc2b95cee021cb31c9576a8098f00287715df093cdcaaaeabae';
  // Alpha 2 may also be running on a verified v1.5 bootloader.
  if(await hash(normalized.subarray(0,1436800))==='6cfdb7a177d2bdceebf6f0fed813cec907228d2d9bfa4420338f32c2eb3bd162')return true;
  const alpha2App=await hash(backup.subarray(0x10000,1436800))==='c18477648da851c8383a8e9f2c1d8abd10164a5d8308be51f032a00f35f71b9a';
  if(await hash(normalized.subarray(0,1445232))==='e91ff1bb3c48cc017a60c7ec8fe42b863cbe7341b3d5cdc75ef14f9282858c15')return true;
  const alpha3App=await hash(backup.subarray(0x10000,1445232))==='d73eee0ed40da638579ec5f9bec6275ddf6e34cf9004a722cd4500e6c7f38ebc';
  if(await hash(normalized.subarray(0,1452080))==='050cb0537c8f38766cd90dcd22d9ba8deaf575dd03985b1264d94cc96a6d0f55')return true;
  const alpha4App=await hash(backup.subarray(0x10000,1452080))==='c3c8a6dd30d32d82d5ceb34397bc51ce662f7b8b636b4b1870bd45394a0cc586';
  if(!alpha1App && !alpha2App && !alpha3App && !alpha4App && !image.subarray(0x10000).every((v,i)=>backup[0x10000+i]===v))return false;
  const boot=await hash(normalized.subarray(0,0x9000));
  return boot===await hash(image.subarray(0,0x9000)) || boot==='ea4db87de8f573250e0d3abed103a16cfb6dedcb2aea7164c7dc378099864761';
}
async function validateImage(release) {
  let data;
  if(localImage){
    data=localImage;
  } else if(bundled && release.tag===currentTag){
    data=Uint8Array.from(atob($('firmware').textContent.trim()),c=>c.charCodeAt(0));
  } else {
    // Same-origin copies of the release bytes avoid the GitHub redirect's CORS policy.
    info('Downloading PiP '+release.label+'…');
    const url='downloads/'+release.tag+'/Pip-S3-Zero.bin';
    const res=await fetch(url,{credentials:'omit',signal:AbortSignal.timeout(45000)});
    if(!res.ok)throw Error('Download failed. Get the .bin from the release and use the local file option.');
    data=new Uint8Array(await res.arrayBuffer());
  }
  if (data.length <= 0x10040 || data.length > bytes4MB ||
      isPet(release)!==(data.length<=0x300000) ||
      data[0] !== 0xe9 || data[12] !== 9 || data[65536] !== 0xe9 || data[65548] !== 9 ||
      await hash(data) !== release.sha256)
    throw Error('The '+release.label+' S3 image is incomplete or changed. Reload PiP Studio.');
  return data;
}
$('connect').onclick = async () => {
  if (busy || loader || !available || port) return;
  ui(true);
  try {
    const flashPort = await navigator.serial.requestPort();
    info('Checking the firmware, chip and flash size…');
    image = await validateImage(selected);
    transport = new Transport(flashPort);
    const device = new ESPLoader({transport, baudrate:115200, romBaudrate:115200,
      terminal:{clean(){},write(){},writeLine(){}}});
    await device.main();
    if (device.chip.CHIP_NAME !== 'ESP32-S3')
      throw Error('Detected '+device.chip.CHIP_NAME+'. Use an ESP32-S3-Zero.');
    const security = await device.getSecurityInfo();
    if (device.secureDownloadMode || security.parsedFlags.SECURE_BOOT_EN || security.flashCryptCnt)
      throw Error('This installer only supports standard development boards without secure boot or flash encryption.');
    if ((await device.detectFlashSize()) !== '4MB')
      throw Error('Could not confirm 4 MB of flash. Check the board model.');
    loader = device;
    info('PiP '+selected.label+' verified. ESP32-S3 · 4 MB detected. Confirm your board is the Waveshare Zero with 2 MB PSRAM.', 'good');
    ui(false);
  } catch(e) {
    await close();
    if (e.name === 'NotFoundError') info('No port selected. Connect when ready.');
    else info('No flash written. '+e.message+' See Troubleshooting for recovery steps.', 'error');
  }
};
$('agree').onchange = () => ui(busy);
$('release').onclick = async () => {
  if (busy || !loader) return;
  ui(true);
  try {await loader.after('hard_reset');}catch{}
  await close();
  info('Disconnected. Press RESET if the board stays in download mode.');
};
$('backup').onclick = async () => {
  if (!loader || busy) return;
  ui(true);
  try {
    progress('Backing up', 0, bytes4MB);
    const copy = await loader.readFlash(0, bytes4MB, (_,done,total)=>progress('Backing up',done,total));
    if (copy.length !== bytes4MB) throw Error('Incomplete backup.');
    chooseWrite(await matchesPip(copy));
    const link=document.createElement('a');
    link.href=URL.createObjectURL(new Blob([copy],{type:'application/octet-stream'}));
    link.download='S3-Zero-backup-'+Date.now()+'.bin';
    document.body.append(link);
    link.click();
    link.remove();
    setTimeout(()=>URL.revokeObjectURL(link.href),60000);
    info('Check your downloads for a 4 MB backup. Keep it private. It may contain Wi-Fi credentials.', 'good');
    ui(false);
  } catch(e) {
    await close();
    info('Backup failed. No flash written. Reconnect and try again. '+e.message, 'error');
  }
};
$('install').onclick = async () => {
  if (!loader || busy || !$('agree').checked) return;
  ui(true);
  try {
    progress('Installing PiP '+selected.label,0,1);
    const file = updateOnly ? {data:image.slice(0x10000,0x300000),address:0x10000}
                            : {data:image,address:0};
    await loader.writeFlash({
      fileArray:[file],flashMode:'keep',flashFreq:'keep',flashSize:'keep',
      compress:true,eraseAll:false,
      reportProgress:(_,done,total)=>progress('Installing PiP '+selected.label,done,total)
    });
    // esptool-js verifies the written data on an unsecured ESP32-S3 before returning.
    try {await loader.after('hard_reset');}catch{}
    await close();
    info('PiP '+selected.label+' installed and verified. Press RESET if needed, then open Setup guide.', 'good');
    tab('start');
    note('PiP '+selected.label+' installed and verified. Press RESET if needed.');
  } catch(e) {
    await close();
    info('Installation did not finish. Use BOOT and RESET to reconnect, then retry. '+e.message,'error');
  }
};
window.addEventListener('beforeunload', e=>{ if (busy) {e.preventDefault(); e.returnValue=true;} });
ui(false);
if (!available) info('Open PiP Studio in desktop Chrome or Edge for USB installation. The guide is available in any browser.');
