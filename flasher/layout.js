const $=id=>document.getElementById(id);
const symbols={
 chip:'M6 6h12v12H6z M9 3v3m6-3v3M9 18v3m6-3v3M3 9h3m-3 6h3m12-6h3m-3 6h3 M10 10h4v4h-4z',
 grid:'M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z',
 pins:'M4 4v5m0 4v7m8-16v9m0 4v3m8-16v3m0 4v9M2 9h4v4H2z M10 13h4v4h-4z M18 7h4v4h-4z',
 pulse:'M2 12h5l3-9 5 18 3-9h4',
 heart:'M12 21 4 13C-3 5 7 0 12 7 17 0 27 5 20 13Z',
 mic:'M9 6a3 3 0 0 1 6 0v5a3 3 0 0 1-6 0z M5 10a7 7 0 0 0 14 0m-7 7v4m-3 0h6',
 bulb:'M9 17c0-4-4-4-4-9a7 7 0 0 1 14 0c0 5-4 5-4 9zM10 21h4',
 bell:'M4 16h16l-2-3V9a6 6 0 0 0-12 0v4z M10 20q2 3 4 0 M12 1v2',
 clock:'M12 3a9 9 0 1 0 .01 0M12 7v5l3 2',
 music:'M9 17V5l12-3v14 M9 9l12-3 M9 17a3 3 0 1 1-6 0 3 3 0 1 1 6 0 M21 16a3 3 0 1 1-6 0 3 3 0 1 1 6 0',
 sd:'M4 21V9l6-6h10v18zM11 7v3m3-3v3m3-3v3',
 book:'M12 6q-4-3-10-1v14q5-2 10 1 5-3 10-1V5q-6-2-10 1v14',
 help:'M12 3a9 9 0 1 0 .01 0M9 9a3 3 0 1 1 4 3q-1 .5-1 2m0 3v.1',
 code:'M7 7l-5 5 5 5m10-10 5 5-5 5m-4-13-3 16',
 usb:'M12 21V3m-2 2 2-3 2 3M6 10v3l6 4m6-9v3l-6 3M5 8h2v2H5z M17 6h2v2h-2z M11 20h2v2h-2z',
 flash:'M14 2 4 14h7l-1 8 10-12h-7z',
 menu:'M3 6h18M3 12h18M3 18h18',
 download:'M12 3v12m-5-5 5 5 5-5M4 16v4h16v-4'
};
const intros={
 installPage:'Install and manage PiP on your ESP32-S3-Zero.',
 dashboard:'Check your connected PiP and control its display.',
 hardware:'Review the wiring before saving a new layout.',
 diagnostics:'Check connected components and calibrate their response.',
 petPage:'Set how PiP responds to touch, movement and time alone.',
 aiPage:'Prepare XiaoZhi settings privately, then review and save them in your account.',
 assistant:'Give your assistant a name and teach a personal wake phrase.',
 lighting:'Configure the onboard light and an optional external strip.',
 alarmPage:'Choose a time, repeat days and sound for each alarm.',
 clockPage:'Choose the first screen and set your local time.',
 musicPage:'Manage your personal playlist over USB. PiP streams directly over Wi-Fi.',
 storage:'Prepare a FAT32 card and control offline playback.',
 start:'Wire the S3-Zero, pair with XiaoZhi or start offline.',
 help:'Recover a connection and check common wiring problems.'
};
let sectionId='installPage';
const menu=open=>{
  document.body.classList.toggle('open',open);
  $('menu').setAttribute('aria-expanded',String(open));
};
function tab(id) {
  const target=document.querySelector('nav [data-id="'+id+'"]');
  if(!target)return;
  sectionId=id;
  for(const b of document.querySelectorAll('nav button')){
    b.setAttribute('aria-pressed',b===target);
    $(b.dataset.id).hidden=b!==target;
  }
  $('title').textContent=$('current').textContent=target.textContent.trim();
  $('intro').textContent=intros[id];
  $('guide').hidden=id==='start';
  $('form').hidden=!$('form').contains($(id));
  $('requirement').textContent='Connect a running PiP via USB to read settings. Use v1.5 Beta 1 to stream your own music.';
  $('deviceNote').hidden=['installPage','start','help','aiPage'].includes(id)||!!device;
  if(device && !device.schema && id==='diagnostics') {
    $('requirement').textContent='Install v1.2 Beta 2 or later to use live readings and hardware checks.';
    $('deviceNote').hidden=false;
  }
  menu(false);
  window.scrollTo(0,0);
}
function setupNavigation(){
  for(const el of document.querySelectorAll('[data-icon]')){
    el.insertAdjacentHTML('afterbegin','<svg aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-linejoin="round" stroke-linecap="round" stroke-width="1.8"><path d="'+symbols[el.dataset.icon]+'"/></svg>');
  }
  for(const el of document.querySelectorAll('[data-id],[data-go]')){
    el.type='button';
    el.onclick=()=>tab(el.dataset.id||el.dataset.go);
  }
  $('menu').onclick=()=>menu(!document.body.classList.contains('open'));
  document.addEventListener('keydown',e=>{if(e.key==='Escape')menu(false);});
  document.addEventListener('click',e=>{if(!e.target.closest('#sidebar,#menu'))menu(false);});
}
