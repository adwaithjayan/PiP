"""Exercise the bundled editor with isolated Web Serial test doubles in Chromium."""
from pathlib import Path
import shutil
from playwright.sync_api import sync_playwright

SITE = Path(__file__).resolve().parents[1] / "flasher" / "out" / "index.html"
USB = """
window.sent=[];
let settings={name:'Lumi',contrast:127,flip:0,address:0,micGain:100,volumeLimit:100,shake:9000,stroke:350,swipe:370,nap:90,effects:1,wake:65};
let config=Array.from({length:18},(_,i)=>i+1).concat([1,100,0,1,0,0,0,0,0,0]);
window.legacyUsb=false;
window.hasPlayer=true;
window.audio={gain:60,style:0,order:0,custom:1,effects:true,revision:1,paused:false,index:-1};
const tracks=['START.WAV','A.mp3','B.mp3','Test/Track.wav','<b>Test</b>.mp3','Z'.repeat(108)+'.wav'];
Object.defineProperty(navigator,'serial',{value:{requestPort:async()=>{
  let rx;
  return {
    open:async()=>{},close:async()=>{},
    readable:new ReadableStream({start(c){rx=c;}}),
    writable:new WritableStream({write(b){
      const prefix=legacyUsb?'@LUMI ':'@PIP ';
      const msg=new TextDecoder().decode(b).trim();
      if(!msg.startsWith(prefix))return;
      const d=JSON.parse(msg.slice(prefix.length));
      sent.push(d);
      if(d.cmd==='save'){
        config=d.config;
        settings=d.profile;
      }
      const data={result:d.cmd==='save'?'saved':'ok',ready:false,local:true,step:0,trained:false,config};
      if(legacyUsb)Object.assign(data,{version:'1.2.0-beta.1',device:'lumi-s3-zero'});
      else Object.assign(data,{schema:2,id:d.id,version:'1.2.0-beta.2',device:'pip-s3-zero',profile:settings,
        live:{sd:true,card:5,free:500,total:900,imu:true,mic:200,oled:60,delta:117,psram:90000,heap:100000}});
      if(hasPlayer&&!legacyUsb){
        data.version='1.3.0-beta.1';
        if(d.cmd==='sound')for(const k of ['gain','style','order','custom'])audio[k]=d[k];
        if(d.cmd==='play'&&d.revision===audio.revision)audio.index=d.index;
        if(d.cmd==='pause')audio.paused=!audio.paused;
        if(d.cmd==='next')audio.index++;
        if(d.cmd==='prev')audio.index--;
        if(d.cmd==='stop')audio.index=-1;
        if(d.cmd==='check')audio.revision++;
        data.player={...audio,title:tracks[audio.index]||'',count:tracks.length};
        if(audio.index>=0)Object.assign(data.live,{busy:true,card:1});
        if(d.cmd==='list')Object.assign(data.player,{start:d.start,tracks:tracks.slice(d.start,d.start+4)});
      }
      const line='device log\\n'+prefix+JSON.stringify(data)+'\\n';
      rx.enqueue(new TextEncoder().encode(line.slice(0,41)));
      rx.enqueue(new TextEncoder().encode(line.slice(41)));
    }})
  };
}}});
"""


