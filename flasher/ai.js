;(() => {
  const {sections,fields,format,read} = cloudDraft;
  const controls = {};
  const tips = {
    role: 'Use the exact labels shown in XiaoZhi. Turn Customize on to edit a role. Recognition speed affects cloud speech processing. Adjust microphone gain in Hardware.',
    model: 'Choose whether to use memory. Review and delete individual user or context entries only in XiaoZhi under Memory entries. Turning memory off does not request deletion.',
    speaker: 'Use this setting if your account offers it. Enrol, retrain or remove a voice directly in Speaker Recognition. Studio never collects voice samples.',
    extensions: 'To stop requests going to the built-in music service, turn Music off here and apply it in XiaoZhi. PiP’s playlist and SD player are separate. Manage custom services, MCP endpoint status and tokens only in XiaoZhi.'
  };
  const values = () => Object.fromEntries(Object.entries(controls)
    .map(([key,input]) => [key,input.value.trim()]).filter(([,value]) => value));
  function feedback(msg) {
    const n = Object.keys(values()).length;
    $('aiFeedback').textContent = msg || (n ? n + ' proposed change' + (n === 1 ? '' : 's') + ' across all tabs.' : 'No changes selected.');
    $('aiExport').disabled = !n;
    $('aiCopy').disabled = !$('ai-introduction').value.trim();
    $('aiStarter').disabled = !$('aiCopy').disabled;
  }
  function select(key) {
    for (const b of $('aiGroups').children) {
      const active = b.dataset.aiTab === key;
      b.setAttribute('aria-pressed',String(active));
      $(b.getAttribute('aria-controls')).hidden = !active;
    }
    $('aiRoleTools').hidden = key !== 'role';
  }
  for (const [key,[name,group]] of Object.entries(sections)) {
    const b = document.createElement('button');
    const panel = document.createElement('div');
    b.type = 'button';
    b.dataset.aiTab = key;
    b.textContent = name;
    panel.id = 'aiSection-' + key;
    b.setAttribute('aria-controls',panel.id);
    b.onclick = () => select(key);
    $('aiGroups').append(b);
    $('aiPanels').append(panel);
    const help = document.createElement('p');
    help.textContent = tips[key];
    const grid = document.createElement('div');
    grid.className = 'fields';
    panel.append(help,grid);
    for (const [field,[title,limit,hint]] of Object.entries(group)) {
      const label = document.createElement('label');
      label.textContent = title;
      const input = document.createElement(Array.isArray(limit) ? 'select' :
        field === 'introduction' ? 'textarea' : 'input');
      if (Array.isArray(limit)) {
        input.add(new Option('Unchanged',''));
        for (const value of limit) input.add(new Option(value,value));
      } else {
        input.maxLength = limit;
        input.placeholder = hint || 'Your instructions for the assistant';
        input.autocomplete = 'off';
        input.spellcheck = false;
        if (field === 'introduction') {
          input.rows = 6;
          label.className = 'aiWide';
        }
      }
      input.id = 'ai-' + field;
      input.oninput = () => feedback();
      controls[field] = input;
      label.append(input);
      grid.append(label);
    }
  }
  function replace(next) {
    if (Object.keys(values()).length && !confirm('Replace all unsaved draft fields in this tab?')) return;
    for (const key of Object.keys(fields)) controls[key].value = next[key] || '';
    select(Object.keys(sections).find(k => Object.keys(sections[k][1]).some(f => next[f])) || 'role');
    feedback();
  }
  $('aiClear').onclick = () => replace({});
  $('aiStarter').onclick = () => {
    controls.customize.value = 'On';
    controls.introduction.value = 'You are a friendly desk companion. Speak in clear, concise English. If speech is unclear, ask me to repeat it before acting. Only play music when I explicitly request it. Use my own playlist when available.';
    feedback();
  };
  $('aiCopy').onclick = async () => {
    try {
      await navigator.clipboard.writeText(controls.introduction.value);
      feedback('Role copied. Paste it in Role Introduction in XiaoZhi.');
    } catch {
      controls.introduction.select();
      feedback('Role selected. Use Copy on your device.');
    }
  };
  $('aiExport').onclick = () => {
    const link = document.createElement('a');
    const data = JSON.stringify({format,values:values()},null,2);
    link.download = 'PiP-AI-draft.json';
    link.href = URL.createObjectURL(new Blob([data],{type:'application/json'}));
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href),10000);
    feedback('Draft exported. Keep the file private. Review and save in XiaoZhi.');
  };
  $('aiImport').onclick = () => $('aiFile').click();
  $('aiFile').onchange = async e => {
    const file = e.target.files[0];
    e.target.value = '';
    if (!file) return;
    try { replace(await read(file)); }
    catch (err) { feedback(err.message); }
  };
  select('role');
  feedback();
})();
