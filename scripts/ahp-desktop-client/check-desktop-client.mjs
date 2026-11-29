// Loads the desktop client with Playwright's Electron driver, which drives
// only this app's own page: checks the session list shows this machine's
// real sessions, runs one haiku turn in a new session with a permission
// approval through the page, opens a terminal session read-only if one is
// running, and saves a screenshot.
//
//   node check-desktop-client.mjs <claude-agent-host> <scratch directory> <screenshot path>

import { mkdirSync, rmSync, existsSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { _electron as electron } from 'playwright';

const [hostExecutable, scratchDirectory, screenshotPath] = process.argv.slice(2).map(argument => path.resolve(argument));
const here = path.dirname(fileURLToPath(import.meta.url));
const probeFileName = 'desktop-probe.txt';
const turnTimeoutMs = 180_000;
const findings = [];

function record(ok, what) {
  findings.push(ok);
  console.log(`${ok ? 'PASS' : 'FAIL'}  ${what}`);
}

rmSync(scratchDirectory, { recursive: true, force: true });
mkdirSync(scratchDirectory, { recursive: true });

const app = await electron.launch({ args: [path.join(here, 'main.cjs'), hostExecutable, '--model', 'haiku'] });

try {
  const page = await app.firstWindow();
  page.on('console', message => console.log(`      page: ${message.text()}`));
  page.on('crash', () => console.log('      page crashed'));
  app.process().on('exit', code => console.log(`      electron exited ${code}`));
  await page.waitForSelector('#sessions li', { timeout: 30_000 });
  const rowCount = await page.locator('#sessions li').count();
  const footer = await page.textContent('#connection');
  record(rowCount > 1, `the list shows ${rowCount} real sessions (${footer.trim()})`);

  await page.click('#new-session');
  await page.fill('#new-folder', scratchDirectory);
  await page.fill('#new-prompt', `Use the Bash tool to run exactly this command and nothing else: touch ${probeFileName} . Then reply with the single word done.`);
  await page.click('#create');
  const approve = page.locator('button', { hasText: 'Approve' });
  await approve.waitFor({ timeout: turnTimeoutMs });
  record(true, `permission request shown: ${(await page.locator('.tool').first().innerText()).split('\n')[0]}`);
  const sessionUri = (await page.locator('#header .row-meta span').last().innerText()).trim();
  await approve.click();
  await page.locator('.turn-end', { hasText: 'complete' }).waitFor({ timeout: turnTimeoutMs });
  record((await page.locator('#header').innerText()).includes(sessionUri), `the new session ${sessionUri} is still the one shown`);
  const answer = await page.locator('.markdown').last().innerText();
  record(/done/i.test(answer) && existsSync(path.join(scratchDirectory, probeFileName)),
    `turn complete, answer ${JSON.stringify(answer.trim())}, ${probeFileName} ${existsSync(path.join(scratchDirectory, probeFileName)) ? 'created' : 'missing'}`);

  await page.fill('#filter', 'ahp-desktop');
  await page.screenshot({ path: screenshotPath });
  record(true, `screenshot saved to ${screenshotPath}`);

  await page.fill('#filter', '');
  const terminalRow = page.locator('#sessions li', { hasText: 'running: terminal' }).first();
  if (await terminalRow.count() > 0) {
    await terminalRow.click();
    await page.waitForTimeout(1000);
    await page.waitForSelector('#header .badge', { timeout: 30_000 });
    record(await page.isVisible('#notice') && !(await page.isVisible('#composer')),
      'a terminal session opens read-only, with no prompt box');
  }

} finally {
  await app.close();
}

const failed = findings.filter(ok => !ok).length;
console.log(`\n${findings.length - failed} passed, ${failed} failed`);
process.exit(failed === 0 ? 0 : 1);
