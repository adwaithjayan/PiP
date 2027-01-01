"""Exercise the bundled editor with isolated Web Serial test doubles in Chromium."""
from pathlib import Path
import shutil
from playwright.sync_api import sync_playwright

SITE = Path(__file__).resolve().parents[1] / "flasher" / "out" / "index.html"
USB = """
window.sent=[];
window.imuReady=true;
window.gestures={slot:-1,takes:0,mask:0,paused:false,status:'IDLE',match:-1};
window.rhythms={...window.gestures};
window.automatic=true;
window.life={enabled:true,energy:76,bond:36,favorite:'Taps',mood:'Playful',routine:'Morning',soundPlay:false,listening:false};
window.commands={mask:0,slot:-1,takes:0,busy:false,status:'IDLE'};
window.features={onboard:true,streaming:false,};

let settings={name:'Lumi',contrast:127,flip:0,address:0,micGain:100,volumeLimit:100,shake:9000,stroke:350,swipe:370,nap:90,effects:1,wake:65};
let config=Array.from({length:18},(_,i)=>i+1).concat([1,100,0,1,0,0,0,0,0,0]);
window.onlineMode=false;
window.musicState={state:0,index:-1,seconds:0,paused:false,order:0,titles:['','','','','','']};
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
      const prefix='@PIP ';
      const msg=new TextDecoder().decode(b).trim();
      if(!msg.startsWith(prefix))return;
      const d=JSON.parse(msg.slice(prefix.length));
      sent.push(d);
      if(d.cmd==='save'){
        config=d.config;
        settings=d.profile;
      }

      const data={result:d.cmd==='save'?'saved':'ok',schema:2,id:d.id,version:'2.0.0-alpha.5',
        device:'pip-s3-zero',profile:settings,config,
        live:{sd:true,card:5,free:500,total:900,imu:window.imuReady,oled:60,delta:117,external:true,strip:0x1000000,psram:90000,heap:100000}};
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
        if(data.version==='2.0.0-alpha.5'){
          if(d.cmd==='personality')life.enabled=!!d.enabled;
          if(d.cmd==='allowSoundPlay')life.soundPlay=!!d.enabled;
          if(d.cmd==='resetPersonality')Object.assign(life,{energy:100,bond:0,favorite:'None'});
          data.personality=life;
        }
        if(['2.0.0-alpha.4','2.0.0-alpha.5'].includes(data.version)){
          if(d.cmd==='autoTouch')automatic=!!d.enabled;
          if(d.cmd==='rhythmTeach')Object.assign(rhythms,{slot:d.slot,takes:0,status:'TOUCH TWICE'});
          if(d.cmd==='rhythmCancel')Object.assign(rhythms,{slot:-1,status:'CANCELLED',takes:0});
          if(d.cmd==='rhythmForget')rhythms.mask&=~(1<<d.slot);
          if(d.cmd==='rhythmPause')rhythms.paused=true;
          if(d.cmd==='rhythmResume')rhythms.paused=false;
          data.rhythms=rhythms;
          data.autoTouch=automatic;
        }
        if(['2.0.0-alpha.3','2.0.0-alpha.4','2.0.0-alpha.5'].includes(data.version)){
          if(d.cmd==='motionTeach')Object.assign(gestures,{slot:d.slot,takes:0,status:'HOLD STILL'});
          if(d.cmd==='motionCancel')Object.assign(gestures,{slot:-1,status:'CANCELLED',takes:0});
          if(d.cmd==='motionForget')gestures.mask&=~(1<<d.slot);
          if(d.cmd==='motionPause')gestures.paused=true;
          if(d.cmd==='motionResume')gestures.paused=false;
          data.gestures=gestures;
        }
        if (['2.0.0-alpha.2','2.0.0-alpha.3','2.0.0-alpha.4','2.0.0-alpha.5'].includes(data.version)) {
          if (d.cmd==='voiceTeach') Object.assign(commands,{slot:d.slot,takes:0,status:'PRESS ACTION'});
          if (d.cmd==='voiceCancel') Object.assign(commands,{slot:-1,status:'CANCELLED'});
          if (d.cmd==='voiceForget') commands.mask&=~(1<<d.slot);
          data.voice=commands;
        }
          if(d.cmd==='switches')Object.assign(features,{streaming:!!d.streaming,onboard:!!d.onboard});
          if(d.cmd==='online')onlineMode=true;

        Object.assign(data,features);
        data.local=!onlineMode;data.ready=onlineMode;
        if(d.cmd==='streamSave')musicState.titles[d.slot]=d.title;
        if(d.cmd==='streamErase')musicState.titles[d.slot]='';
        if(d.cmd==='streamOptions')Object.assign(musicState,{order:d.order});
        if(d.cmd==='streamPlay')Object.assign(musicState,{state:2,index:d.slot===6?0:d.slot,seconds:75});
        if(d.cmd==='streamPause')musicState.paused=!musicState.paused;
        if(d.cmd==='streamNext')musicState.index=1;
        if(d.cmd==='streamPrev')musicState.index=0;
        if(d.cmd==='streamStop')Object.assign(musicState,{state:0,index:-1,paused:false});
        if(musicState.state===2)data.live.busy=true;
                data.stream=musicState;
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


    page.goto('https://pip.test/')
    assert page.input_value('#version')=='v2.0.0-alpha.5'
    assert page.locator('#version option').count()==1
    assert not page.locator('[data-id=assistant],[data-cmd=mic],[data-cmd=train],#streamVoice').count()
    assert page.is_disabled('#save')
    page.click('#configConnect')
    page.wait_for_selector('#dashboard')
    page.click('nav [data-id="petPage"]')
    assert page.is_visible('#gestureTraining')
    desktop=page.viewport_size
    for width in (320,390,740):
        page.set_viewport_size({'width':width,'height':880})
        assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
    page.set_viewport_size(desktop)
    assert page.is_visible('#petLife')
    assert page.inner_text('#lifeMood')=='Playful' and 'Taps' in page.inner_text('#lifeSummary')
    assert page.inner_text('#energyValue')=='76%' and page.inner_text('#bondValue')=='36%'
    assert page.get_attribute('#allowSoundPlay','aria-pressed')=='false'
    page.click('#allowSoundPlay')
    page.wait_for_function("life.soundPlay && document.querySelector('#soundActivity').textContent.includes('Triple-press')")
    assert page.evaluate('!life.listening')
    page.evaluate('life.listening=true')
    page.wait_for_function("document.querySelector('#soundActivity').textContent.includes('Mic active')")
    page.evaluate('life.listening=false')
    page.click('#lifeSwitch')
    page.wait_for_function("!life.enabled && document.querySelector('#soundActivity').textContent.includes('Turn on')")
    page.click('#lifeSwitch')
    page.click('#allowSoundPlay')
    page.wait_for_function("life.enabled && !life.soundPlay")
    page.click('#lifeReset')
    page.wait_for_function("document.querySelector('#energyValue').textContent==='100%' && document.querySelector('#bondValue').textContent==='0%'")
    assert page.is_disabled('#save')
    assert page.evaluate("sent.filter(x=>!['read','list'].includes(x.cmd)).map(x=>x.cmd)")==['allowSoundPlay','personality','personality','allowSoundPlay','resetPersonality']
    print('PASS mood, memory reset, live meters, sound permission and physical start instruction')
    page.evaluate("imuReady=false")
    page.wait_for_function("document.querySelector('#motionState').textContent.includes('not detected')")
    assert page.is_disabled('button[aria-label="Teach Dance"]')
    assert page.is_visible('#rhythmTraining')
    assert page.get_attribute('#autoTouch','aria-pressed')=='true'
    page.click('#autoTouch')
    page.wait_for_function("!automatic && document.querySelector('#autoTouch').getAttribute('aria-pressed')==='false'")
    page.click('button[aria-label="Teach Giggle"]')
    page.wait_for_function("rhythms.slot===0 && document.querySelector('#rhythmState').textContent.includes('Giggle')")
    assert page.is_disabled('button[aria-label="Teach Show clock"]')
    page.evaluate("Object.assign(rhythms,{takes:2,status:'TOUCH TWICE'})")
    page.wait_for_selector('#rhythmProgress i.accepted')
    assert page.locator('#rhythmProgress i.accepted').count()==2
    page.click('#cancelRhythm')
    page.wait_for_function('rhythms.slot===-1')
    page.click('button[aria-label="Teach Nuzzle"]')
    page.wait_for_function('rhythms.slot===1')
    page.evaluate("Object.assign(rhythms,{slot:-1,takes:0,mask:2,status:'SAVED'})")
    page.click('#pauseRhythms')
    page.wait_for_function('rhythms.paused')
    assert page.is_disabled('button[aria-label="Teach Drowse"]')
    page.click('#autoTouch')
    page.wait_for_function('automatic && rhythms.paused')
    page.click('#pauseRhythms')
    page.wait_for_function('!rhythms.paused')
    page.evaluate("Object.assign(rhythms,{match:1,status:'MATCHED'})")
    page.wait_for_function("document.querySelector('#rhythmState').textContent==='Recognized Nuzzle'")
    page.click('button[aria-label="Forget Nuzzle"]')
    page.wait_for_function('!rhythms.mask')
    assert page.evaluate("sent.filter(x=>x.cmd==='autoTouch').map(x=>x.enabled)")==[0,1]
    assert page.is_disabled('#save')
    print('PASS touch training without an IMU, progress, cancellation, recognition, pause, resume, forget and separate automatic switch')
    page.evaluate("imuReady=true")
    page.click('button[aria-label="Teach Dance"]')
    page.wait_for_function("gestures.slot===1 && document.querySelector('#motionState').textContent.includes('Dance')")
    assert page.is_disabled('button[aria-label="Teach Show clock"]')
    assert page.is_disabled('button[aria-label="Teach Drowse"]')
    page.evaluate("Object.assign(gestures,{takes:2,status:'TILT NOW'})")
    page.wait_for_selector('#motionProgress i.accepted')
    assert page.locator('#motionProgress i.accepted').count()==2
    page.click('#cancelGesture')
    page.wait_for_function("gestures.slot===-1")
    page.click('button[aria-label="Teach Peekaboo"]')
    page.wait_for_function("gestures.slot===0")
    page.evaluate("Object.assign(gestures,{slot:-1,mask:1,takes:0,status:'SAVED'})")
    page.click('#pauseGestures')
    page.wait_for_function('gestures.paused')
    assert page.is_disabled('button[aria-label="Teach Kiss"]')
    page.click('#pauseGestures')
    page.wait_for_function('!gestures.paused')
    page.evaluate("Object.assign(gestures,{match:0,status:'MATCHED'})")
    page.wait_for_function("document.querySelector('#motionState').textContent==='Recognized Peekaboo'")
    page.click('button[aria-label="Forget Peekaboo"]')
    page.wait_for_function('!gestures.mask')
    assert page.evaluate("sent.filter(x=>x.cmd.startsWith('motion')).map(x=>x.cmd)")==['motionTeach','motionCancel','motionTeach','motionPause','motionResume','motionForget']
    assert page.is_disabled('#save')
    print('PASS gesture enrollment, progress, cancellation, recognition, pause, resume and forgetting')
    page.click('button[aria-label="Teach Show clock"]')
    page.wait_for_function("document.querySelector('#commandState').textContent.includes('PRESS ACTION')")
    page.click('#cancelTeach')
    page.wait_for_function("commands.slot===-1")
    page.evaluate("Object.assign(commands,{mask:1,status:'SAVED'})")
    page.click('button[aria-label="Forget Show clock"]')
    page.wait_for_function("commands.mask===0")
    assert page.evaluate("sent.filter(x=>x.cmd.startsWith('voice')).map(x=>x.cmd)")==['voiceTeach','voiceCancel','voiceForget']
    print('PASS offline command training, cancellation and forgetting without USB recording')
    page.click('nav [data-id="dashboard"]')
    page.fill('#networkName','Home')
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
    assert b"sample key!" not in out and b"73616d706c65206b657921" not in out

    navigate("musicPage")
    page.check("#streamAllowed")
    page.wait_for_function("features.streaming===true")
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
    page.click("#applyStream")
    page.wait_for_function('document.querySelector("#streamResult").textContent.includes("saved")')
    assert page.evaluate("musicState.order===3")
    page.click('#streamTracks [data-slot="1"] button:last-child')
    page.wait_for_selector('#streamTracks [data-slot="1"]',state="detached")
    page.evaluate("onlineMode=false")
    page.wait_for_selector("#streamPlayPause:disabled")
    print("PASS HTTPS link validation, USB playlist, controls, preferences, mobile layout and removal")
    navigate("diagnostics")
    assert "0x3C" in page.inner_text("#inputs")
    for cmd in ("display", "speaker", "led"):
        page.click(f'#diagnostics [data-cmd="{cmd}"]')
    navigate("storage")
    page.click('[data-cmd="check"]')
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
    print("PASS USB clock, weekdays, alarm song, snooze and dismiss")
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
    page.click('#cues button:text-is("Purr")')
    page.wait_for_function("sent.some(x=>x.cmd==='cue'&&x.index===9)")
    print("PASS library, safe file labels, transport, sound settings and Love cue")
    navigate("hardware")
    page.select_option("#pin11", "18")

    assert page.input_value('#pin17') == '12'
    navigate('petPage')
    page.fill('#name','Pip')
    page.check('#confirm')
    page.click('#save')
    page.wait_for_function("sent.some(d=>d.cmd==='save' && d.profile.name==='Pip' && d.config[11]===18)")
    assert not page.evaluate("sent.some(x=>['mic','micMode','train','record'].includes(x.cmd))")
    assert not page.evaluate("document.querySelector('nav').innerText.includes('Assistant')")
    print('PASS Wi-Fi, USB profile and pin swap without remote microphone capture')

def mobile(page):
    import json
    url="http://192.168.4.1/"
    root=SITE.parents[2]/'firmware/portal/wifi_configuration.html'
    cfg=dict(schema=2,config=list(range(1,19))+[1,100,0,0,0,0,0,0,0,0],
             profile=dict(name='PiP',contrast=127,nap=90,volumeLimit=80,effects=1),
             onboard=True,streaming=False,pending=False)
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
    assert cfg['config'][:18]==list(range(1,19))
    print("PASS phone portal profile, pin preservation and playback switches")



    page.fill('#ssid','Home')
    page.fill('#pass','password123')
    page.click('#go')
    page.wait_for_function("document.querySelector('#status').textContent.startsWith('Saved')")
    assert sent[-1]==dict(cmd='wifi',ssidHex=b'Home'.hex(),passHex=b'password123'.hex())
    assert page.input_value('#pass')==''
    print('PASS temporary hotspot Wi-Fi configuration')

if __name__ == "__main__":
    with sync_playwright() as runner:
        browser=runner.chromium.launch(executable_path=shutil.which('chromium'))
        page=browser.new_page(viewport=dict(width=1350,height=900))
        page.set_default_timeout(6000)
        errors=[]
        page.on('pageerror',lambda e:(print(e),errors.append(str(e))))
        page.add_init_script(USB)
        page.route("https://pip.test/**",lambda r:r.fulfill(path=SITE, content_type="text/html"))
        page.on("dialog",lambda d:d.accept())
        check(page)
        mobile(page)
        assert not errors, errors
        browser.close()
