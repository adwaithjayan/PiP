"""Check an offline installer in Chromium using a simulated S3 flash.

Usage: python3 tools/test_installer.py /path/to/v1.5.0/Pip-S3-Zero.bin
"""
import hashlib
import json
import re
import shutil
import sys
from pathlib import Path
from playwright.sync_api import sync_playwright

root=Path(__file__).resolve().parents[1]
flasher=root / 'flasher'
previous=Path(sys.argv[1]).resolve()
assert hashlib.sha256(previous.read_bytes()).hexdigest()=='be07662958e539d9d7718f975df3b0065a7c3bf9389c28bcb63abbc0711bf440'
bundle=(flasher / 'out' / 'Install-Pip.html').read_text()
data=(root / '.build' / 's3' / 'merged-binary.bin').read_bytes()
digest=hashlib.sha256(data).hexdigest()
stub="""
const imageSize=atob(document.getElementById('firmware').textContent.trim()).length;
let opts = {chip:'ESP32-S3', size:'4MB'};
window.stats={writes:0,backups:0,closes:0, resets:0};
Object.defineProperty(navigator.serial, "requestPort", { value:async()=>({}) });
class Transport {async disconnect(){stats.closes++}}
class ESPLoader{
async main(){ this.chip={CHIP_NAME:opts.chip};this.secureDownloadMode=!!opts.secure; }
async getSecurityInfo(){ return {parsedFlags:{SECURE_BOOT_EN:!!opts.sboot},flashCryptCnt:opts.encr??0} }
async detectFlashSize(){return opts.size}
async after(mode){ if(mode!=='hard_reset')throw Error('unexpected mode');stats.resets++ }
async readFlash(offset,size,log){
 if(offset!==0||size!==0x400000)throw Error('range');stats.backups++; log([],size,size);
 if(opts.previous){
  const prior = new Uint8Array(await (await fetch('/old.bin')).arrayBuffer());
  const board = new Uint8Array(size).fill(255);
  board.set(prior);
  board.fill(0x5a,0x9000,0x10000);
  if (opts.changed) board[opts.changed]^=1;
  return board;
 }
 return new Uint8Array(opts.short?100:size).fill(123);
}
async writeFlash(options){
 let f=options.fileArray[0]; stats.writes++; stats.addr=f.address;
 stats.digest=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', f.data)),b=>b.toString(16).padStart(2,'0')).join('');
 stats.eraseAll=options.eraseAll;
 stats.size=f.data.byteLength;
 if(opts.previous && !opts.changed) {
    let board = await this.readFlash(0,0x400000,()=>{});
    board.set(f.data,f.address);
    stats.saved = board.subarray(0x9000,0x10000).every(v=>v===0x5a);
    board.fill(255,0x9000,0x10000);
 }

 options.reportProgress(0,1,1);
}
}
"""
versions=json.loads((flasher/'out/releases.json').read_text())
version=json.loads((flasher/'package.json').read_text())['version']
fields={k:[int(v) for v in others] for k,*others in re.findall(
    r'PIP_FIELD\((\w+), (\d+), (\d+), (\d+)\)',
    (root/'firmware/profile_fields.inc').read_text())}
