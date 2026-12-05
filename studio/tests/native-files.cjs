// Exercise Studio's UI with the same file-handle responses as the Win32 host.
// The ARM32 integration check separately runs the real Windows dialogs.
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');

async function run() {
  const [site, input] = process.argv.slice(2);
  const document = await fs.readFile(input);
  const browser = await chromium.launch({ executablePath: process.env.CHROMIUM });
  const opened = '1'.repeat(32);
  const copy = '2'.repeat(32);
  const files = new Map([[opened, document]]);
  try {
    const page = await browser.newPage();
    await page.route('**/rt-files/**', async route => {
      const request = route.request();
      assert.equal(request.method(), 'POST');
      assert.equal(request.headers()['x-hop-rt'], '1');
      const [, , operation, id] = new URL(request.url()).pathname.split('/');
      if (operation === 'pick') {
        const reply = id === 'open' ? opened + '\n선택.hwp' : copy + '\n복사.hwp';
        return route.fulfill({ body: reply });
      }
      if (operation === 'read') return route.fulfill({ body: files.get(id) });
      assert.equal(operation, 'write');
      files.set(id, request.postDataBuffer());
      return route.fulfill({ body: '' });
    });
    await page.goto(new URL('?rt=1', site).href);
    await page.locator('.home-action').first().click();
    await page.waitForFunction(() => document.querySelector('#sb-message')?.textContent.includes('선택.hwp'));
    async function fileCommand(id) {
      await page.locator('[data-menu="file"] .menu-title').click();
      await page.locator('.md-item[data-cmd="' + id + '"]:visible').click();
    }
    const saved = page.waitForResponse(response => response.ok() && response.url().endsWith('/write/' + opened));
    await fileCommand('file:save');
    await saved;
    const savedCopy = page.waitForResponse(response => response.ok() && response.url().endsWith('/write/' + copy));
    await fileCommand('file:save-as');
    await page.locator('.dialog-btn-primary:visible').last().click();
    await savedCopy;
    assert.equal(files.get(copy).subarray(0, 8).toString('hex'), 'd0cf11e0a1b11ae1');

    // Explorer uses a one-time read URL and keeps its native handle for Ctrl+S.
    await page.route('**/open/' + opened, route => route.fulfill({
      headers: { 'X-HOP-Filename': 'Explorer.hwp', 'X-HOP-File-Key': opened },
      body: document,
    }));
    await page.goto(new URL('?rt=1&explorer=1#open=' + opened, site).href);
    await page.waitForFunction(() => document.querySelector('#sb-message')?.textContent.includes('Explorer.hwp'));
    const explorerSave = page.waitForResponse(response => response.ok() && response.url().endsWith('/write/' + opened));
    await fileCommand('file:save');
    await explorerSave;
    console.log('Studio opened the picker and Explorer documents, saved them to the selected paths, and saved a copy.');
  } finally {
    await browser.close();
  }
}
run().catch(error => { console.error(error); process.exitCode = 1; });
