"""Exercise the hosted release picker with locally verified firmware and simulated USB."""
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
from urllib.parse import urlparse

from playwright.sync_api import sync_playwright
from test_studio import USB

FLASHER = Path(__file__).resolve().parents[1] / 'flasher'
OUT = FLASHER / 'out' / 'site'
INDEX = (OUT / 'index.html').read_text()
CATALOG = json.loads((OUT / 'releases.json').read_text())
HASH = {r['tag']: r['sha256'] for r in CATALOG}
PET, TOUCH, MOTION, VOICE, ORIGINAL_PET, STABLE, RGB, FIRST = HASH
BASE = 'https://pip.test/PiP/'


def binary(tag):
    return OUT / 'downloads' / tag / 'Pip-S3-Zero.bin'


def serve(route):
    path = urlparse(route.request.url).path
    if path == '/PiP/':
        route.fulfill(body=INDEX, content_type='text/html')
    elif path.startswith('/PiP/downloads/'):
        route.fulfill(path=OUT / path.removeprefix('/PiP/'), content_type='application/octet-stream')
    else:
        route.abort()


def picker(page):
    page.goto(BASE)
    assert page.input_value('#version') == PET
    assert page.locator('#version option').count() == len(HASH)
    for tag in [STABLE, RGB, FIRST, ORIGINAL_PET, VOICE, MOTION, TOUCH, PET, STABLE, PET]:
        page.select_option('#version', tag)
        assert page.input_value('#version') == tag
        assert page.text_content('#checksum') == HASH[tag]
        assert page.get_attribute('#binLink','href').endswith('/'+tag+'/Pip-S3-Zero.bin')
        assert page.get_attribute('#notes','href').endswith('/tag/'+tag)
        assert page.locator('[data-id="assistant"]').count() == int(not tag.startswith("v2."))
        if tag.startswith('v2.'):
            assert page.eval_on_selector('#gestureTraining','el=>el.hidden')==(tag not in (MOTION,TOUCH,PET))
            assert page.eval_on_selector('#rhythmTraining','el=>el.hidden')==(tag not in (TOUCH,PET))
            assert page.eval_on_selector('#petLife','el=>el.hidden')==(tag!=PET)
            assert page.eval_on_selector('#localCommands','el=>el.hidden')==(tag==ORIGINAL_PET)
        assert page.locator('.releaseRow [aria-pressed="true"]').count() == 1
    for arg, tag in [('v1.0',RGB), ('v1.1',RGB), ('v0.5',FIRST), ('v1.5.0-beta.4',STABLE),
                     ('v2',PET), (PET,PET), (STABLE, STABLE)]:
        page.goto(BASE+'?version='+arg)
        assert page.input_value('#version') == tag
    page.click('.releaseRow button[data-tag="'+PET+'"]')
    assert page.input_value('#version')==PET and page.inner_text('#channel')=='Alpha 5'
    for width in [320,390,1280]:
        page.set_viewport_size(dict(width=width,height=880))
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth')
    print('PASS public defaults, classic links, cross-generation controls and mobile widths')
    for tag in [STABLE, PET, FIRST, RGB, PET]:
        page.set_input_files('#chooseFile',binary(tag))
        page.wait_for_function('(tag)=>document.getElementById("version").value===tag && document.getElementById("info").textContent.startsWith("Verified local")',arg=tag)
    page.set_input_files('#chooseFile',dict(name='bad.bin',mimeType='application/octet-stream',buffer=b'x'*100000))
    page.wait_for_selector('#info.error')
    print('PASS direct file selection, both image sizes and invalid firmware rejection')


