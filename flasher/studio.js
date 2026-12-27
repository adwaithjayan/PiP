// Web Serial talks only to an application that answers the PiP handshake.
// The bootloader connection is always closed before opening this session.
const defaults = Array.from({length:18}, (_,i)=>i+1).concat([1,100,0,0,0,0,0,0,0,0]);
const pinNames = ['Talk','Mic WS','Mic SCK','Mic SD','Amp DIN','Amp BCLK','Amp LRC','I²C SDA','I²C SCL','Vol +','Vol −','Touch A','Case LED','SD SCK','SD MOSI','SD MISO','SD CS','Touch B'];
const fieldNames=['pixels','brightness','extra','sd','second','zone','weather','lat','lon','startpage'];
const pinSelects = pinNames.map((label,i)=>{
  const item=document.createElement('label');
  item.textContent=label;
  const select=document.createElement('select');
  select.id='pin'+i;
  for(let p=1;p<=18;p++)if((i===2)===(p===3))select.add(new Option('GPIO '+p,p));
  select.disabled=i===2;
  item.append(select);
  $('pinlist').append(item);
  select.onchange=()=>{
    const original=Number(select.dataset.value);
    const other=pinSelects.find(s=>s!==select&&s.value===select.value);
    if(other){
      other.value=String(original);
      other.dataset.value=other.value;
      note('Swapped '+label+' and '+pinNames[pinSelects.indexOf(other)]+'. Check the new wiring before saving.');
    }
    select.dataset.value=select.value;
    markDirty();
  };
  return select;
});
function note(value,fail=false){
  $('usbstatus').textContent=value;
  $('usbstatus').className=fail?'error':'';
}
function markDirty(){
  $('saved').textContent='Unsaved changes';
  $('confirm').checked=false;
  $('save').disabled=true;
}
function loadLayout(config){
  if(!Array.isArray(config)||config.length!==28) throw Error('Unexpected firmware configuration.');
  pinSelects.forEach((s,i)=>{s.value=String(config[i]);s.dataset.value=s.value;});
  fieldNames.forEach((id,i)=>{
    const v=config[18+i],f=$(id);
    if(f.type==='checkbox')f.checked=!!v;
    else f.value=['lat','lon'].includes(id)?v/100:v;
  });
  $('confirm').checked=false;
  $('save').disabled=true;
  $('saved').textContent='Active settings';
}
function values(){
  if(!$('form').reportValidity())throw Error('Complete all settings first.');
  const pin=pinSelects.map(s=>Number(s.value));
  if(new Set(pin).size!==18||pin[2]!==3)throw Error('Duplicate or reserved GPIO.');
  const opts=fieldNames.map(id=>{
    const f=$(id);
    if(f.type==='checkbox')return Number(f.checked);
    return Math.round(Number(f.value)*(['lat','lon'].includes(id)?100:1));
  });
  return pin.concat(opts);
}
let port=null, off=false, readStream,writer,exchange,task,timeout,trainTimer;
function connected(){
  $('configConnect').hidden=!!port;
  $('configDisconnect').hidden=!port;
  $('form').hidden=!port;
  $('connect').disabled=!!port||busy||!available;
  $('localFile').disabled=!!port||!!loader||busy||!available;
  $('configConnect').disabled=!!loader||busy||!available;
  $('connection').textContent=port?'USB connected':'USB offline';
}
async function shutdown(){
  off=true;
  clearInterval(trainTimer);
  clearTimeout(timeout);
  if(exchange){exchange.reject(new Error('USB disconnected.'));exchange=null;}
  try{await readStream?.cancel();}catch{}
  try{await task;}catch{}
  try{writer?.releaseLock();}catch{}
  try{await port?.close();}catch{}
  port=writer=readStream=task=null;
  connected();
}
async function listen(){
  const decoder=new TextDecoder();
  let pending='';
  try{
    while(!off){
      const {value,done}=await readStream.read();
      if(done)break;
      pending+=decoder.decode(value,{stream:true});
      const lines=pending.split('\n');
      pending=lines.pop().slice(-1024);
      for(const line of lines){
        const pos=line.indexOf('@LUMI ');
        if(pos<0||!exchange)continue;
        let data;
        try{data=JSON.parse(line.slice(pos+6));}catch{continue;}
        if(data.device!=='lumi-s3-zero')continue;
        const e=exchange;exchange=null;clearTimeout(timeout);
        if(!['ok','saved'].includes(data.result))e.reject(Error(String(data.result)));
        else e.resolve(data);
      }
    }
  } catch{} finally{
    readStream.releaseLock();
    if(!off){note('Board disconnected. Reconnect after it restarts.',true);setTimeout(shutdown,0);}
  }
}
async function send(cmd,fields={}){
  if(exchange||!writer) throw Error('Wait for the current USB request.');
  return new Promise((resolve,reject)=>{
    exchange={resolve,reject};
    timeout=setTimeout(()=>{exchange=null;reject(Error('No PiP response. Install 1.2 first, reset normally and reconnect.'));},3600);
    writer.write(new TextEncoder().encode('\n@LUMI '+JSON.stringify({cmd,...fields})+'\n')).catch(e=>{
      clearTimeout(timeout);exchange=null;reject(e);
    });
  });
}
function state(data){
  $('deviceInfo').textContent='PiP '+data.version+' · '+(data.local?'Pet only':data.ready?'Online and idle':'Connecting or busy');
  $('wakeInfo').textContent=data.step?'Say your phrase · '+data.step+' of 3':data.trained?'Personal phrase saved':'Hi ESP only';
  $('train').disabled=!data.ready||!!data.step;
  $('music').disabled=!data.local||!data.config[21];
}
$('configConnect').onclick=async()=>{
  if(port||busy||loader)return;
  $('configConnect').disabled=true;
  try{
    const p=await navigator.serial.requestPort();
    await p.open({baudRate:115200,bufferSize:8192});
    port=p;off=false;
    readStream=p.readable.getReader();writer=p.writable.getWriter();task=listen();
    note('Reading settings from the board…');
    const data=await send('read');
    state(data);loadLayout(data.config);connected();
    note(data.pending?'Saved changes take effect after a power cycle.':'Connected. You can now change settings and control the screen.');
    trainTimer=setInterval(async()=>{
      if(!port||exchange)return;
      try{state(await send('read'));}catch{clearInterval(trainTimer);}
    },1800);
  }catch(e){
    await shutdown();
    note(e.name==='NotFoundError'?'No port chosen.':e.message,true);
  }
};
$('configDisconnect').onclick=async()=>{await shutdown();note('USB disconnected.');};
$('form').onsubmit=async e=>{
  e.preventDefault();
  if(!$('confirm').checked)return;
  try{
    let config=values();
    $('save').disabled=true;
    await send('save',{config});
    $('saved').textContent='Saved · restart required';
    note('Saved. Disconnect USB power, match your wiring to these pins, then reconnect.');
    $('confirm').checked=false;
  }catch(e){note(e.message,true);$('save').disabled=false;}
};
for(const id of fieldNames)$(id).oninput=markDirty;
$('confirm').onchange=()=>{$('save').disabled=!$('confirm').checked;};
$('factory').onclick=()=>{loadLayout(defaults);markDirty();note('Defaults loaded in the editor. Save to apply.');};
$('localzone').onclick=()=>{$('zone').value=-new Date().getTimezoneOffset();markDirty();};
for(const btn of document.querySelectorAll('[data-cmd]')){
  btn.onclick=async()=>{
    const action=btn.dataset.cmd;
    if(action==='forget'&&!window.confirm('Erase your personal wake phrase from this board?'))return;
    if(action==='pet'&&!window.confirm('Restart in offline pet mode? A normal reset restores Wi-Fi.'))return;
    try{
      const data=await send(action,action==='sync'?{utc:Math.floor(Date.now()/1000)}:{});
      state(data);
      note(({sync:'Clock synced. The UTC offset is set below.',train:'Watch the OLED and say Hey Lumi three times, pausing between examples.',forget:'Check the OLED for confirmation.',music:'Check the OLED for playback status.',pet:'Restarting into pet mode.'})[action]||'Display command sent.');
    }catch(e){note(e.message,true);}
  };
}
loadLayout(defaults);
connected();
$('customize').onclick=()=>{
  tab('settings');$('settings').scrollIntoView({block:'start'});
  if(loader)note('Choose Disconnect in the flash controls first. Wait for a normal reboot.',true);
};
