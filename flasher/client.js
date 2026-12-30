import { ESPLoader, Transport } from 'esptool-js';


const bytes4MB = 4 * 1024 * 1024;
let loader, transport, image, busy = false, updateOnly = false;
const fullWarning = $('warning').textContent;
const available = Boolean(navigator.serial && globalThis.crypto?.subtle);

const repo = 'https://github.com/adwaithjayan/PiP';
const currentTag = 'v'+VERSION;
const bundled = Boolean($('firmware').textContent.trim());
const releases = RELEASES;
let localImage;
const descriptions = {
  [currentTag]:['Alpha 1','Wi-Fi desk pet','No AI or microphone. Enable Wi-Fi for time sync, weather and your own music. This build is for hardware testing.']
};
const pickers = [];
let selected=releases[0];
for(const r of releases){
  const [, title, summary] = descriptions[r.tag];
  r.notes=repo+'/tree/v2-no-ai';
  r.download='data:application/octet-stream;base64,'+$('firmware').textContent.trim();
  $('version').add(new Option(r.label+'  ·  '+title, r.tag));
  const card=document.createElement('div');
  card.className='releaseRow';
  card.innerHTML='<b></b><div><h3></h3><p></p></div><div class="actions"><a data-icon="download">.bin</a><button>Choose</button></div>';
  card.querySelector('b').textContent=r.label;
  card.querySelector('h3').textContent=title;
  card.querySelector('p').textContent=summary;
  card.querySelector('a').href=r.download;card.querySelector('a').download='PiP-'+VERSION+'.bin';
  card.querySelector('a').setAttribute('aria-label','Download '+r.label+' .bin');
  const btn=card.querySelector('button');
  btn.dataset.tag=r.tag;
  btn.setAttribute('aria-label','Select '+r.label);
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
  $('target').textContent='PiP '+r.label;
  $('channel').textContent=descriptions[r.tag][0];
  $('channel').className='tag '+(r.tag===currentTag?'':'original');
  for(const b of pickers) {
    b.setAttribute('aria-pressed',b.dataset.tag===r.tag);
    b.textContent=b.dataset.tag===r.tag?'Selected':'Choose';
  }
  $('summary').textContent=descriptions[r.tag][2];
  $('notes').href=r.notes;
  $('binLink').href=r.download;$('binLink').download='PiP-'+VERSION+'.bin';
  $('binLink').textContent='Download '+r.label+' .bin';
  $('checksum').textContent=r.sha256;
  $('wireInfo').textContent='These are the default pins. Check Hardware for any saved changes.';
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
    if(file.size<=0x10040||file.size>bytes4MB)throw Error('Choose a merged PiP release file.');
    const data=new Uint8Array(await file.arrayBuffer());
    const sha=await hash(data);
    const match=releases.find(r=>r.sha256===sha);
    if(!match)throw Error('This file does not match a supported PiP release.');
    selectVersion(match);
    localImage=data;
    $('localFile').textContent='Clear local file';
    info('Verified local PiP '+match.label+' firmware. Connect to flash.', 'good');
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
    ? 'Compatible PiP found. This writes only the app and keeps settings. Existing data, including inactive v1 settings, remains in flash.'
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
  const normalized=backup.slice();
  normalized.fill(0xff,0x9000,0x10000);
  if(await hash(normalized.subarray(0,3706829))==='be07662958e539d9d7718f975df3b0065a7c3bf9389c28bcb63abbc0711bf440')return true;
  if(!image.subarray(0x10000).every((v,i)=>backup[0x10000+i]===v))return false;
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
    throw Error('Open the self-contained PiP 2 installer.');
  }
  if (data.length <= 0x10040 || data.length > bytes4MB ||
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
