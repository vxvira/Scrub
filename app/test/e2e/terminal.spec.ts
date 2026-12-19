import { expect, test } from './fixtures.ts';

test.describe('terminal', () => {
  test('a terminal opens in the panel and runs a command', async ({ scrub }) => {
    const { page } = scrub;
    await page.keyboard.press('Control+`');
    const rows = page.locator('.terminal-instance .xterm-rows').first();
    await expect(rows).toBeVisible();
    // The mock prints "[mock pty] <shell>" first; pick a command that is valid in that shell and whose typed text
    // differs from its output, so a match proves the shell ran it.
    await expect(rows).toContainText('[mock pty]');
    const first = (await rows.textContent()) ?? '';
    const shell = /\[mock pty\]\s+(.+?)\s*(?:\r?\n|$)/.exec(first)?.[1]?.toLowerCase() ?? '';
    const [cmd, expected] = /powershell|pwsh/.test(shell) ? ["Write-Output ('he'+'llo')", 'hello']
      : /cmd(\.exe)?$/.test(shell) ? ['echo he^llo', 'hello']
        : ["echo he''llo", 'hello'];
    await page.locator('.terminal-instance .xterm-helper-textarea').first().focus();
    await page.keyboard.type(cmd);
    await page.keyboard.press('Enter');
    // Rows are separate elements, so their text is joined without line breaks; the typed text never contains the
    // expected word contiguously, so finding it proves the shell printed it.
    await expect(rows).toContainText(expected);
  });

  test('splitting adds a second terminal and the panel hides again', async ({ scrub }) => {
    const { page } = scrub;
    await scrub.runCommand('Terminal: Split Terminal');
    await expect(page.locator('.terminal-instance .xterm')).toHaveCount(2);
    await expect(page.locator('.terminal-list .terminal-tab')).toHaveCount(2);
    await page.keyboard.press('Control+`');
    await expect(page.locator('.panel')).toBeHidden();
  });
});
