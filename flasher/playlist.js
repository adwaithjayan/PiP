// Only validate locally. Do not request a user's audio or send private links to a proxy.
function trackProblem(title,url){
  if(!title||title.length>36||/[^ -~]|[\[\]{}"\\]/.test(title))
    return 'Use a title of 1–36 English characters without double quotes, brackets or backslashes.';
  const bad='Use a direct HTTPS file link without credentials, port or fragment.';
  if(!url.startsWith('https://')||url.length>384||/[^!-~]|[\[\]{}"\\#<>]/.test(url))return bad;
  const end=url.indexOf('/',8),host=url.slice(8,end).toLowerCase();
  if(end<0||end===url.length-1||host.length>253||!host.includes('.')||
      host.split('.').some(part=>!part||part.length>63||!/^[a-z0-9-]+$/.test(part)||part.startsWith('-')||part.endsWith('-')))return bad;
  if(/(^|\.)(youtube\.com|youtube-nocookie\.com|youtu\.be|spotify\.com|spotify\.link|spotify\.app\.link)$/.test(host))
    return 'Spotify and YouTube links open a player. Use a hosted MP3 or WAV file.';
  try{
    const link=new URL(url);
    if(link.pathname.endsWith('/')||/\.(html?|m3u8?|pls)$/i.test(link.pathname))return 'Enter an audio file URL, without a player page, folder or playlist.';
  }catch{return bad;}
  return '';
}

const playlistPanel=(()=>{
  const rows=[],format='pip-playlist-v1';
  let busy=false,unsaved=false;
  const show=(text,error=false,node=$('playlistResult'))=>{
    node.classList.toggle('error',error);
    node.textContent=text;
  };
  const entries=()=>rows.map(({title,url},slot)=>({slot,title:title.value.trim(),url:url.value.trim()}))
    .filter(item=>item.title||item.url);
  function checked(items){
    if(!Array.isArray(items)||items.length<1||items.length>6)throw Error('Add between one and six tracks.');
    const used=new Set();
    for(const t of items){
      if(!Number.isInteger(t?.slot)||t.slot<0||t.slot>=6||used.has(t.slot)||
          typeof t.title!=='string'||typeof t.url!=='string'||t.title.trim()!==t.title)
        throw Error('Invalid playlist entry. Check the slots and names.');
      used.add(t.slot);
      const error=trackProblem(t.title,t.url);
      if(error)throw Error('Slot '+(t.slot+1)+' · '+error);
    }
    return items;
  }
  function refresh(data,first=false){
    const count=entries().length;
    const s=data?.stream, playing=[1,2].includes(s?.state);
    if(first&&s&&!count)$('playlistEditor').open=false;
    $('draftCount').textContent=count+' of 6 filled'+(!s?' · Connect PiP to save':playing?' · Stop playback to save':'');
    $('exportPlaylist').disabled=!count;
    $('writePlaylist').disabled=!count||!s||playing||busy||streamSaving;
    $('clearPlaylist').disabled=!count;
  }
  function edit(){
    unsaved=!!entries().length;
    show('');
    refresh(device);
  }
  function replace(items,dirty){
    if(busy||entries().length&&!confirm('Replace the playlist draft in this tab? Tracks on PiP stay unchanged.'))return false;
    for(const row of rows)row.title.value=row.url.value='';
    for(const t of items){
      rows[t.slot].title.value=t.title;
      rows[t.slot].url.value=t.url;
    }
    edit();
    unsaved=dirty;
    return true;
  }
  for(let i=0;i<6;i++){
    const line=document.createElement('div'),number=document.createElement('small');
    number.textContent='0'+(i+1);
    line.append(number);
    function field(key,text,type,max,placeholder){
      const label=document.createElement('label'),input=document.createElement('input');
      label.textContent=text;
      input.type=type;input.id='draft-'+key+'-'+i;
      input.autocomplete='off';input.spellcheck=false;input.maxLength=max;
      input.placeholder=placeholder;input.oninput=edit;
      input.setAttribute('aria-label',text+' for slot '+(i+1));
      label.append(input);line.append(label);
      return input;
    }
    const title=field('title','Track name','text',36,'Track '+(i+1));
    const url=field('url','Direct audio link','url',384,'https://');
    const copy=document.createElement('button');
    copy.textContent='Copy link';
    copy.setAttribute('aria-label','Copy link for slot '+(i+1));
    copy.onclick=async()=>{
      const problem=trackProblem('Track',url.value.trim());
      if(problem)return show(problem,true);
      try{
        await navigator.clipboard.writeText(url.value.trim());
        show('Copied the link for slot '+(i+1)+'.');
      }catch{url.select();show('Link selected. Use Copy on your device.');}
    };
    line.append(copy);
    $('draftRows').append(line);
    rows.push({title,url});
  }
  $('clearPlaylist').onclick=()=>{
    if(replace([],false)){$('hostProject').value='';show('Draft cleared. Tracks on PiP are unchanged.');}
  };
  $('chooseAudio').onclick=()=>$('hostFiles').click();
  $('hostFiles').onchange=e=>{
    const files=Array.from(e.target.files);
    e.target.value='';
    if(!files.length||busy)return;
    const note=(text,error=true)=>show(text,error,$('hostNote'));
    const project=$('hostProject').value.trim().toLowerCase().replace(/^https:\/\//,'').replace(/\/$/,'').replace(/\.supabase\.co$/,'');
    if(!/^[a-z0-9]{6,48}$/.test(project))return note('Enter only the project reference or its https://…supabase.co URL. Never enter a key.');
    const available=rows.map((r,i)=>r.title.value.trim()||r.url.value.trim()?-1:i).filter(i=>i>=0);
    if(available.length<files.length)return note('Choose at most '+available.length+' files for the empty slots.');
    const next=[];
    for(const file of files){
      if(!/\.(mp3|wav)$/i.test(file.name))return note('Select only MP3 or PCM WAV files.');
      const slot=available[next.length];
      const url='https://'+project+'.supabase.co/storage/v1/object/public/pip-music/'+encodeURIComponent(file.name);
      const title=file.name.slice(0,-4).replace(/[^ -~]|[\[\]{}"\\]/g,' ').replace(/[_ ]+/g,' ').slice(0,36).trim()||'Track '+(slot+1);
      const issue=trackProblem(title,url);
      if(issue)return note(issue);
      next.push({slot,title,url});
    }
    for(const t of next){rows[t.slot].title.value=t.title;rows[t.slot].url.value=t.url;}
    edit();
    note('Built '+next.length+' links using the filenames. Confirm that the files exist and check each link in a private browser window.',false);
  };
  $('exportPlaylist').onclick=()=>{
    try{
      const data=JSON.stringify({format,tracks:checked(entries())},null,2);
      const a=document.createElement('a');
      a.href=URL.createObjectURL(new Blob([data],{type:'application/json'}));
      a.download='PiP-Favourites.json';a.click();
      setTimeout(()=>URL.revokeObjectURL(a.href),10000);
      unsaved=false;
      show('Playlist downloaded. Open it in My music on the computer connected to PiP.');
    }catch(e){show(e.message,true);}
  };
  $('importPlaylist').onclick=()=>$('playlistFile').click();
  $('playlistFile').onchange=async e=>{
    const file=e.target.files[0];e.target.value='';
    if(!file||busy)return;
    try{
      if(file.size>16384)throw Error('Choose a small PiP playlist JSON file.');
      const data=JSON.parse(await file.text());
      if(data?.format!==format)throw Error('Choose a PiP playlist JSON file.');
      if(replace(checked(data.tracks),false))show('Playlist opened. Review each link before saving to PiP.');
    }catch(err){show(err instanceof SyntaxError?'Invalid playlist file.':err.message,true);}
  };
  $('writePlaylist').onclick=async()=>{
    if(!device?.stream||streamSaving||busy||[1,2].includes(device.stream.state))return;
    let batch;
    try{batch=checked(entries());}catch(err){return show(err.message,true);}
    const before=device.stream.titles;
    const changes=batch.map(t=>'Slot '+(t.slot+1)+' · '+(before[t.slot]?before[t.slot]+' → ':'')+t.title);
    if(!confirm('Save these tracks to PiP? Occupied slots will be replaced.\n\n'+changes.join('\n')))return;
    busy=true;
    $('draftFields').disabled=true;
    const current=port;
    let saved=0;
    try{
      for(const track of batch){
        if(port!==current||!device?.stream||device.stream.titles[track.slot]!==before[track.slot]||
           [1,2].includes(device.stream.state))break;
        show('Saving track '+(saved+1)+' of '+batch.length+'…');
        const reply=await control('streamSave',track);
        if(reply?.stream?.titles[track.slot]!==track.title)break;
        saved++;
      }
      if(saved===batch.length){
        show('Saved '+saved+' tracks to PiP. Empty slots in the draft were left alone.');
        unsaved=false;
      }else show('Confirmed '+saved+' of '+batch.length+' tracks. Check PiP before retrying. Your draft is still here.',true);
    }finally{
      busy=false;$('draftFields').disabled=false;
      streamState(device,false);
    }
  };
  return {refresh,get busy(){return busy;},get unsaved(){return unsaved||busy;}};
})();
