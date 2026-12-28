"""Test the bundled draft editor and helper against isolated, synthetic controls."""
import json
from pathlib import Path
import shutil

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1] / 'flasher'
HELPER = ROOT / 'helper'
FIXTURE = """
<div role="dialog">
  <h2>Assistant · Configure</h2>
  <button role="tab" aria-selected="true">Role</button>
  <div><span>Voice Role</span>
    <select><option>Other</option><option>English</option></select>
    <select><option>Other</option><option>Test voice</option></select></div>
  <div><label>Customize<input type="checkbox"></label></div>
  <div><label>Role Introduction<textarea></textarea></label></div>
  <div><label>Recognition speed<input type="range" min="1" max="3"></label></div>
  <div><label>Reply speed<input type="range"></label></div>
  <div><label>Reply pitch<input type="range" min="-10" max="10"></label></div>
  <div><label>Model<select><option>Other</option><option>Test model</option></select></label></div>
  <div><label>Memory<input type="checkbox" id="memory"></label></div>
  <div><label>Speaker Recognition<input type="checkbox" id="speaker"></label></div>
  <div><label>Weather<input type="checkbox"></label></div>
  <div><label>Music<input type="checkbox" id="music" checked></label></div>
  <div><label>Knowledge Base<input type="checkbox"></label></div>
  <button onclick="window.saved=true">Save</button>
  <button onclick="window.removed=true">Delete</button>
  <input type="password" value="untouched">
</div>"""


def editor(page):
    page.route('https://pip.test/**',lambda r:r.fulfill(path=ROOT/'out/index.html',content_type='text/html'))
    page.goto('https://pip.test/?view=ai')
    page.wait_for_selector('#aiPage')
    assert page.is_hidden('#deviceNote') and page.is_disabled('#aiExport')
    page.fill('#ai-language','English')
    page.fill('#ai-voice','Test voice')
    page.click('#aiStarter')
    page.fill('#ai-introduction','Verify unclear commands.')
    page.select_option('#ai-recognition','Fast')
    page.select_option('#ai-reply','Slow')
    page.select_option('#ai-pitch','Standard')
    for tab in ['role','model','speaker','extensions']:
        page.click(f'[data-ai-tab={tab}]')
        assert page.evaluate('document.documentElement.scrollWidth<=innerWidth')
    page.click('[data-ai-tab=model]')
    page.fill('#ai-model','Test model')
    page.select_option('#ai-memory','On')
    page.click('[data-ai-tab=speaker]')
    page.select_option('#ai-speaker','On')
    page.click('[data-ai-tab=extensions]')
    page.select_option('#ai-music','Off')
    with page.expect_download() as transfer:
        page.click('#aiExport')
    path = transfer.value.path()
    draft = json.loads(path.read_text())
    assert len(draft['values'])==11 and draft['values']['music']=='Off'
    assert not page.evaluate("JSON.stringify(localStorage).includes('Verify unclear')")
    page.reload()
    assert not page.input_value('#ai-introduction')
    page.set_input_files('#aiFile',path)
    page.wait_for_function("document.getElementById('ai-voice').value==='Test voice'")
    page.set_input_files('#aiFile',dict(name='invalid.json',mimeType='application/json',
        buffer=b'{"format":"pip-xiaozhi-v1","values":{"token":"reject"}}'))
    page.wait_for_function("document.getElementById('aiFeedback').textContent.includes('Unsupported')")
    print('PASS mobile AI settings, export, import, allowlist, no persistent draft')
    return draft


def helper(page,draft):
    page.route('https://xiaozhi.me/**',lambda r:r.fulfill(body=FIXTURE,content_type='text/html'))
    script = (HELPER/'fill.js').read_text()
    page.add_script_tag(content=script)
    assert 'official' in page.evaluate("fillXiaoZhi('Role',[])")
    page.goto('https://xiaozhi.me/')
    page.add_script_tag(content=script)
    page.add_script_tag(content=(HELPER/'schema.js').read_text())
    page.evaluate("""draft => {window.applyGroup = key => {
      const [name,fields]=cloudDraft.sections[key];
      return fillXiaoZhi(name,Object.entries(fields).filter(([f])=>draft.values[f])
        .map(([f,[label]])=>[f,label,draft.values[f]]));
    }}""",draft)
    assert 'select Extensions' in page.evaluate("applyGroup('extensions')")
    assert page.is_checked('#music')
    result = page.evaluate("applyGroup('role')")
    assert 'matched' in result, result
    assert page.input_value('textarea') == draft['values']['introduction']
    assert page.eval_on_selector_all('input[type=range]','a=>a.map(n=>n.value)')==['3','0','0']
    page.eval_on_selector('[role=tab]',"n=>n.innerText='Model & memory'")
    result = page.evaluate("applyGroup('model')")
    assert 'matched' in result and page.is_checked('#memory'), result
    page.eval_on_selector('[role=tab]',"n=>n.innerText='Speaker Recognition'")
    assert 'matched' in page.evaluate("applyGroup('speaker')") and page.is_checked('#speaker')
    page.eval_on_selector('[role=tab]',"n=>n.innerText='Extensions'")
    assert 'matched' in page.evaluate("applyGroup('extensions')")
    assert not page.is_checked('#music')
    page.evaluate("document.querySelector('[role=dialog]').append(document.querySelector('#music').closest('div').cloneNode(true))")
    assert 'manually' in page.evaluate("applyGroup('extensions')")
    assert page.input_value('input[type=password]')=='untouched'
    assert not page.evaluate('!!(window.saved || window.removed)')
    print('PASS simulated Configure, origin, tab, duplicate controls, sliders, switches and manual save')


def popup(page,draft):
    page.route('https://helper.test/**',lambda r:r.fulfill(path=HELPER/r.request.url.split('/')[-1]))
    page.goto('https://helper.test/popup.html')
    page.evaluate("""() => {
        window.chrome.tabs={query:async()=>[{id:10,url:"https://xiaozhi.me/"}]};
        window.chrome.scripting={executeScript:async ({args})=>{
            window.requested=args;
            return [{result:'Form ready'}]
        }};
    }""")
    page.set_input_files('#draft',dict(name='private.json',mimeType='application/json',
        buffer=json.dumps(draft).encode()))
    page.select_option('#section','extensions')
    assert page.locator('#review li').count()==1
    page.click('#fill')
    page.wait_for_function('document.querySelector("#status").innerText==="Form ready"')
    assert page.evaluate("window.requested")==['Extensions',[['music','Music','Off']]]
    print('PASS helper popup sends only the selected group')


if __name__ == '__main__':
    with sync_playwright() as runner:
        browser = runner.chromium.launch(executable_path=shutil.which('chromium'),timeout=150000)
        page = browser.new_page(viewport={'width':360,'height':800})
        errors = []
        page.on('pageerror',lambda err:errors.append(str(err)))
        draft = editor(page)
        helper(page,draft)
        popup(page,draft)
        assert not errors, errors
        browser.close()
