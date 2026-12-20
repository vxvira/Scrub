// Real engine, second set: terminal (real PTY), Datasets / Variables views, column map editor with its live excerpt.
//   SCRUB_E2E_REAL=1 npm run test:e2e -- real-tools      (or SCRUB_E2E_EXE=<Scrub.exe> for the packaged app)
import fs from 'node:fs';
import path from 'node:path';
import type { Page } from '@playwright/test';
import { expect, quickOpen, test } from './fixtures.ts';

const REPO = path.resolve(__dirname, '..', '..', '..');
const MINI = fs.readFileSync(path.join(REPO, 'tests', 'lang', 'data', 'mini.csv'), 'utf8');

test.skip(process.env.SCRUB_E2E_REAL !== '1' && !process.env.SCRUB_E2E_EXE, 'needs the real engine');

test.describe('real engine: tools', () => {
  test('the terminal is a real shell in the project folder', async ({ scrub }) => {
    test.setTimeout(90_000);
    const { page } = scrub;
    await scrub.reset();
    await page.keyboard.press('Control+`');
    const rows = page.locator('.terminal-instance .xterm-rows').first();
    await expect(rows).toBeVisible();
    // A prompt that names the project folder proves the shell started there. Git Bash is the default when installed.
    await expect(rows).toContainText('project', { timeout: 30_000 });
    const prompt = (await rows.textContent()) ?? '';
    const bash = /MINGW|\$\s*$/.test(prompt) || /MINGW/.test(prompt);
    const [cmd, expected] = bash ? ["echo he''llo", 'hello'] : /PS /.test(prompt) ? ["Write-Output ('he'+'llo')", 'hello'] : ['echo he^llo', 'hello'];
    await page.locator('.terminal-instance .xterm-helper-textarea').first().focus();
    await page.keyboard.type(cmd);
    await page.keyboard.press('Enter');
    await expect(rows).toContainText(expected, { timeout: 15_000 });
    await page.screenshot({ path: 'test-results/real-terminal.png' });
    await page.keyboard.press('Control+`');
  });

  test('Datasets lists the data files; Variables lists what a notebook created', async ({ scrub }) => {
    test.setTimeout(180_000);
    const { page } = scrub;
    await scrub.reset();
    fs.writeFileSync(scrub.file('prices.csv'), MINI);
    fs.writeFileSync(scrub.file('vars.scrubnb'), [
      '#%% scrub-notebook v1', '#%% code', 'load "prices.csv" as px;', 'cap = 42;', 'say "cap {cap}";', '',
    ].join('\n'));

    await page.locator('.activitybar [aria-label="Datasets"]').click();
    await expect(page.locator('.view-body.active .fx-side')).toContainText('prices.csv', { timeout: 15_000 });

    await quickOpen(page, 'vars.scrubnb');
    await expect(page.locator('.nb-cell')).toHaveCount(1, { timeout: 15_000 });
    await scrub.runCommand('Notebook: Run All Cells');
    await expect(page.locator('.nb-cell .nb-outputs')).toContainText('cap 42', { timeout: 150_000 });

    await page.locator('.activitybar [aria-label="Variables"]').click();
    const side = page.locator('.view-body.active .fx-side');
    await expect(side).toContainText('cap', { timeout: 15_000 });
    await expect(side).toContainText('int');
    await page.screenshot({ path: 'test-results/real-variables.png' });

    // The notebook's dataset shows up in Datasets as well.
    await page.locator('.activitybar [aria-label="Datasets"]').click();
    await expect(page.locator('.view-body.active .fx-side')).toContainText('Loaded in the notebook', { timeout: 15_000 });
    await expect(page.locator('.view-body.active .fx-side')).toContainText('px');
    await page.screenshot({ path: 'test-results/real-datasets.png' });
  });

  test('a column map shows the mapped columns beside an excerpt of the file', async ({ scrub }) => {
    test.setTimeout(90_000);
    const { page } = scrub;
    await scrub.reset();
    fs.writeFileSync(scrub.file('ticks.csv'), 'stamp,px,qty\n2024-03-15 09:30:00,100.5,3\n2024-03-15 09:30:01,100.75,5\n');
    fs.writeFileSync(scrub.file('ticks.csv.scrubmap'), 'version = 1\n\n[columns]\nstamp = "clock"\npx = "price"\n');

    await quickOpen(page, 'ticks.csv.scrubmap');
    const editor = page.locator('.fx-mapeditor');
    await expect(editor).toBeVisible({ timeout: 15_000 });
    // Registered names (clock, price) and the file's own header names both appear; the excerpt shows the data.
    await expect(editor).toContainText('clock', { timeout: 30_000 });
    await expect(editor).toContainText('price');
    await expect(editor).toContainText('100.75');
    await page.screenshot({ path: 'test-results/real-scrubmap.png' });
  });

  test('a notebook calls functions from a Python file and uses lists and tuples they return', async ({ scrub }) => {
    test.setTimeout(240_000);
    const { page } = scrub;
    await scrub.reset();
    fs.writeFileSync(scrub.file('prices.csv'), MINI);
    fs.writeFileSync(scrub.file('helpers.py'), [
      'def mean_gap(xs: list[float], n: int) -> float:',
      '    return sum(xs[-n:]) / n - sum(xs) / len(xs)',
      '',
      'def spread(xs: list[float]) -> tuple[float, float]:',
      '    return float(min(xs)), float(max(xs))',
      '',
      'def doubled(xs: list[float]) -> list[float]:',
      '    return [x * 2 for x in xs]',
      '',
    ].join('\n'));
    fs.writeFileSync(scrub.file('py.scrubnb'), [
      '#%% scrub-notebook v1',
      '#%% code',
      'load "prices.csv" as px;',
      'use python "helpers.py" as helpers;',
      'lo, hi = helpers.spread(px.close);',
      'say "spread {lo} to {hi}";',
      'd = helpers.doubled(px.close);',
      'say "first doubled {d at 0}";',
      'say "gap {helpers.mean_gap(px.close, 3)}";',
      '',
    ].join('\n'));
    await quickOpen(page, 'py.scrubnb');
    await expect(page.locator('.nb-cell')).toHaveCount(1, { timeout: 15_000 });
    await scrub.runCommand('Notebook: Run All Cells');
    const out = page.locator('.nb-cell .nb-outputs');
    await expect(out).toContainText('spread 100 to 111', { timeout: 200_000 });
    await expect(out).toContainText('first doubled 200');
    // mean of the last three closes (110, 109, 111) is 110 and the mean of all twelve is 105.5, so the gap is 4.5
    await expect(out).toContainText('gap 4.5');
    await page.screenshot({ path: 'test-results/real-python.png' });
  });
});
