// Datasets view: a data file anywhere on the machine can be added by path.
import fs from 'node:fs';
import path from 'node:path';
import { expect, test } from './fixtures.ts';

test.describe('datasets by path', () => {
  test('a file outside the project is added by typing its path, survives a restart of the view, and can be removed', async ({ scrub }) => {
    const { page } = scrub;
    await scrub.reset();
    const outside = fs.mkdtempSync(path.join(path.dirname(scrub.project), 'elsewhere-'));
    const file = path.join(outside, 'far-away prices.csv');
    fs.writeFileSync(file, 'time,close\n09:30:00,1\n09:31:00,2\n');
    await page.locator('.activitybar [aria-label="Datasets"]').click();
    const side = page.locator('.view-body.active .fx-side');
    await expect(side).toContainText('prices.csv');
    await expect(side).not.toContainText('far-away');

    await page.locator('[title="Add a dataset by path..."]').click();
    await page.locator('.quick-input .qi-input').fill(`"${file}"`);
    await page.keyboard.press('Enter');
    const row = side.locator('.fx-row-item', { hasText: 'far-away prices.csv' });
    await expect(side.locator('.fx-side-head', { hasText: 'Added by path' })).toBeVisible();
    await expect(row).toBeVisible();

    // not a data file, and a file that does not exist, are refused with a message
    await page.locator('[title="Add a dataset by path..."]').click();
    await page.locator('.quick-input .qi-input').fill(path.join(outside, 'notes.txt'));
    await page.keyboard.press('Enter');
    await expect(page.locator('.toast, .notification').filter({ hasText: 'not a data file' }).first()).toBeVisible();
    await page.locator('[title="Add a dataset by path..."]').click();
    await page.locator('.quick-input .qi-input').fill(path.join(outside, 'nothing.csv'));
    await page.keyboard.press('Enter');
    await expect(page.locator('.toast, .notification').filter({ hasText: 'Cannot find' }).first()).toBeVisible();
    await expect(side.locator('.fx-row-item', { hasText: 'nothing.csv' })).toHaveCount(0);

    // opening it shows the data viewer
    await row.click();
    await expect(page.locator('.editor-group.active-group .tab.active .tab-label')).toHaveText('far-away prices.csv');

    // the list is remembered when the view is rebuilt
    await page.locator('.activitybar [aria-label="Explorer"]').click();
    await page.locator('.activitybar [aria-label="Datasets"]').click();
    await expect(side.locator('.fx-row-item', { hasText: 'far-away prices.csv' })).toBeVisible();

    // the load statement is a valid one-liner with forward slashes
    await row.hover();
    await row.locator('[title="Copy the load statement"]').click();
    await expect(page.locator('.toast, .notification').filter({ hasText: 'load "' }).first()).toContainText('far-away prices.csv" as far_away_prices;');

    await row.hover();
    await row.locator('[title="Remove from this list"]').click();
    await expect(row).toHaveCount(0);
    fs.rmSync(outside, { recursive: true, force: true });
    await page.locator('.activitybar [aria-label="Explorer"]').click(); // leave the side bar as other specs expect it
    await scrub.reset();
  });
});
