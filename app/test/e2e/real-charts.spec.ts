// Real engine: every built-in chart type draws something in the Plots panel (the corpus script plots all sixteen,
// plus three optional-column variants). A chart that fails to parse or to resolve its columns shows an error message
// instead of a canvas; a chart that parses but draws nothing leaves the canvas empty.
//   SCRUB_E2E_REAL=1 npm run test:e2e -- real-charts
import fs from 'node:fs';
import path from 'node:path';
import { expect, quickOpen, test } from './fixtures.ts';

const REPO = path.resolve(__dirname, '..', '..', '..');
const MINI = fs.readFileSync(path.join(REPO, 'tests', 'lang', 'data', 'mini.csv'), 'utf8');
const SCRIPT = fs
  .readFileSync(path.join(REPO, 'tests', 'lang', 'cases', 'charts_all.scrub'), 'utf8')
  .replace('"../data/mini.csv"', '"prices.csv"');

test.skip(process.env.SCRUB_E2E_REAL !== '1' && !process.env.SCRUB_E2E_EXE, 'needs the real engine');

test('every built-in chart type draws pixels', async ({ scrub }) => {
  test.setTimeout(240_000);
  const { page } = scrub;
  await scrub.reset();
  fs.writeFileSync(scrub.file('prices.csv'), MINI);
  fs.writeFileSync(scrub.file('charts.scrub'), SCRIPT);
  fs.mkdirSync('test-results/charts', { recursive: true });

  await quickOpen(page, 'charts.scrub');
  await expect(page.locator('.editor-group.active-group .tab.active .tab-label')).toHaveText('charts.scrub');
  await page.keyboard.press('F5');

  const items = page.locator('.fx-plots-item');
  await expect(items).toHaveCount(19, { timeout: 200_000 });
  const results: string[] = [];
  const hashes = new Set<string>();
  for (let i = 0; i < 19; i++) {
    await items.nth(i).click();
    const stage = page.locator('.fx-plots-main .fx-plot-stage');
    await expect(stage).toBeVisible();
    const title = ((await items.nth(i).textContent()) ?? `chart ${i}`).trim();
    // Measure the canvas: pixels that differ from the corner pixel, and a hash of the whole canvas.
    const measure = () =>
      page.locator('.fx-plots-main .fx-plot-stage canvas:visible').first().evaluate((el) => {
        const c = el as HTMLCanvasElement;
        const ctx = c.getContext('2d');
        if (!ctx || !c.width || !c.height) return { n: 0, h: '' };
        const d = new Uint32Array(ctx.getImageData(0, 0, c.width, c.height).data.buffer);
        const bg = d[0];
        let k = 0;
        let h = 2166136261;
        for (let j = 0; j < d.length; j++) {
          if (d[j] !== bg) k++;
          h = Math.imul(h ^ d[j], 16777619) >>> 0;
        }
        return { n: k, h: String(h) };
      });
    // Wait until the canvas has something on it and then stops changing (the first paint follows the data load,
    // and a later repaint can still follow it).
    let n = 0;
    let hash = '';
    await expect
      .poll(async () => {
        const a = await measure();
        await page.waitForTimeout(700);
        const b = await measure();
        n = b.n;
        hash = b.h;
        return a.h === b.h ? n : 0;
      }, { message: `chart "${title}" painted nothing or never settled`, timeout: 20_000 })
      .toBeGreaterThan(300);
    hashes.add(hash);
    await expect(page.locator('.fx-plots-main')).not.toContainText('Cannot show this plot');
    results.push(`${String(i).padStart(2)} ${title.padEnd(28)} ${n} px`);
    await page.locator('.fx-plots-main').screenshot({ path: `test-results/charts/${String(i).padStart(2, '0')}-${title.replace(/[^a-z0-9]+/gi, '_')}.png` });
  }
  console.log(results.join('\n'));
  // All nineteen plots look different: band, dots and box are each plotted twice, once with an optional column
  // (mid, size, group) that changes the picture.
  expect(hashes.size).toBe(19);
});
