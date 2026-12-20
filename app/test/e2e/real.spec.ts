// Runs against the real engine only: SCRUB_E2E_REAL=1 npm run test:e2e -- real   (needs a built target/**/scrub.exe and zig).
import fs from 'node:fs';
import path from 'node:path';
import type { Page } from '@playwright/test';
import { expect, quickOpen, test } from './fixtures.ts';

/** Number of non-transparent pixels on the first canvas matching `selector` (0 when nothing was drawn). */
async function painted(page: Page, selector: string): Promise<number> {
  return page.locator(selector).first().evaluate((el) => {
    const c = el as HTMLCanvasElement;
    const ctx = c.getContext('2d');
    if (!ctx || !c.width || !c.height) return 0;
    const d = ctx.getImageData(0, 0, c.width, c.height).data;
    let n = 0;
    for (let i = 3; i < d.length; i += 4) if (d[i]) n++;
    return n;
  });
}

const REPO = path.resolve(__dirname, '..', '..', '..');
const MINI = fs.readFileSync(path.join(REPO, 'tests', 'lang', 'data', 'mini.csv'), 'utf8');
const NOTEBOOK = [
  '#%% scrub-notebook v1',
  '#%% markdown',
  '# Demo notebook',
  'Rows and a chart from `prices.csv`.',
  '#%% code',
  'load "prices.csv" as px;',
  'say "rows {count(px)}";',
  '#%% code',
  'plot candles px;',
  '#%% code',
  'show px;',
  '',
].join('\n');

test.skip(process.env.SCRUB_E2E_REAL !== '1' && !process.env.SCRUB_E2E_EXE, 'needs the real engine');

test.describe('real engine', () => {
  test('a notebook runs all cells and shows text, a plot and a table', async ({ scrub }) => {
    test.setTimeout(200_000);
    const { page } = scrub;
    page.on('crash', () => console.log('[crash] renderer crashed'));
    await scrub.reset();
    fs.writeFileSync(scrub.file('prices.csv'), MINI);
    fs.writeFileSync(scrub.file('nb.scrubnb'), NOTEBOOK);
    await quickOpen(page, 'nb.scrubnb');
    await expect(page.locator('.nb-cell')).toHaveCount(4);
    await page.screenshot({ path: 'test-results/nb-opened.png' });

    await scrub.runCommand('Notebook: Run All Cells');
    try {
      await expect(page.locator('.nb-cell .nb-outputs', { hasText: 'rows 12' })).toHaveCount(1, { timeout: 90_000 });
    } catch (e) {
      await page.screenshot({ path: 'test-results/nb-timeout.png' });
      throw e;
    }
    await expect.poll(() => painted(page, '.fx-output-plot .fx-plot-stage canvas:first-child')).toBeGreaterThan(1000);
    await expect(page.locator('.fx-output-table .fx-count')).toContainText('12 rows');
    await page.waitForTimeout(1500);
    await expect(page.getByText('Cannot show this plot')).toHaveCount(0);
    await page.screenshot({ path: 'test-results/nb-ran.png' });
  });

  test('F5 runs a script: output, a plot drawn with `using`, and a data viewer for the CSV', async ({ scrub }) => {
    test.setTimeout(200_000);
    const { page } = scrub;
    await scrub.reset();
    fs.writeFileSync(scrub.file('prices.csv'), MINI);
    fs.writeFileSync(scrub.file('p.scrub'), 'load "prices.csv" as px;\nsay "closing mean {mean(px.close)}";\nplot line px using time_, close;\n');
    await quickOpen(page, 'p.scrub');
    await expect(page.locator('.tab.active .tab-label')).toHaveText('p.scrub');
    await page.keyboard.press('F5');
    await expect(page.locator('.fx-plot-stage canvas:visible').first()).toBeVisible({ timeout: 150_000 });
    await expect.poll(() => painted(page, '.fx-plot-stage canvas:visible'), { timeout: 20_000 }).toBeGreaterThan(1000);
    await page.getByRole('tab', { name: /output/i }).click();
    await expect(page.locator('.output-view, .log-view').first()).toContainText('closing mean 105.5');
    await page.screenshot({ path: 'test-results/script-run.png' });

    // The CSV opens in the data viewer: header row, 12 data rows.
    await quickOpen(page, 'prices.csv');
    await expect(page.locator('.fx-dataview')).toBeVisible({ timeout: 30_000 });
    await expect(page.locator('.fx-dataview')).toContainText('2024-03-15 09:30');
    await expect(page.locator('.fx-dataview')).toContainText('12 rows, 6 columns');
    await page.screenshot({ path: 'test-results/data-viewer.png' });
  });

  test('docs search finds a function by what it does and shows its formula', async ({ scrub }) => {
    test.setTimeout(120_000);
    const { page } = scrub;
    await scrub.reset();
    await page.keyboard.press('Control+Shift+D');
    const box = page.locator('.fx-docs input[type="search"], .fx-docs input[type="text"], .fx-docs-head input').first();
    await expect(box).toBeVisible({ timeout: 30_000 });
    await box.fill('moving average');
    await expect(page.locator('.fx-docs')).toContainText(/sma|exponential moving average/i, { timeout: 20_000 });
    await page.screenshot({ path: 'test-results/docs-search.png' });
  });

  test('a guide found by search opens with Read the page', async ({ scrub }) => {
    test.setTimeout(120_000);
    const { page } = scrub;
    await scrub.reset();
    await page.keyboard.press('Control+Shift+D');
    await page.locator('.fx-docs input').first().fill('getting started');
    const card = page.locator('.view-body.active article', { hasText: 'guide' }).filter({ hasText: 'Getting started' }).first();
    await card.getByRole('button', { name: 'Read the page' }).click();
    await expect(page.locator('.fx-docs-page h1').first()).toContainText('Getting started', { timeout: 30_000 });
  });
});
