import { ESPLoader, Transport } from 'esptool-js';

const $ = id => document.getElementById(id);
const bytes4MB = 4 * 1024 * 1024;
let loader, transport, image, busy = false, updateOnly = false;
const fullWarning = $('warning').textContent;
const previous = 'bba4898afce5f60ebae0521207182b1ba51431aa1d9c6d967e4bdb55a1e6bffb';
const available = Boolean(navigator.serial && globalThis.crypto?.subtle);

function tab(id) {
  for (const button of document.querySelectorAll('nav button')) {
    const active = button.dataset.id === id;
    button.setAttribute('aria-pressed', active);
    $(button.dataset.id).hidden = !active;
  }
}
for (const b of document.querySelectorAll('nav button')) b.onclick = () => tab(b.dataset.id);
function info(text, style='') {
  $('info').textContent = text;
  $('info').className = style;
}
function ui(running) {
  busy = running;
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
  transport = loader = null;
  chooseWrite(false);
  ui(false);
}
function chooseWrite(update) {
  updateOnly = update;
  $('agree').checked = false;
  $('warning').textContent = update
    ? 'Compatible Pip found. This update writes only the app and keeps Wi-Fi and device settings.'
    : fullWarning;
  $('install').textContent = update ? 'Update Pip' : 'Install Pip';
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
  if (sha !== previous && sha !== EXPECTED_SHA) return false;
  // Also protect local rebuilds with changed assets or partition layouts.
  return image.subarray(0,0x9000).every((v,i)=>v===candidate[i]) &&
    image.subarray(0x300000).every((v,i)=>v===candidate[i+0x300000]);
}
async function validateImage() {
  const data = Uint8Array.from(atob($('firmware').textContent.trim()), c=>c.charCodeAt(0));
  const sha = await hash(data);
  if (sha !== EXPECTED_SHA || data[0] !== 0xe9 || data[12] !== 9 ||
      data[65536] !== 0xe9 || data[65548] !== 9 || data.length <= 0x300000 || data.length > bytes4MB)
    throw Error('The embedded S3 image is incomplete or changed. Download a fresh copy.');
  return data;
}
$('connect').onclick = async () => {
  if (busy || loader || !available) return;
  ui(true);
  try {
    const port = await navigator.serial.requestPort();
    info('Checking the firmware, chip and flash size…');
    image = await validateImage();
    transport = new Transport(port);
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
    info('ESP32-S3 · 4 MB detected. Confirm your board is the Waveshare Zero with 2 MB PSRAM.', 'good');
    ui(false);
  } catch(e) {
    await close();
    if (e.name === 'NotFoundError') info('No port selected. Connect when ready.');
    else info('No flash written. '+e.message+' See Help for recovery steps.', 'error');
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
    progress('Installing Pip',0,1);
    const file = updateOnly ? {data:image.slice(0x10000,0x300000),address:0x10000}
                            : {data:image,address:0};
    await loader.writeFlash({
      fileArray:[file],flashMode:'keep',flashFreq:'keep',flashSize:'keep',
      compress:true,eraseAll:false,
      reportProgress:(_,done,total)=>progress('Installing Pip',done,total)
    });
    // esptool-js verifies the written data on an unsecured ESP32-S3 before returning.
    try {await loader.after('hard_reset');}catch{}
    await close();
    info('Pip installed and verified. Press RESET if needed, then follow First boot.', 'good');
    tab('start');
  } catch(e) {
    await close();
    info('Installation did not finish. Use BOOT and RESET to reconnect, then retry. '+e.message,'error');
  }
};
window.addEventListener('beforeunload', e=>{ if (busy) {e.preventDefault(); e.returnValue=true;} });
ui(false);
if (!available) info('Open this saved HTML file in desktop Chrome or Edge for USB installation. The guide is available in any browser.');
