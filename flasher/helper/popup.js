const {sections,read} = cloudDraft;
const el = id => document.getElementById(id);
const file = el('draft'), section = el('section'), fill = el('fill'), statusLine = el('status');
let draft = {};
function review() {
  el('review').replaceChildren();
  statusLine.textContent = '';
  const requested = [];
  const group = sections[section.value];
  if (group) {
    for (const [field,[title]] of Object.entries(group[1])) {
      if (!Object.hasOwn(draft,field)) continue;
      const li = document.createElement('li');
      li.textContent = title + ' → ' + draft[field];
      el('review').append(li);
      requested.push([field,title,draft[field]]);
    }
  }
  fill.disabled = !requested.length;
  return requested;
}
file.onchange = async () => {
  section.replaceChildren();
  section.disabled = true;
  draft = {};
  review();
  if (!file.files.length) return;
  const selected = file.files[0];
  file.disabled = true;
  try {
    draft = await read(selected);
    for (const [key,[name,fields]] of Object.entries(sections)) {
      if (Object.keys(fields).some(k => Object.hasOwn(draft,k))) section.add(new Option(name,key));
    }
    section.disabled = false;
    review();
  } catch (err) { statusLine.textContent = err.message; }
  finally { file.disabled = false; }
};
section.onchange = review;
fill.onclick = async () => {
  const requested = review();
  if (!requested.length) return;
  file.disabled = section.disabled = fill.disabled = true;
  try {
    const [tab] = await chrome.tabs.query({active:true,currentWindow:true});
    if (!tab?.url || !['https://xiaozhi.me','https://www.xiaozhi.me'].includes(new URL(tab.url).origin))
      throw Error('Open the official XiaoZhi site first.');
    const [{result}] = await chrome.scripting.executeScript({
      target:{tabId:tab.id},func:fillXiaoZhi,args:[sections[section.value][0],requested]
    });
    statusLine.textContent = result || 'Check the form manually.';
  } catch (err) { statusLine.textContent = err.message; }
  finally { file.disabled = section.disabled = fill.disabled = false; }
};
