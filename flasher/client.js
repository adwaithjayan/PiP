import { ESPLoader, Transport } from 'esptool-js';


const bytes4MB = 4 * 1024 * 1024;
let loader, transport, image, busy = false, updateOnly = false;
const fullWarning = $('warning').textContent;
const available = Boolean(navigator.serial && globalThis.crypto?.subtle);

const repo = 'https://github.com/adwaithjayan/PiP';
const beta = 'v'+VERSION;
const bundled = Boolean($('firmware').textContent.trim());
const releases = RELEASES;
let localImage;
const descriptions = {
  'v1.1':['Stable','RGB status lights','Touch, motion and XiaoZhi voice chat with built-in and external RGB support.'],
  'v1.0':['Original','Original pet','Ten expressions, a five-minute timer, motion reactions and XiaoZhi chat.'],
  'v1.2.0-beta.1':['1.2 Beta 1','USB settings','Custom pins, a personal wake phrase, clock, weather and WAV playback.'],
  [beta]:['1.5 Beta 4','Voice alarms & timers','Set a one-time alarm or countdown by voice and see the result on PiP. Wi-Fi animations now have their own screen.'],
  'v1.5.0-beta.3':['1.5 Beta 3','Voice & external lighting','Choose Talk only, check microphone clipping, command the external LEDs independently and touch both pads for a hug.'],
  'v1.5.0-beta.2':['1.5 Beta 2','Voice & Wi-Fi','Record wake examples, edit settings by phone and route Touch B to RX. Includes new animations, independent lights and opt-in streaming.'],
  'v1.5.0-beta.1':['1.5 Beta 1','Personal music','Stream your own MP3 or WAV tracks over Wi-Fi. Manage six direct links, voice requests and playback order.'],
  'v1.4.0-beta.1':['1.4 Beta 1','Alarms & animated weather','Schedule three alarms with custom sounds. See a swinging bell and live weather animations on the OLED.'],
  'v1.3.0-beta.1':['1.3 Beta 1','Sound & storage','Browse MP3 and WAV tracks, set playback order and customize offline pet sounds.'],
  'v1.2.0-beta.2':['1.2 Beta 2','Studio & calibration','Live diagnostics, assistant nicknames, audio and gesture calibration, and SD setup.']
};
const pickers = [];
const startingTag = new URLSearchParams(location.search).get('version');
let selected = releases.find(r => r.tag===startingTag) ||
  releases.find(r => r.tag===(bundled ? beta : 'v1.1'));
for (const r of [...releases].sort((a,b)=>Number(b.tag===beta)-Number(a.tag===beta))) {
  const [name, title, summary] = descriptions[r.tag];
  r.notes = repo+'/releases/tag/'+r.tag;
  r.download = repo+'/releases/download/'+r.tag+'/Pip-S3-Zero.bin';
  $('version').add(new Option(r.tag+'  ·  '+title, r.tag));
  const card=document.createElement('div');
  card.className='releaseRow';
  card.innerHTML='<b></b><div><h3></h3><p></p></div><div class="actions"><a data-icon="download">.bin</a><button>Choose</button></div>';
  card.querySelector('b').textContent=r.tag;
  card.querySelector('h3').textContent=title;
  card.querySelector('p').textContent=summary;
  card.querySelector('a').href=r.download;
  card.querySelector('a').setAttribute('aria-label','Download '+r.tag+' .bin');
  const btn=card.querySelector('button');
  btn.dataset.tag=r.tag;
  btn.setAttribute('aria-label','Select '+r.tag);
  btn.onclick=()=>{
    if(busy||loader)return;
    selectVersion(r);
    $('firmwareChoice').scrollIntoView({block:'center'});
    $('version').focus();
  };
  pickers.push(btn);
  $('releaseList').append(card);
}
function selectVersion(r) {
  selected=r;
  localImage=null;
  $('localFile').textContent='Use downloaded .bin';
  image=null;
  $('version').value=r.tag;
  $('target').textContent='PiP '+r.tag;
  $('channel').textContent=descriptions[r.tag][0];
  $('channel').className='tag '+(r.tag.includes('beta')?'beta':r.tag==='v1.0'?'original':'');
  for(const b of pickers) {
    b.setAttribute('aria-pressed',b.dataset.tag===r.tag);
    b.textContent=b.dataset.tag===r.tag?'Selected':'Choose';
  }
  $('summary').textContent=descriptions[r.tag][2];
  $('notes').href=r.notes;
  $('binLink').href=r.download;
  $('binLink').textContent='Download '+r.tag+' .bin';
  $('checksum').textContent=r.sha256;
  $('ssid').textContent=r.tag==='v1.2.0-beta.1'?'Lumi-XXXX':r.tag.includes('beta')?'PiP-XXXX':'Pip-XXXX';
  $('wireInfo').textContent=r.tag.includes('beta')?'These are the default pins. Check Hardware for any saved changes.':
    'Fixed wiring for '+r.tag+'. '+(r.tag==='v1.0'?'RGB lights require v1.1 or later. ':'')+'The second pad, microSD and USB settings require v1.2 beta.';
  chooseWrite(false);
  if(available) info('Use a USB data cable and desktop Chrome or Edge. Connecting to flash restarts PiP.');
}
$('version').onchange=()=>{
  if(!busy&&!loader)selectVersion(releases.find(r=>r.tag===$('version').value));
  else $('version').value=selected.tag;
};
selectVersion(selected);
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
    if(file.size<=0x300000||file.size>bytes4MB)throw Error('Choose a merged PiP release file.');
    const data=new Uint8Array(await file.arrayBuffer());
    const sha=await hash(data);
    const match=releases.find(r=>r.sha256===sha);
    if(!match)throw Error('This file does not match a supported PiP release.');
    selectVersion(match);
    localImage=data;
    $('localFile').textContent='Clear local file';
    info('Verified local PiP '+match.tag+' firmware. Connect to flash.', 'good');
  } catch(e) {
    info('File rejected. '+e.message,'error');
  } finally {
    ui(false);
  }
};

