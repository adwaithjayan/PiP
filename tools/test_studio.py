"""Exercise the bundled editor with isolated Web Serial test doubles in Chromium."""
from pathlib import Path
import shutil
from playwright.sync_api import sync_playwright

SITE = Path(__file__).resolve().parents[1] / "flasher" / "out" / "index.html"
USB = """
window.sent=[];
window.beta2=false;
window.features={onboard:true,streaming:false,frames:-1,step:0,takeNote:""};

let settings={name:'Lumi',contrast:127,flip:0,address:0,micGain:100,volumeLimit:100,shake:9000,stroke:350,swipe:370,nap:90,effects:1,wake:65};
let config=Array.from({length:18},(_,i)=>i+1).concat([1,100,0,1,0,0,0,0,0,0]);
window.legacyUsb=false;
window.hasPlayer=true;
window.hasAlarms=true;
window.hasMusic=true;
window.onlineMode=false;
window.musicState={state:0,index:-1,seconds:0,paused:false,voice:true,order:0,titles:['','','','','','']};
window.schedule={minute:-1,zone:330,ring:-1,snoozed:-1,remaining:0,
  slots:Array.from({length:3},()=>({enabled:0,minute:420,days:127,source:0,track:''}))};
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
      if(hasAlarms&&hasPlayer&&!legacyUsb){
        data.version='1.4.0-beta.1';
        if(d.cmd==='alarmSave'){
          const a=schedule.slots[d.slot];
          for(const k of ['minute','enabled','days','source'])a[k]=d[k];
          a.track=d.source===2?(tracks[d.index]||a.track):'';
        }
        if(d.cmd==='sync')schedule.minute=450;
        if(d.cmd==='alarmTest')schedule.ring=d.slot;
        if(d.cmd==='snooze'){schedule.snoozed=schedule.ring;schedule.ring=-1;schedule.remaining=300;}
        if(d.cmd==='cancelSnooze')schedule.snoozed=-1;
        if(d.cmd==='dismiss')schedule.ring=-1;
        data.alarms=schedule;
      }
      if(hasMusic&&hasAlarms&&hasPlayer&&!legacyUsb){
        data.version='1.5.0-beta.1';
        if(beta2){
          data.version='1.5.0-beta.2';
          if(d.cmd==='switches')Object.assign(features,{streaming:!!d.streaming,onboard:!!d.onboard});
          if(d.cmd==='online')onlineMode=true;
          if(d.cmd==='train')features.step=1;
          if(d.cmd==='record')features.frames=42;
          if(d.cmd==='cancelTeach'){features.step=0;features.frames=-1;}
          if(window.beta3){
            data.version='1.5.0-beta.3';
            if(d.cmd==='micMode')Object.assign(features,{manual:!!d.manual,filter:!!d.filter,micPending:true});
            Object.assign(data,{manual:false,filter:true,manualActive:false});
            Object.assign(data.live,{samples:320,clipping:4,external:true,strip:0x1000000});
          }
          if(window.beta4){
            data.version='1.5.0-beta.4';
            Object.assign(data.alarms,{once:450,timer:600});
          }
          Object.assign(data,features);
        }
        data.local=!onlineMode;data.ready=onlineMode;
        if(d.cmd==='streamSave')musicState.titles[d.slot]=d.title;
        if(d.cmd==='streamErase')musicState.titles[d.slot]='';
        if(d.cmd==='streamOptions')Object.assign(musicState,{voice:!!d.voice,order:d.order});
        if(d.cmd==='streamPlay')Object.assign(musicState,{state:2,index:d.slot===6?0:d.slot,seconds:75});
        if(d.cmd==='streamPause')musicState.paused=!musicState.paused;
        if(d.cmd==='streamNext')musicState.index=1;
        if(d.cmd==='streamPrev')musicState.index=0;
        if(d.cmd==='streamStop')Object.assign(musicState,{state:0,index:-1,paused:false});
        if(musicState.state===2)data.live.busy=true;
        data.stream=musicState;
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
    assert page.input_value("#version") == "v1.5.0"
    assert page.inner_text('#channel') == 'Stable'
    assert page.locator('#releaseList .releaseRow b').all_text_contents()==['v1.5.0','v1.0','v0.5']
    tags=page.locator('#version option').evaluate_all('list => list.map(x=>x.value)')
    assert tags==['v1.5.0','v1.0.0','v0.5.0']
    assert 'beta' not in page.inner_text('#releaseList').lower()
    assert 'saved changes' in page.text_content('#wireInfo')
    for versions,tag in [(['v0.5','v0.5.0'],'v0.5.0'),(['v1.0','v1.1','v1.0.0'],'v1.0.0'),
                         (['v1.5.0','v1.5.0-beta.4'],'v1.5.0')]:
        for version in versions:
            page.goto('https://pip.test/?version='+version)
            assert page.input_value('#version')==tag
            assert page.get_attribute('#binLink','href').endswith('/'+tag+'/Pip-S3-Zero.bin')
            assert page.get_attribute('#notes','href').endswith('/tag/'+tag)
            assert page.is_visible('#releaseNotice')==(version in ['v1.0','v1.1','v1.5.0-beta.4'])
            assert ('Fixed wiring' in page.text_content('#wireInfo'))==(tag!='v1.5.0')
    page.goto("https://pip.test/")
    print("PASS stable default, original and RGB names, historical links, current wiring and release assets")
    assert page.is_disabled("#save") and page.is_disabled("#micGain")
    page.click("#configConnect")
    page.wait_for_selector("#dashboard")
    assert page.is_disabled("#connect")
    navigate("musicPage")
    assert page.is_disabled("#streamPlayPause")
    page.fill("#streamName","Test recording")
    page.fill("#streamURL","http://audio.example/test.mp3")
    page.click("#storeTrack")
    assert not page.evaluate("sent.some(x=>x.cmd==='streamSave')")
    page.fill("#streamURL","https://audio.example/test.mp3?file=private")
    page.click("#storeTrack")
    page.wait_for_selector("#streamTracks .streamRow")
    assert page.input_value("#streamURL")=="" and page.input_value("#streamSlot")=="1"
    page.fill("#streamName","R"*36)
    page.fill("#streamURL","https://audio.example/dawn.wav")
    page.click("#storeTrack")
    page.wait_for_selector('#streamTracks [data-slot="1"]')
    assert page.is_disabled("#streamPlayPause")
    page.evaluate("onlineMode=true")
    page.wait_for_selector("#streamPlayPause:enabled")
    page.click("#streamPlayPause")
    page.wait_for_function('document.querySelector("#elapsed").textContent==="1:15"')
    assert page.inner_text("#streamTitle")=="Test recording"
    assert page.is_disabled("#storeTrack")
    page.click("#streamPlayPause")
    assert page.inner_text("#streamPlayPause")=="Resume"
    page.click("#streamPlayPause")
    page.click("#streamNext")
    assert page.inner_text("#streamTitle")=="R"*36
    page.set_viewport_size({"width":320,"height":850})
    assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
    page.set_viewport_size({"width":1350,"height":900})
    page.click("#streamPrev")
    assert page.inner_text("#streamTitle")=="Test recording"
    page.click("#streamStop")
    page.select_option("#streamOrder","3")
    page.uncheck("#streamVoice")
    page.click("#applyStream")
    page.wait_for_function('document.querySelector("#streamResult").textContent.includes("saved")')
    assert page.evaluate("musicState.order===3 && !musicState.voice")
    page.once("dialog",lambda dialog:dialog.accept())
    page.click('#streamTracks [data-slot="1"] button:last-child')
    page.wait_for_selector('#streamTracks [data-slot="1"]',state="detached")
    page.evaluate("onlineMode=false")
    page.wait_for_selector("#streamPlayPause:disabled")
    print("PASS v1.5 HTTPS link validation, USB playlist, controls, preferences, mobile layout and removal")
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
    navigate("alarmPage")
    assert "Clock unset" in page.inner_text("#timeNote")
    page.click('#alarmPage [data-cmd="sync"]')
    assert "07:30" in page.inner_text("#deviceTime") and "+05:30" in page.inner_text("#deviceTime")
    page.click('#alarm0 .pickTrack')
    page.check("#alarm0 .enabled")
    page.fill("#alarm0 .ringTime","08:17")
    page.uncheck("#alarm0 .days label:nth-child(6) input")
    page.uncheck("#alarm0 .days label:nth-child(7) input")
    assert page.is_disabled("#alarm0 .tryAlarm")
    page.click("#alarm0 .saveAlarm")
    page.wait_for_function('document.querySelector("#alarm0 .alarmResult").textContent==="Saved and enabled"')
    assert page.evaluate("schedule.slots[0].minute===497 && schedule.slots[0].days===31 && schedule.slots[0].track==='Z'.repeat(108)+'.wav'")
    assert page.evaluate("sent.find(x=>x.cmd==='alarmSave').index===5 && !sent.some(x=>x.cmd==='save')")
    page.set_viewport_size({"width":320,"height":850})
    assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
    page.set_viewport_size({"width":1350,"height":900})
    navigate("storage")
    page.set_viewport_size({"width":320,"height":850})
    assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
    page.set_viewport_size({"width":1350,"height":900})
    page.click('[data-player-action="prev"]')
    page.click('[data-player-action="stop"]')
    navigate("alarmPage")
    page.click("#alarm0 .tryAlarm")
    page.wait_for_selector("#snooze")
    page.click("#snooze")
    page.wait_for_selector("#cancelSnooze")
    assert "5:00" in page.inner_text("#alarmStatus")
    page.click("#cancelSnooze")
    page.wait_for_selector("#alarmAlert",state="hidden")
    page.select_option("#alarm2 .ringSource","1")
    page.click("#alarm2 .saveAlarm")
    page.wait_for_selector("#alarm2 .tryAlarm:enabled")
    page.click("#alarm2 .tryAlarm")
    page.click("#dismiss")
    page.wait_for_selector("#alarmAlert",state="hidden")
    print("PASS v1.4 USB clock, weekdays, alarm song, snooze and dismiss")
    navigate("storage")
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
    assert b"audio.example" not in transfer.value.path().read_bytes()
    page.set_input_files("#load", transfer.value.path())
    page.wait_for_selector("#hardware")
    assert page.is_disabled("#save")
    page.once("dialog", lambda dialog: dialog.accept())
    page.click("#configDisconnect")
    page.wait_for_selector("#configConnect")
    assert page.is_enabled("#connect")
    print("PASS USB, diagnostics, folder request, import/export and settings readback")
    page.evaluate("hasMusic=false")
    page.click("#configConnect")
    page.wait_for_selector("#configDisconnect")
    navigate("musicPage")
    assert page.is_hidden("#streamControls") and page.is_visible("#streamNeeded")
    navigate("alarmPage")
    assert page.is_visible("#alarms")
    page.click("#configDisconnect")
    page.wait_for_selector("#configConnect")
    print("PASS v1.4 fallback and playlist link exclusion from profile export")
    page.evaluate("hasAlarms=false")
    page.click("#configConnect")
    page.wait_for_selector("#configDisconnect")
    navigate("alarmPage")
    assert page.is_hidden("#alarms") and page.is_visible("#alarmNeeded")
    navigate("storage")
    assert page.is_visible("#player")
    page.click("#configDisconnect")
    page.wait_for_selector("#configConnect")
    print("PASS v1.3 fallback")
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


def beta4(page):
    import json
    page.goto('https://pip.test/?view=ai')
    assert page.is_visible('#installPage') and not page.locator('#aiPage,[data-go=aiPage]').count()
    assert 'AI settings' not in page.inner_text('nav')
    page.goto('https://pip.test/?view=music')
    assert page.is_visible('#playlistEditor') and page.is_hidden('#deviceNote')
    page.set_viewport_size({'width':320,'height':800})
    page.click('#hostHelp summary')
    page.fill('#hostProject','https://exampleproject.supabase.co')
    page.set_input_files('#hostFiles',[
        dict(name='morning rain.mp3',mimeType='audio/mpeg',buffer=b''),
        dict(name='test.wav',mimeType='audio/wav',buffer=b'')])
    base='https://exampleproject.supabase.co/storage/v1/object/public/pip-music/'
    assert page.input_value('#draft-url-0')==base+'morning%20rain.mp3'
    assert page.input_value('#draft-title-1')=='test'
    assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
    assert not page.evaluate('sent.length')
    for url in ['https://open.spotify.com/track/123','https://youtu.be/example',
                'http://audio.example/test.wav','https://x:y@audio.example/test.wav']:
        page.fill('#draft-url-1',url)
        page.click('#exportPlaylist')
        assert page.locator('#playlistResult.error').count()
    page.fill('#draft-url-1',base+'test.wav')
    with page.expect_download() as transfer:
        page.click('#exportPlaylist')
    file=transfer.value.path()
    assert len(json.loads(file.read_text())['tracks'])==2
    page.reload()
    assert not page.input_value('#draft-url-0')
    page.set_input_files('#playlistFile',file)
    page.wait_for_function("document.getElementById('draft-title-1').value==='test'")
    assert page.is_disabled('#writePlaylist')
    page.set_viewport_size({'width':1350,'height':900})
    page.evaluate("beta2=true;window.beta3=true;window.beta4=true;musicState.titles[1]='old';musicState.titles[4]='keep'")
    page.click('#configConnect')
    page.wait_for_selector('#writePlaylist:enabled')
    page.once('dialog',lambda d:d.dismiss())
    page.click('#writePlaylist')
    assert not page.evaluate("sent.some(x=>x.cmd==='streamSave')")
    page.once('dialog',lambda d:d.accept())
    page.click('#writePlaylist')
    page.wait_for_function("document.getElementById('playlistResult').textContent.includes('Saved 2')")
    assert page.evaluate("sent.filter(x=>x.cmd==='streamSave').map(x=>x.slot)")==[0,1]
    assert page.evaluate("musicState.titles[4]")== 'keep'
    page.click('nav [data-id="alarmPage"]')
    assert '07:30' in page.inner_text('#voiceDue') and '10:00' in page.inner_text('#voiceDue')
    page.click('nav [data-id="dashboard"]')
    assert 'Custom wake phrase' in page.inner_text('#metrics')
    assert 'Not trained' in page.inner_text('#metrics')
    page.evaluate("features.trained=true")
    page.wait_for_function("document.querySelector('#metrics').textContent.includes('Trained')")
    page.evaluate('features.manualActive=true')
    page.wait_for_function("document.querySelector('#metrics').textContent.includes('Paused')")
    page.click('#configDisconnect')
    page.wait_for_selector('#configConnect')
    print('PASS removed account editor, wake status, voice schedule, free-host links, mobile playlist drafts and selective USB transfer')


def beta3(page):
    page.goto("https://pip.test/")
    page.evaluate("beta2=true;window.beta3=true")
    page.click("#configConnect")
    page.wait_for_selector("#dashboard")
    page.click('nav [data-id="hardware"]')
    assert page.input_value('#noiseFilter')=='1'
    page.select_option('#listenMode','1')
    page.select_option('#noiseFilter','0')
    page.click('#saveListening')
    page.wait_for_function("sent.some(d=>d.cmd==='micMode'&&d.manual===1&&d.filter===0)")
    page.wait_for_function("document.getElementById('micSaved').textContent.includes('Restart')")
    page.click('nav [data-id="diagnostics"]')
    assert '4 clipped' in page.inner_text('#clipNote')
    page.click('nav [data-id="lighting"]')
    page.fill('#stripPicker','#aa33bb')
    page.click('[data-tint=custom]')
    page.wait_for_function("sent.some(d=>d.cmd==='strip'&&d.color==='#aa33bb')")
    page.click('[data-tint=follow]')
    page.wait_for_function("sent.some(d=>d.cmd==='strip'&&d.color==='follow')")
    print('PASS listening settings, clipping and external-only colour requests')


def beta2(page):
    page.goto("https://pip.test/")
    page.evaluate("beta2=true")
    page.click("#configConnect")
    page.wait_for_selector("#dashboard")
    page.fill("#networkName","My Wi-Fi")
    page.fill("#networkKey","bad")
    page.click("#networkSave")
    assert not page.evaluate("sent.some(d=>d.cmd==='wifi')")
    page.fill("#networkKey","sample key!")
    page.click("#networkSave")
    page.wait_for_function('document.querySelector("#networkKey").value===""')
    assert page.evaluate("sent.find(d=>d.cmd==='wifi').passHex")=="sample key!".encode().hex()
    with page.expect_download() as transfer:
        page.click("#export")
    out=transfer.value.path().read_bytes()
    assert b"sample key!" not in out and "sample key!".encode().hex().encode() not in out
    page.click('[data-cmd="online"]')
    page.wait_for_selector('[data-cmd="setup"]:enabled')
    page.click('nav [data-id="assistant"]')
    page.click('[data-cmd="train"]')
    page.click('[data-cmd="record"]')
    page.wait_for_function('document.querySelector("#wakeInfo").textContent.includes("Recording")')
    page.click('[data-cmd="cancelTeach"]')
    page.click('nav [data-id="lighting"]')
    page.uncheck('#onboardLight')
    page.wait_for_function("!features.onboard")
    page.click('nav [data-id="musicPage"]')
    page.check('#streamAllowed')
    page.wait_for_function("features.streaming")
    assert not page.evaluate("features.onboard")
    page.click('nav [data-id="hardware"]')
    page.select_option('#pin17','44')
    assert not page.locator('#pin11 option[value="44"],#pin17 option[value="43"]').count()
    page.select_option('#pin17','12')
    assert page.input_value('#pin11')=='18'
    page.select_option('#pin17','44')
    page.check('#confirm')
    page.click('#save')
    page.wait_for_function('document.querySelector("#saved").textContent.startsWith("Saved")')
    assert page.evaluate("sent.find(x=>x.cmd==='save').config[17]")==44
    page.click('#configDisconnect')
    page.wait_for_selector('#configConnect')
    page.reload()
    page.click('#configConnect')
    page.wait_for_selector('#configDisconnect')
    assert page.is_hidden('#networkSave') and not page.locator('#pin17 option[value="44"]').count()
    print("PASS Beta 2 Wi-Fi validation and privacy, training, switches, RX swaps and Beta 1 fallback")


def mobile(page):
    import json
    url="http://192.168.4.1/"
    root=SITE.parents[2]/'firmware/portal/wifi_configuration.html'
    cfg=dict(schema=2,config=list(range(1,19))+[1,100,0,0,0,0,0,0,0,0],
             profile=dict(name='PiP',contrast=127,nap=90,volumeLimit=80,effects=1),
             onboard=True,streaming=False,pending=False,manual=False,filter=True)
    sent=[]
    def handle(r):
        if r.request.url==url:
            return r.fulfill(path=root,content_type="text/html")
        if r.request.url==url+"scan":
            return r.fulfill(json={"aps":[{"ssid":"Example"}]})
        assert r.request.url==url+"pip" and r.request.headers.get("x-pip")=="settings"
        d=r.request.post_data_json
        sent.append(d)
        if d['cmd']=='save':
            cfg.update(profile=d['profile'],config=d['config'])
        r.fulfill(json=dict(result='ok',**cfg))
    page.route(url+"**",handle)
    page.set_viewport_size({"width":340,"height":740})
    page.goto(url)
    page.click('#phone summary')
    page.fill('#nick','Lumi')
    page.check('#manual')
    page.fill('#micGain','80')
    page.click('details:has(#tint) summary')
    page.fill('#tint','#1155bb')
    page.click('#tintApply')
    page.wait_for_function("document.querySelector('#lampNote').textContent.includes('updated')")
    assert sent[-1]==dict(cmd='strip', color='#1155bb')
    page.check('#streams')
    page.fill('#zone','330')
    assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
    page.click('#prefs button')
    page.wait_for_function('document.querySelector("#result").textContent.startsWith("Saved.")')
    assert sent[-1]['streaming']==1 and cfg['profile']['name']=='Lumi' and cfg['config'][23]==330
    assert cfg['profile']['micGain']==80
    assert any(x['cmd']=='micMode' and x['manual']==1 and x['filter']==1 for x in sent)
    assert cfg['config'][:18]==list(range(1,19))
    print("PASS phone portal profile, pin preservation and playback switches")


if __name__ == "__main__":
    with sync_playwright() as runner:
        browser = runner.chromium.launch(executable_path=shutil.which("chromium"), timeout=150000)
        page = browser.new_page(viewport={"width":1350,"height":900})
        page.set_default_timeout(90000)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.route("https://pip.test/**",lambda r:r.fulfill(path=SITE, content_type="text/html"))
        page.add_init_script(USB)
        beta4(page)
        beta3(page)
        beta2(page)
        check(page)
        mobile(page)
        assert not errors, errors
        browser.close()
