// Runs in the isolated world of the explicitly selected tab. Never submit forms,
// read stored account data or use hidden endpoints. Skip ambiguous matches.
async function fillXiaoZhi(group,requested) {
  if (!['https://xiaozhi.me','https://www.xiaozhi.me'].includes(location.origin))
    return 'Open the official XiaoZhi site first.';
  const norm = text => (text || '').trim().replace(/\s+/g,' ').toLowerCase();
  const visible = node => !!node?.getClientRects().length && getComputedStyle(node).visibility === 'visible';
  const find = (root,selector) => [...root.querySelectorAll(selector)].filter(visible);
  const single = nodes => nodes.length === 1 ? nodes[0] : null;
  const leaf = nodes => nodes.filter(x => !nodes.some(y => x !== y && x.contains(y)));
  const dialogs = leaf(find(document,'[role=dialog],dialog,.el-dialog,.ant-modal-content')
    .filter(d => find(d,'h1,h2,h3,header,[role=heading],.el-dialog__title,.ant-modal-title')
      .some(h => /\bconfigure$/i.test(h.innerText.trim()))));
  const dialog = single(dialogs);
  const correctTab = () => dialog && visible(dialog) &&
    !!single(find(dialog,'[role=tab][aria-selected=true],.el-tabs__item.is-active,.ant-tabs-tab-active')
      .filter(t => norm(t.innerText) === norm(group)));
  if (!correctTab()) return 'Open Configure in English and select ' + group + '.';
  const pause = () => new Promise(resolve => setTimeout(resolve,130));
  // Use the closest labelled row. Never search the whole dialog for a generic switch.
  function nearby(label,selector,count=1) {
    const matches = leaf(find(dialog,'label,span,div,p,strong,h3,h4,legend')
      .filter(n => {
        const text = [...n.childNodes].filter(x => x.nodeType === Node.TEXT_NODE)
          .map(x => x.textContent).join(' ');
        return norm(n.innerText) === norm(label) || norm(text) === norm(label);
      }));
    const rows = [];
    for (const node of matches) {
      for (let parent=node, i=0; parent && parent !== dialog && i<4; i++,parent=parent.parentElement) {
        if (parent.matches('[role=tabpanel],form')) break;
        const controls = leaf(find(parent,selector));
        if (controls.length) {
          if (controls.length === count) rows.push(controls);
          break;
        }
      }
    }
    return single(rows) || [];
  }
  const enabled = n => n && !n.matches(':disabled,[readonly]') &&
    !n.closest('[aria-disabled=true],.is-disabled,[inert]');
  function write(node,value) {
    const setter = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(node),'value')?.set;
    if (!setter) return;
    setter.call(node,value);
    node.dispatchEvent(new Event('input',{bubbles:true}));
    node.dispatchEvent(new Event('change',{bubbles:true}));
  }
  async function pick(key,title,value) {
    const pair = key==='voice' || key==='language';
    const label = pair ? 'Voice Role' : key==='collection' ? 'Knowledge Base' : title;
    const node = nearby(label,'select,.el-select',pair ? 2 : 1)[key==='voice' ? 1 : 0];
    if (!enabled(node)) return false;
    const match = opt => enabled(opt) && norm(opt.innerText || opt.textContent) === norm(value);
    if (node.tagName === 'SELECT') {
      const option = single([...node.options].filter(match));
      if (!option) return false;
      write(node,option.value);
      await pause();
      return node.isConnected && node.selectedOptions[0] === option;
    }
    const trigger = node.querySelector('[role=combobox]');
    if (!trigger || !enabled(node) || trigger.getAttribute('aria-disabled') === 'true') return false;
    const shown = () => find(node,'.el-select__selected-item,.el-select__placeholder').some(match);
    if (shown()) return true;
    const opener = node.querySelector('.el-select__wrapper,.el-input');
    if (!opener || trigger.getAttribute('aria-expanded') === 'true') return false;
    opener.click();
    await pause();
    const list = document.getElementById(trigger.getAttribute('aria-controls'));
    const option = visible(list) && single(find(list,'[role=option],.el-select-dropdown__item').filter(match));
    if (!option || !correctTab()) {
      if (trigger.getAttribute('aria-expanded') === 'true') opener.click();
      return false;
    }
    option.click();
    await pause();
    return shown();
  }
  async function apply(key,title,value) {
    if (key==='introduction') {
      const node = nearby(title,'textarea')[0];
      if (!enabled(node) || (node.maxLength>=0 && value.length>node.maxLength)) return false;
      write(node,value);
      await pause();
      return node.isConnected && node.value === value;
    }
    if (['language','voice','model','collection'].includes(key)) return pick(key,title,value);
    if (['reply','recognition','pitch'].includes(key)) {
      const node = nearby(title,'input[type=range],[role=slider]')[0];
      if (!enabled(node)) return false;
      const native = node.matches('input[type=range]');
      const min = +(native ? node.min || 0 : node.getAttribute('aria-valuemin'));
      const max = +(native ? node.max || 100 : node.getAttribute('aria-valuemax'));
      if (!(min < max)) return false;
      const target = value==='Standard' ? (min+max)/2 : ['Slow','Low'].includes(value) ? min : max;
      const current = () => Number(native ? node.value : node.getAttribute('aria-valuenow'));
      if (native) write(node,String(target));
      else {
        // Use keyboard actions only on an accessible slider with known bounds.
        if (!node.hasAttribute('aria-valuemin') || !node.hasAttribute('aria-valuenow')) return false;
        for (let i=0; current()!==target && i<12; i++) {
          const old = current();
          const k = old<target ? 'ArrowRight' : 'ArrowLeft';
          node.dispatchEvent(new KeyboardEvent('keydown',{key:k,code:k,bubbles:true}));
          await pause();
          if (!correctTab() || !node.isConnected || Math.abs(current()-target)>=Math.abs(old-target)) break;
        }
      }
      await pause();
      return node.isConnected && current() === target;
    }
    const node = nearby(title,'[role=switch],input[type=checkbox],.el-switch,.el-checkbox')[0];
    if (!enabled(node) || node.matches('button:not([type=button])')) return false;
    const check = node.matches('input') ? node : node.querySelector('input[type=checkbox]');
    const state = () => check ? check.checked : ({true:true,false:false})[node.getAttribute('aria-checked')];
    if (typeof state() !== 'boolean' || (check && !enabled(check))) return false;
    if (state() !== (value === 'On')) node.click();
    await pause();
    return node.isConnected && state() === (value === 'On');
  }
  const skipped = [];
  for (const [key,title,value] of requested) {
    try {
      if (correctTab() && await apply(key,title,value)) continue;
    } catch { /* This control needs manual review. */ }
    skipped.push(title);
  }
  return (skipped.length ? 'Check manually — ' + skipped.join(', ') + '. ' : 'Visible fields matched. ') +
    'Review all settings in XiaoZhi before you save.';
}