function info(text, style='') {
  $('info').textContent = text;
  $('info').className = style;
}
function ui(running) {
  busy = running;
  $('version').disabled=busy||!!loader;
  $('localFile').disabled=busy||!!loader||!available;
  for(const b of pickers)b.disabled=busy||!!loader;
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
    ? 'Compatible PiP found. This writes only the app and keeps settings. v1.0 and v1.1 always use the original pins.'
    : fullWarning;
  $('install').textContent = update ? 'Update PiP' : 'Install PiP';
}
async function hash(data) {
  const digest = new Uint8Array(await crypto.subtle.digest('SHA-256',data));
  return Array.from(digest,b=>b.toString(16).padStart(2,'0')).join('');
}
async function matchesPip(backup) {
  // Compare the installed bootloader, partition table, app and assets with
  // a released image. Ignore only the writable NVS, OTA and PHY settings.
  const candidate = backup.slice(0,image.length);
  candidate.fill(0xff,0x9000,0x10000);
  const sha = await hash(candidate);
  if (!releases.some(r => r.sha256===sha)) return false;
  // Also protect local rebuilds with changed assets or partition layouts.
  return image.subarray(0,0x9000).every((v,i)=>v===candidate[i]) &&
    image.subarray(0x300000).every((v,i)=>v===candidate[i+0x300000]);
}
// Pages hosts byte-for-byte copies downloaded from GitHub Releases. Fetching the
// release redirect itself is blocked by the browser's cross-origin policy.
async function validateImage(release) {
  let data;
  if(localImage){
    data=localImage;
  } else if(bundled && release.tag===beta){
    data=Uint8Array.from(atob($('firmware').textContent.trim()),c=>c.charCodeAt(0));
  } else {
    const base=bundled ? 'https://adwaithjayan.github.io/PiP/' : './';
    const path='downloads/'+release.tag+'/Pip-S3-Zero.bin';
    info('Downloading PiP '+release.tag+' from the release mirror…');
    try {
      const res=await fetch(base+path,{credentials:'omit',signal:AbortSignal.timeout(45000)});
      if(!res.ok)throw Error('HTTP '+res.status);
      data=new Uint8Array(await res.arrayBuffer());
    } catch {
      throw Error('Could not download '+release.tag+'. Check your connection or get the kit from Releases.');
    }
  }
  if (data.length <= 0x300000 || data.length > bytes4MB ||
      data[0] !== 0xe9 || data[12] !== 9 || data[65536] !== 0xe9 || data[65548] !== 9 ||
      await hash(data) !== release.sha256)
    throw Error('The '+release.tag+' S3 image is incomplete or changed. Reload PiP Studio.');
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
    info('PiP '+selected.tag+' verified. ESP32-S3 · 4 MB detected. Confirm your board is the Waveshare Zero with 2 MB PSRAM.', 'good');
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
    progress('Installing PiP '+selected.tag,0,1);
    const file = updateOnly ? {data:image.slice(0x10000,0x300000),address:0x10000}
                            : {data:image,address:0};
    await loader.writeFlash({
      fileArray:[file],flashMode:'keep',flashFreq:'keep',flashSize:'keep',
      compress:true,eraseAll:false,
      reportProgress:(_,done,total)=>progress('Installing PiP '+selected.tag,done,total)
    });
    // esptool-js verifies the written data on an unsecured ESP32-S3 before returning.
    try {await loader.after('hard_reset');}catch{}
    await close();
    info('PiP '+selected.tag+' installed and verified. Press RESET if needed, then open Setup guide.', 'good');
    tab('start');
    note('PiP '+selected.tag+' installed and verified. Press RESET if needed.');
  } catch(e) {
    await close();
    info('Installation did not finish. Use BOOT and RESET to reconnect, then retry. '+e.message,'error');
  }
};
window.addEventListener('beforeunload', e=>{ if (busy) {e.preventDefault(); e.returnValue=true;} });
ui(false);
if (!available) info('Open PiP Studio in desktop Chrome or Edge for USB installation. The guide is available in any browser.');
