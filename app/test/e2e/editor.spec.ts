import fs from 'node:fs';
import { ANALYSIS_SCRUB, expect, test } from './fixtures.ts';

test.describe('editor', () => {
  test.beforeEach(async ({ scrub }) => { await scrub.reset(); });

  test('editing a .scrub file shows a diagnostic marker, a Problems entry and a dirty tab', async ({ scrub }) => {
    const { page } = scrub;
    await scrub.openFromExplorer('analysis.scrub');
    await page.locator('.editor-group.active-group .monaco-editor .view-lines').click();
    await page.keyboard.press('Control+End');
    // The mock checker flags the word ERROR (code E_MOCK) after the 250 ms debounce.
    await page.keyboard.type('\nERROR');
    await expect(page.locator('.tab.active.dirty')).toBeVisible();
    await expect(page.locator('.monaco-editor .squiggly-error').first()).toBeVisible();

    await page.keyboard.press('Control+Shift+M');
    const problem = page.locator('.panel .problem.error', { hasText: 'mock error marker' });
    await expect(problem).toBeVisible();

    // Saving clears the dirty marker and writes the file.
    await page.locator('.editor-group.active-group .monaco-editor .view-lines').click();
    await page.keyboard.press('Control+s');
    await expect(page.locator('.tab.dirty')).toHaveCount(0);
    expect(fs.readFileSync(scrub.file('analysis.scrub'), 'utf8')).toContain('ERROR');

    // Put the project file back for the other specs.
    fs.writeFileSync(scrub.file('analysis.scrub'), ANALYSIS_SCRUB);
  });

  test('a preview tab becomes permanent when opened twice', async ({ scrub }) => {
    const { page } = scrub;
    await scrub.openFromExplorer('notes.txt');
    await expect(page.locator('.tab.active.preview')).toBeVisible();
    await page.locator('.tab.active').dblclick();
    await expect(page.locator('.tab.active.preview')).toHaveCount(0);
  });

  test('quick open finds a file by fuzzy name', async ({ scrub }) => {
    const { page } = scrub;
    await page.keyboard.press('Control+p');
    await expect(page.locator('.quick-input .qi-input')).toBeVisible();
    await page.keyboard.type('anls');
    await expect(page.locator('.quick-input .qi-row.active .qi-label')).toContainText('analysis.scrub');
    await page.keyboard.press('Enter');
    await expect(page.locator('.tab.active .tab-label')).toHaveText('analysis.scrub');
  });

  test('splitting the editor creates a second group and closing its last tab removes it', async ({ scrub }) => {
    const { page } = scrub;
    await scrub.openFromExplorer('analysis.scrub');
    await expect(page.locator('.editor-group')).toHaveCount(1);
    await page.keyboard.press('Control+\\');
    await expect(page.locator('.editor-group')).toHaveCount(2);
    await expect(page.locator('.editor-group .tab .tab-label', { hasText: 'analysis.scrub' })).toHaveCount(2);
    await expect(page.locator('.grid-split .sash')).toHaveCount(1);
    await page.keyboard.press('Control+w');
    await expect(page.locator('.editor-group')).toHaveCount(1);
  });
});