def check(page):
    def navigate(view):
        page.click(f'nav [data-id="{view}"]')

    page.goto("https://pip.test/")
    assert page.input_value("#version") == "v1.1"
    assert page.is_disabled("#save") and page.is_disabled("#micGain")
    page.click("#configConnect")
    page.wait_for_selector("#dashboard")
    assert page.is_disabled("#connect")
    navigate("diagnostics")
    assert "0x3C" in page.inner_text("#inputs")
    for cmd in ("display", "mic", "speaker", "led"):
        page.click(f'#diagnostics [data-cmd="{cmd}"]')
    navigate("storage")
    page.click('[data-cmd="check"]')
    page.once("dialog", lambda dialog: dialog.accept())
    page.click('[data-cmd="prepare"]')
    assert "500 MiB" in page.inner_text("#cardInfo")
    page.wait_for_selector("#tracks button")
    assert page.locator("#tracks button").count() == 4
    page.click("#morePage")
    page.wait_for_selector('#tracks [data-index="4"]')
    assert "<b>Test</b>.mp3" in page.inner_text("#tracks") and not page.locator("#tracks b").count()
    page.click('#tracks [data-index="4"]')
    page.wait_for_function('document.querySelector("#playPause").textContent==="Pause"')
    assert page.is_disabled('[data-cmd="check"]')
    page.click("#playPause")
    assert page.inner_text("#playPause")=="Resume"
    page.click("#playPause")
    page.click('[data-player-action="next"]')
    assert page.inner_text("#nowPlaying").endswith("ZZZZ.wav")
    page.set_viewport_size({"width":320,"height":850})
    assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
    page.set_viewport_size({"width":1350,"height":900})
    page.click('[data-player-action="prev"]')
    page.click('[data-player-action="stop"]')
    page.click("#backPage")
    page.select_option("#style","2")
    page.select_option("#order","3")
    page.uncheck("#custom")
    page.locator("#gain").press("End")
    page.click("#applyAudio")
    page.wait_for_function('document.querySelector("#audioResult").textContent.startsWith("Saved")')
    assert page.evaluate("audio.gain===100 && audio.style===2 && audio.order===3 && audio.custom===0")
    assert page.inner_text("#saved")=="Current settings"
    navigate("petPage")
    page.get_by_role("button", name="Love",exact=True).click()
    assert page.evaluate("sent.some(x=>x.cmd==='cue'&&x.index===1)")
    print("PASS v1.3 library, safe file labels, transport, sound settings and Love cue")
    navigate("hardware")
    page.select_option("#pin11", "18")
    assert page.input_value("#pin17") == "12"
    assert page.is_disabled("#pin2")
    page.check("#confirm")
    page.fill("#micGain", "130")
    assert page.is_disabled("#save")
    navigate("assistant")
    page.fill("#name", "A1")
    page.check("#confirm")
    page.click("#save")
    assert not page.evaluate("sent.some(x=>x.cmd==='save')")
    page.fill("#name", "Blue Bell")
    page.check("#confirm")
    page.click("#save")
    page.wait_for_function('document.querySelector("#saved").textContent.startsWith("Saved")')
    saved = page.evaluate("sent.find(x=>x.cmd==='save')")
    assert saved["profile"]["name"] == "Blue Bell" and saved["profile"]["micGain"] == 130
    assert saved["config"][11] == 18 and saved["config"][17] == 12
    assert set(page.evaluate("sent.map(x=>x.cmd)")) >= {"display","speaker","mic","led","prepare","check"}
    navigate("dashboard")
    with page.expect_download() as transfer:
        page.click("#export")
    page.set_input_files("#load", transfer.value.path())
    page.wait_for_selector("#hardware")
    assert page.is_disabled("#save")
    page.once("dialog", lambda dialog: dialog.accept())
    page.click("#configDisconnect")
    page.wait_for_selector("#configConnect")
    assert page.is_enabled("#connect")
    print("PASS USB, diagnostics, folder request, import/export and settings readback")
    page.evaluate("hasPlayer=false")
    page.click("#configConnect")
    page.wait_for_selector("#configDisconnect")
    navigate("storage")
    assert page.is_hidden("#player") and page.is_visible("#singleSong")
    assert "START.WAV" in page.inner_text("#songInfo")
    page.click("#configDisconnect")
    page.wait_for_selector("#configConnect")
    navigate("hardware")
    print("PASS v1.2 Beta 2 controls")
    page.evaluate("legacyUsb=true")
    page.click("#configConnect")
    page.wait_for_selector("#configDisconnect")
    assert page.is_hidden("#micGain"),page.inner_text("#usbstatus")+" "+page.locator("#deviceInfo").text_content()
    page.select_option("#pin11", "12")
    page.check("#confirm")
    page.click("#save")
    page.wait_for_function('document.querySelector("#saved").textContent.startsWith("Saved")')
    assert "profile" not in page.evaluate("sent.filter(x=>x.cmd==='save').at(-1)")
    page.click("#configDisconnect")
    print("PASS Beta 1 protocol fallback and settings")
    for width in (320,390,800,1000,1366):
        page.set_viewport_size(dict(width=width, height=880))
        bad = page.evaluate("""()=>{
            const result=[];
            for(const b of document.querySelectorAll('nav button')){
                b.click();
                if(document.documentElement.scrollWidth>innerWidth)result.push(b.dataset.id);
            }
            return result;
        }""")
        assert not bad, (width, bad)
    print("PASS responsive navigation")


if __name__ == "__main__":
    with sync_playwright() as runner:
        browser = runner.chromium.launch(executable_path=shutil.which("chromium"), timeout=150000)
        page = browser.new_page(viewport={"width":1350,"height":900})
        page.set_default_timeout(90000)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.route("https://pip.test/**",lambda r:r.fulfill(path=SITE, content_type="text/html"))
        page.add_init_script(USB)
        check(page)
        assert not errors, errors
        browser.close()
