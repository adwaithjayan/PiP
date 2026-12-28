// The same allowlist is bundled into Studio and the optional offline helper.
const cloudDraft = (() => {
  const toggle = ['On', 'Off'];
  const speed = ['Slow', 'Standard', 'Fast'];
  const sections = {
    role: ['Role', {
      language: ['Voice language', 80, 'English'],
      voice: ['Voice', 120, 'Exact voice label'],
      customize: ['Customize', toggle],
      introduction: ['Role Introduction', 8000],
      recognition: ['Recognition speed', speed],
      reply: ['Reply speed', speed],
      pitch: ['Reply pitch', ['Low', 'Standard', 'High']]
    }],
    model: ['Model & memory', {
      model: ['Model', 120, 'Exact model label'],
      memory: ['Memory', toggle]
    }],
    speaker: ['Speaker Recognition', {speaker: ['Speaker Recognition', toggle]}],
    extensions: ['Extensions', {
      weather: ['Weather', toggle],
      music: ['Music', toggle],
      knowledge: ['Knowledge Base', toggle],
      collection: ['Knowledge Base selection', 160, 'Exact collection label']
    }]
  };
  const fields = Object.assign({}, ...Object.values(sections).map(([,group]) => group));
  const format = 'pip-xiaozhi-v1';
  async function read(file) {
    if (!file || file.size > 65536) throw Error('Choose a PiP AI draft under 64 KB.');
    let data;
    try { data = JSON.parse(await file.text()); }
    catch { throw Error('This file is not valid JSON.'); }
    const values = data?.values;
    if (data?.format !== format || !values || typeof values !== 'object' ||
        Array.isArray(values) || !Object.keys(values).length) throw Error('Choose a PiP AI draft.');
    for (const [key,value] of Object.entries(values)) {
      if (!Object.hasOwn(fields,key) || typeof value !== 'string' || !value.trim())
        throw Error('Unsupported draft field.');
      const [title,limit] = fields[key];
      if (Array.isArray(limit) ? !limit.includes(value) :
          value.length > limit || (key !== 'introduction' && /[\n\r]/.test(value)))
        throw Error('Check the value for ' + title + '.');
    }
    return values;
  }
  return {sections,fields,format,read};
})();