# Only replace the transport. All installer logic still comes from the real sources.
js='\n'.join([
    (flasher/'layout.js').read_text(),
    (flasher/'client.js').read_text().split('\n',1)[1]
        .replace('RELEASES',json.dumps(versions)).replace('VERSION',json.dumps(version)),
    (flasher/'playlist.js').read_text(),
    (flasher/'studio.js').read_text().replace('PROFILE_FIELDS',json.dumps(fields)),
])
html=bundle.rsplit('<script>',1)[0]+'<script>'+stub+js+'</script></html>'
with sync_playwright() as p:
 b=p.chromium.launch(executable_path=shutil.which('chromium'),headless=True)
 page=b.new_page(viewport={'width':1390,'height':1030})
 page.set_default_timeout(30000)
 errors=[]
 page.on('pageerror',lambda e:(print(str(e)[:250]),errors.append(str(e))))
 page.route('https://pip.test/**',lambda rt:rt.fulfill(body=html,content_type='text/html'))
 page.route('https://pip.test/old.bin',lambda rt:rt.fulfill(path=previous,content_type='application/octet-stream'))
 page.goto('https://pip.test/')
 assert page.input_value('#version')=='v'+version and page.inner_text('#channel')=='Alpha 5'
 assert page.locator('#releaseList .releaseRow').count()==1 and page.locator('#version option').count()==1
 for case in [{'chip':'ESP32'},{'chip':'ESP32-C3'},{'chip':'ESP32-C6'},{'size':'8MB'},{'secure':True},{'sboot':True},{'encr':1}]:
  page.evaluate('c=>Object.assign(opts,c)',case)
  page.click('#connect')
  page.wait_for_selector('#info.error',timeout=30000)
  assert 'No flash written' in page.inner_text('#info'),page.inner_text('#info')
  assert page.is_disabled('#install') and page.is_hidden('#backup')
  page.evaluate('opts={chip:"ESP32-S3",size:"4MB"}')
 assert page.evaluate('stats.writes===0')
 print('PASS chip, security, flash size checks')
 def connect():
  page.click('#connect')
  page.wait_for_selector('#info.good',timeout=30000)
  assert page.is_disabled('#install')
 connect()
 page.click('#agree')
 page.click('#release')
 assert page.is_hidden('#backup') and page.is_disabled('#install')
 connect()
 page.evaluate('opts.short=true')
 page.click('#backup')
 page.wait_for_selector('#info.error')
 assert page.is_disabled('#install')
 page.evaluate('opts.short=false')
 connect()
 with page.expect_download() as d:
  page.click('#backup')
 assert d.value.path().read_bytes()==b'{'*4194304
 assert page.evaluate('stats.writes===0')
 print('PASS disconnect, incomplete backup, entire 4 MB download and consent gate')
 page.check('#agree')
 page.click('#install')
 page.wait_for_selector('#start');page.click('nav [data-id=installPage]')
 assert page.evaluate('stats.writes===1 && stats.addr===0 && stats.eraseAll===false && stats.resets===2')
 assert page.evaluate('stats.digest')==digest
 assert page.is_disabled('#install')
 page.evaluate('document.getElementById("firmware").textContent="ABCD"')
 page.click('#connect')
 page.wait_for_selector('#info.error')
 assert 'incomplete' in page.inner_text('#info') and page.evaluate('stats.writes===1')
 assert not errors,errors
 print('PASS offset 0, full-image hash, simulated completion, corruption check')
 page.reload()
 page.evaluate('opts.previous=true')
 connect()
 page.check('#agree')
 with page.expect_download() as old:
  page.click('#backup')
 prior=old.value.path().read_bytes()
 assert len(prior)==4194304 and prior[0x9000:0x10000]==b'Z'*0x7000
 page.wait_for_selector('#backup:enabled')
 assert page.is_disabled('#install') and not page.is_checked('#agree')
 assert page.inner_text('#install')=='Update PiP',page.inner_text('#warning')
 page.check('#agree')
 page.click('#install')
 page.wait_for_selector('#start');page.click('nav [data-id=installPage]')
 assert page.evaluate('stats.writes===1 && stats.addr===65536 && stats.size===imageSize-65536 && !stats.eraseAll && stats.saved')
 assert page.evaluate('stats.digest')==hashlib.sha256(data[65536:]).hexdigest()
 print('PASS real PiP 1.5 stable image, settings unchanged, app-only upgrade, app bytes verified')
 for address in [0x8000,0x10010,0x300010]:
  page.evaluate('offset=>opts.changed=offset',address)
  connect()
  with page.expect_download():
   page.click('#backup')
  page.wait_for_selector('#backup:enabled')
  assert page.inner_text('#install')=='Install PiP' and page.is_disabled('#install')
  page.click('#release')
 assert page.evaluate('stats.writes===1')
 assert not errors,errors
 print('PASS different partitions, app and assets require explicit full install')
 for n,path in enumerate(sys.argv[2:],1):
  alpha=Path(path).resolve()
  assert hashlib.sha256(alpha.read_bytes()).hexdigest()==[
   '4feaeb37fd247e665c9ff45de167818086b91ee706d6a12d8f3b45ead7ba63d0',
   '6cfdb7a177d2bdceebf6f0fed813cec907228d2d9bfa4420338f32c2eb3bd162',
   'e91ff1bb3c48cc017a60c7ec8fe42b863cbe7341b3d5cdc75ef14f9282858c15',
   '050cb0537c8f38766cd90dcd22d9ba8deaf575dd03985b1264d94cc96a6d0f55'][n-1]
  page.route('https://pip.test/old.bin',lambda rt:rt.fulfill(path=alpha,content_type='application/octet-stream'))
  page.evaluate('opts.changed=0')
  connect()
  with page.expect_download():
   page.click('#backup')
  page.wait_for_selector('#backup:enabled')
  assert page.inner_text('#install')=='Update PiP'
  page.check('#agree')
  page.click('#install')
  page.wait_for_selector('#start')
  assert page.evaluate('stats.writes')==n+1 and page.evaluate('stats.addr===65536 && stats.saved')
  assert page.evaluate('stats.digest')==hashlib.sha256(data[65536:]).hexdigest()
  print(f'PASS Alpha {n} to Alpha 5 upgrade, settings preserved and application verified')
  page.click('nav [data-id=installPage]')
 b.close()
