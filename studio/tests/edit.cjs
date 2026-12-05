// Run against the --web-output directory served on loopback.
const { chromium } = require('playwright');
const path = require('node:path');

async function main() {
  const [url, output, screenshot] = process.argv.slice(2);
  const browser = await chromium.launch({ executablePath: process.env.CHROMIUM || undefined });
  try {
    const page = await browser.newPage({ viewport: { width: 1280, height: 800 }, locale: 'ko-KR' });
    page.on('dialog', dialog => dialog.accept());
    // Chromium's headless mode cannot drive an OS save dialog. Exercise Studio's
    // existing download path and check the actual file with the engine.
    await page.addInitScript(() => Object.defineProperty(window, 'showSaveFilePicker', {value: undefined}));
    await page.goto(url);
    await page.locator('.home-action').filter({hasText: '새 문서'}).click();
    await page.waitForFunction(() => document.querySelector('#sb-message')?.textContent.includes('1페이지'));
    await page.locator('button[data-cmd="table:create"]').click();
    const twoByTwo = page.locator('[data-row="1"][data-col="1"]:visible');
    await twoByTwo.hover();
    await twoByTwo.click();
    await page.waitForFunction(() => document.activeElement?.getAttribute('aria-label') === '문서 편집 입력');
    await page.keyboard.insertText('서피스 표 편집');
    await page.keyboard.press('Shift+Home');
    await page.keyboard.press('Control+b');
    await page.keyboard.press('End');

    const download = page.waitForEvent('download');
    await page.keyboard.press('Control+s');
    await page.locator('.dialog-btn-primary:visible').last().click();
    await (await download).saveAs(output);
    await page.reload();
    await page.locator('.home-action').first().waitFor();
    await page.locator('#file-input').setInputFiles(output);
    await page.waitForFunction(name => document.querySelector('#sb-message')?.textContent.includes(name), path.basename(output));
    if (screenshot) {
      await page.evaluate(() => document.fonts.ready);
      await page.screenshot({path: screenshot});
    }

    await page.locator('[data-menu="file"] .menu-title').click();
    await page.locator('[data-cmd="file:export-pdf"]:visible').click();
    await page.locator('.dialog-pdf-print').waitFor();
    console.log('Studio created the table, applied bold, saved, reopened, and opened its PDF print dialog.');
  } finally {
    await browser.close();
  }
}
main().catch(error => { console.error(error); process.exitCode = 1; });
