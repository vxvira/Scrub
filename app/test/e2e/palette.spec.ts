import { expect, test } from './fixtures.ts';

test.describe('command palette and themes', () => {
  test.beforeEach(async ({ scrub }) => { await scrub.reset(); });

  test('the command palette opens, filters and closes with Escape', async ({ scrub }) => {
    const { page } = scrub;
    await scrub.openPalette();
    await expect(page.locator('.quick-input .qi-input')).toHaveValue(/^>/);
    await expect(page.locator('.quick-input .qi-row').first()).toBeVisible();
    await page.keyboard.type('color theme');
    await expect(page.locator('.quick-input .qi-row.active .qi-label')).toContainText('Color Theme');
    await page.keyboard.press('Escape');
    await expect(page.locator('.quick-input')).toHaveCount(0);
  });

  test('switching the color theme changes --background and persists the choice', async ({ scrub }) => {
    const { page } = scrub;
    const dark = await scrub.cssVar('--background');
    expect(dark).toMatch(/^#[0-9a-f]{6}$/i);

    const picker = page.locator('.quick-input .qi-input[placeholder^="Select Color Theme"]');
    await scrub.runCommand('Preferences: Color Theme');
    await expect(picker).toBeVisible(); // the palette hands over to the theme picker before typing starts
    await page.keyboard.type('Scrub Light');
    await expect(page.locator('.quick-input .qi-row.active .qi-label')).toHaveText('Scrub Light');
    // Moving the selection previews the theme before it is accepted.
    await expect.poll(() => scrub.cssVar('--background')).not.toBe(dark);
    await page.keyboard.press('Enter');
    await expect.poll(() => scrub.cssVar('--background')).toBe('#ffffff');
    await expect(page.locator('html')).toHaveAttribute('data-theme-base', 'light');

    // Esc reverts a preview.
    await scrub.runCommand('Preferences: Color Theme');
    await expect(picker).toBeVisible();
    await page.keyboard.type('Dracula');
    await expect.poll(() => scrub.cssVar('--background')).toBe('#282a36');
    await page.keyboard.press('Escape');
    await expect.poll(() => scrub.cssVar('--background')).toBe('#ffffff');

    // Back to the default for the other specs.
    await scrub.runCommand('Preferences: Color Theme');
    await expect(picker).toBeVisible();
    await page.keyboard.type('Scrub Dark');
    await page.keyboard.press('Enter');
    await expect.poll(() => scrub.cssVar('--background')).toBe(dark);
  });
});
