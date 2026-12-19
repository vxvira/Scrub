import { expect, test } from './fixtures.ts';

test.describe('boot', () => {
  test('the workbench starts against the mock sidecar', async ({ scrub }) => {
    const { page } = scrub;
    await expect(page.locator('.workbench')).toBeVisible();
    await expect(page.locator('.activitybar .ab-item')).not.toHaveCount(0);
    await expect(page.locator('.menubar .menu-btn').first()).toBeVisible();
    const status = await page.locator('.statusbar').boundingBox();
    expect(status?.height).toBe(22);
    // The engine came up: no "engine stopped" toast, and the status bar shows no engine problem.
    await expect(page.locator('.toast.error')).toHaveCount(0);
    await expect(page.locator('.statusbar .tone-error')).toHaveCount(0);
  });

  test('the launch folder is open: title, explorer tree and welcome tab', async ({ scrub }) => {
    const { page } = scrub;
    await expect(page.locator('.tb-title')).toContainText('project');
    const tree = page.locator('.explorer .tree-label');
    await expect(tree.filter({ hasText: /^analysis\.scrub$/ })).toBeVisible();
    await expect(tree.filter({ hasText: /^notes\.txt$/ })).toBeVisible();
    await expect(tree.filter({ hasText: /^data$/ })).toBeVisible();
    // Nothing was open yet, so the Welcome page is the first tab.
    await expect(page.locator('.tab .tab-label', { hasText: 'Welcome' })).toBeVisible();
  });

  test('a folder expands lazily in the explorer', async ({ scrub }) => {
    const { page } = scrub;
    await page.locator('.explorer .tree-row', { has: page.locator('.tree-label', { hasText: /^data$/ }) }).click();
    await expect(page.locator('.explorer .tree-label', { hasText: /^prices\.csv$/ })).toBeVisible();
    await page.locator('.explorer .tree-row', { has: page.locator('.tree-label', { hasText: /^data$/ }) }).click();
    await expect(page.locator('.explorer .tree-label', { hasText: /^prices\.csv$/ })).toHaveCount(0);
  });
});