def settings(page):
    # A fresh stream pair is created each time Studio reopens the same USB object.
    mock=USB.replace("version:'2.0.0-alpha.5'","version:window.deviceVersion")
    mock=mock.replace("Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>{","function mockDevice(){")
    mock=mock.split('}}});')[0]+"""}
    window.asks=0;
    Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>{
      asks++;
      let fresh;
      return {
        open:async()=>fresh=mockDevice(),close:async()=>{},
        get readable(){return fresh.readable},get writable(){return fresh.writable}
      }
    }}});
    """
    page.add_init_script(mock.replace('data.stream=musicState;', '''
        data.stream=window.deviceVersion.startsWith("1.")?{...musicState,voice:0}:musicState;
    '''))

    for initial, detected in [(STABLE,PET),(PET,STABLE),(PET,ORIGINAL_PET),(PET,VOICE),(PET,MOTION),(PET,TOUCH),(TOUCH,PET),(VOICE,PET)]:
        page.goto(BASE+'?version='+initial)
        page.evaluate('v=>window.deviceVersion=v',detected[1:])
        page.click('#configConnect')
        page.wait_for_selector('#dashboard')
        assert page.input_value('#version')==detected
        assert page.is_disabled('#version')
        if detected!=STABLE:
            assert page.eval_on_selector('#localCommands','el=>el.hidden')==(detected==ORIGINAL_PET)
        if detected!=STABLE:
            assert page.eval_on_selector('#gestureTraining','el=>el.hidden')==(detected not in (MOTION,TOUCH,PET))
            assert page.eval_on_selector('#rhythmTraining','el=>el.hidden')==(detected not in (TOUCH,PET))
            assert page.eval_on_selector('#petLife','el=>el.hidden')==(detected!=PET)
        assert page.evaluate('asks===1 && sent.every(x=>["read","list"].includes(x.cmd))')
        assert page.locator('[data-id="assistant"]').count()==int(detected==STABLE)
        page.click('#configDisconnect')
        page.wait_for_function('!document.getElementById("version").disabled')
    print('PASS automatic editor detection from USB in both directions with one permission request')


def installation(page):
    # Keep the picker and installer intact, replacing only esptool's transport.
    entry = subprocess.check_output(['node','--input-type=module','-e',
        "import {onlineStudio} from './site.mjs';process.stdout.write(onlineStudio().entry)"],
        cwd=FLASHER, text=True).split('\n',1)[1]
    schema = (FLASHER.parent/'firmware/profile_fields.inc').read_text()
    fields = {k:list(map(int,values)) for k,*values in re.findall(
        r'PIP_FIELD\((\w+), (\d+), (\d+), (\d+)\)',schema)}
    old = json.loads((FLASHER/'upgrade-sources.json').read_text())
    for key,value in [('VERSION',PET[1:]),('RELEASES',CATALOG),('PROFILE_FIELDS',fields),
                      ('OLD_HASHES',[r['sha256'] for r in old])]:
        entry = re.sub(r'\b'+key+r'\b',lambda _:json.dumps(value),entry)
    stub = """
    Object.defineProperty(navigator.serial,'requestPort',{value:async()=>({})});
    class Transport{async disconnect(){}}
    class ESPLoader{
      async main(){this.chip={CHIP_NAME:'ESP32-S3'}}
      async getSecurityInfo(){return {parsedFlags:{SECURE_BOOT_EN:false},flashCryptCnt:0}}
      async detectFlashSize(){return '4MB'}
      async after(){}
      async writeFlash(opts){
        const f=opts.fileArray[0];
        const sha=await crypto.subtle.digest('SHA-256',f.data);
        window.written=[f.address,Array.from(new Uint8Array(sha),v=>v.toString(16).padStart(2,'0')).join('')];
      }
    }
    """
    html=INDEX.rsplit('<script>',1)[0]+'<script>'+stub+entry+'</script></body></html>'
    page.route(BASE,lambda route:route.fulfill(body=html,content_type='text/html'))
    page.goto(BASE)
    for tag in [STABLE,RGB,FIRST,ORIGINAL_PET,VOICE,MOTION,TOUCH,PET]:
        page.select_option('#version',tag)
        page.click('#connect')
        page.wait_for_selector('#info.good')
        assert page.is_disabled('#version') and page.is_disabled('#install')
        page.check('#agree')
        page.click('#install')
        page.wait_for_selector('#start')
        assert page.evaluate('written')==[0,HASH[tag]]
        page.click('nav [data-id="installPage"]')
    page.route('**/downloads/**',lambda route:route.fulfill(path=binary(STABLE)))
    page.click('#connect')
    page.wait_for_selector('#info.error')
    assert page.is_hidden('#consent')
    page.unroute(BASE)
    page.unroute('**/downloads/**')
    print('PASS all hosted images, flash hashes and rejection of a mismatched download')


if __name__ == '__main__':
    for tag,sha in HASH.items():
        assert hashlib.sha256(binary(tag).read_bytes()).hexdigest()==sha
    with sync_playwright() as pw:
        browser=pw.chromium.launch(executable_path=shutil.which('chromium'))
        page=browser.new_page(viewport=dict(width=1280,height=900))
        page.set_default_timeout(12000)
        page.route('**/*',serve)
        errors=[]
        page.on('pageerror',lambda err:(print(str(err)[:220]),errors.append(str(err))))
        picker(page)
        installation(page)
        settings(page)
        assert not errors, errors
        browser.close()
