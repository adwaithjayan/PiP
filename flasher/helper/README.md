# PiP form helper

This optional Chrome/Edge extension works on the English Configure dialog at https://xiaozhi.me/ and https://www.xiaozhi.me/. It has temporary access to the tab you choose and runs only when you request a fill. No host permissions, background worker, credential fields, remote API calls or extension storage are used.

1. This standalone helper accepts existing Beta 3 JSON drafts. The hosted version of PiP Studio no longer includes the cloud profile editor. For new changes use Configure directly in XiaoZhi.
2. Extract this folder, open Manage extensions, enable Developer mode and choose Load unpacked. Select the folder containing manifest.json.
3. In XiaoZhi, open the intended assistant’s Configure dialog. Select the relevant tab and expand the controls.
4. Click the PiP extension, choose your draft and select the matching tab. Verify the proposed values. Choose Fill visible fields.
5. Verify the actual changes. The helper relies on visible English labels and accessible controls. It may skip fields, partially adjust a slider or stop working if the site changes. Set remaining fields by hand. Repeat for each tab and save in XiaoZhi only when satisfied.

Use a draft you trust. Changing fields can trigger a site's normal events, including any automatic updates. The helper never presses Save or handles memory entries, voice recordings or endpoint tokens. No live account was used for testing. Remove the extension and delete sensitive drafts when finished.
