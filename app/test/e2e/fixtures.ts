// Shared Playwright fixtures: one Electron instance per run, started against the mock sidecar with a throw-away
// user-data folder, mock state folder and project folder. Specs use the helpers below instead of reaching into the app.

import { _electron as electron, expect, test as base, type ElectronApplication, type Page } from '@playwright/test';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

// Playwright loads these files as CommonJS (the app package is not "type": "module"), so __dirname is available.
const APP_DIR = path.resolve(__dirname, '..', '..');

export const ANALYSIS_SCRUB = '# prices analysis\nclose_avg = mean(close);\n';

export class Scrub {
  readonly app: ElectronApplication;
  readonly page: Page;
  readonly project: string;
  private readonly root: string;

  constructor(app: ElectronApplication, page: Page, project: string, root: string) {
    this.app = app;
    this.page = page;
    this.project = project;
    this.root = root;
  }

  file(...parts: string[]): string {
    return path.join(this.project, ...parts);
  }

  /** Opens the command palette and runs the command whose title contains `title`. */
  async runCommand(title: string): Promise<void> {
    await this.openPalette();
    await this.page.locator('.quick-input .qi-input').fill(`>${title}`);
    await expect(this.page.locator('.quick-input .qi-row.active')).toBeVisible();
    await this.page.keyboard.press('Enter');
  }

  async openPalette(): Promise<void> {
    await this.page.keyboard.press('Control+Shift+P');
    await expect(this.page.locator('.quick-input .qi-input')).toBeVisible();
  }

  /** Opens a project file from the Explorer tree. */
  async openFromExplorer(name: string): Promise<void> {
    const row = this.page.locator('.explorer .tree-row', { has: this.page.locator('.tree-label', { hasText: new RegExp(`^${name}$`) }) });
    await row.click();
    await expect(this.page.locator('.editor-group.active-group .tab.active .tab-label')).toHaveText(name);
  }

  /** Brings the window back to a known state: no quick input, no open editors, a single editor group. */
  async reset(): Promise<void> {
    await this.page.keyboard.press('Escape');
    await this.page.keyboard.press('Escape');
    await this.page.keyboard.press('Control+k');
    await this.page.keyboard.press('Control+w');
    await expect(this.page.locator('.tab')).toHaveCount(0);
    await expect(this.page.locator('.editor-group')).toHaveCount(1);
  }

  async cssVar(name: string): Promise<string> {
    return this.page.evaluate((n) => getComputedStyle(document.documentElement).getPropertyValue(n).trim(), name);
  }

  async close(): Promise<void> {
    await this.app.close();
    fs.rmSync(this.root, { recursive: true, force: true });
  }
}

export const test = base.extend<object, { scrub: Scrub }>({
  scrub: [async ({}, use) => {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'scrub-e2e-'));
    const project = path.join(root, 'project');
    fs.mkdirSync(path.join(project, 'data'), { recursive: true });
    fs.writeFileSync(path.join(project, 'analysis.scrub'), ANALYSIS_SCRUB);
    fs.writeFileSync(path.join(project, 'notes.txt'), 'plain notes\n');
    fs.writeFileSync(path.join(project, 'data', 'prices.csv'), 'time,close\n09:30:00,100\n09:31:00,101\n');

    // SCRUB_E2E_REAL=1 runs against the real engine (target/**/scrub.exe, or SCRUB_BIN) instead of the mock sidecar,
    // with the config folder redirected so the developer's own settings are never read or written.
    // SCRUB_E2E_EXE=<path to Scrub.exe> additionally launches the packaged app (implies the real engine), which proves
    // the installer layout (resources/bin, runtime, stdlib, docs) is found.
    const exe = process.env.SCRUB_E2E_EXE;
    const real = process.env.SCRUB_E2E_REAL === '1' || !!exe;
    const app = await electron.launch({
      ...(exe ? { executablePath: exe } : {}),
      args: [...(exe ? [] : [path.join(APP_DIR, 'dist', 'main', 'main.js')]), ...(real ? [] : ['--mock']), `--user-data-dir=${path.join(root, 'user-data')}`, project],
      cwd: APP_DIR,
      env: {
        ...process.env,
        SCRUB_E2E: '1',
        SCRUB_MOCK_DIR: path.join(root, 'mock-state'),
        ...(real ? { SCRUB_CONFIG_DIR: path.join(root, 'config') } : {}),
      } as Record<string, string>,
    });
    const page = await app.firstWindow();
    await page.waitForSelector('body.ready', { timeout: 30_000 });
    const scrub = new Scrub(app, page, project, root);
    await use(scrub);
    await scrub.close();
  }, { scope: 'worker', timeout: 60_000 }],
});

/** Quick Open by name; retried because a file created a moment ago reaches the file index through the watcher. */
export async function quickOpen(page: Page, name: string): Promise<void> {
  await expect(async () => {
    await page.keyboard.press('Escape');
    await page.keyboard.press('Control+p');
    await page.locator('.quick-input .qi-input').fill(name);
    // the highlighted row must be the file itself, not a fuzzy match that is already indexed
    await expect(page.locator('.quick-input .qi-row.active', { hasText: name })).toBeVisible({ timeout: 2_000 });
  }).toPass({ timeout: 20_000 });
  await page.keyboard.press('Enter');
}

export { expect };
