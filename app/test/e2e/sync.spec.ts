// Device sync end to end with the real engine (SCRUB_E2E_REAL=1): the open Electron window shares its project, a second
// device (Node, speaking the same protocol) and a second Electron window in thin-client mode edit the same file live.
import { _electron as electron, type Page } from '@playwright/test';
import { spawn, type ChildProcess } from 'node:child_process';
import fs from 'node:fs';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import readline from 'node:readline';
import { expect, test } from './fixtures.ts';
import { HostStore, RemoteBackend, parsePairLink } from '../../src/main/remote.ts';

test.skip(process.env.SCRUB_E2E_REAL !== '1' && !process.env.SCRUB_E2E_EXE, 'needs the real engine');

const APP_DIR = path.resolve(__dirname, '..', '..');

function freePort(): Promise<number> {
  return new Promise((res) => {
    const s = net.createServer().listen(0, '127.0.0.1', () => { const p = (s.address() as net.AddressInfo).port; s.close(() => res(p)); });
  });
}

async function until(pred: () => boolean | Promise<boolean>, ms = 15_000): Promise<void> {
  const end = Date.now() + ms;
  while (!(await pred())) {
    if (Date.now() > end) throw new Error('timed out waiting for a condition');
    await new Promise((r) => setTimeout(r, 50));
  }
}

const editorText = (page: Page) => page.locator('.editor-group.active-group .monaco-editor .view-lines');

test.describe('device sync', () => {
  // other specs may have left the Datasets or Variables view in the side bar
  test.beforeEach(async ({ scrub }) => {
    await scrub.runCommand('Show Explorer');
    await expect(scrub.page.locator('.explorer .tree-row').first()).toBeVisible();
  });

  test('another device and this editor edit one file live, saves and disk changes reach everyone', async ({ scrub }) => {
    const { page } = scrub;
    const file = scrub.file('analysis.scrub');
    const original = fs.readFileSync(file, 'utf8');
    const port = await freePort();
    const work = fs.mkdtempSync(path.join(os.tmpdir(), 'scrub-sync-e2e-'));
    try {
      await page.evaluate((p) => window.scrub.rpc('host.start', { roots: [p.root], bind: 'local', port: p.port, name: 'E2E Host' }), { root: scrub.project, port });
      const { link } = await page.evaluate(() => window.scrub.rpc<{ link: string }>('host.newPairing', { role: 'control' }));
      const device = new RemoteBackend(new HostStore(path.join(work, 'hosts.json')), () => 'Node Device');
      const events: Array<[string, any]> = [];
      device.on('event', (n: string, p: unknown) => events.push([n, p]));
      await device.connectNew(parsePairLink(link));

      await scrub.openFromExplorer('analysis.scrub');
      const snap = () => device.request<{ rev: number; text: string }>('doc.snapshot', { path: file });
      const open = await device.request<{ rev: number; text: string }>('doc.open', { path: file });
      expect(open.text).toBe(original);

      // the other device types at the end: the editor shows it without anyone saving
      await device.request('doc.op', { path: file, rev: open.rev, ops: [open.text.length, '# from the other device\n'], opid: 'n1' });
      await expect(editorText(page)).toContainText('# from the other device');
      await expect(page.locator('.tab.active.dirty')).toBeVisible(); // it differs from the file on disk

      // typing in the editor reaches the other device
      await editorText(page).click();
      await page.keyboard.press('Control+End');
      await page.keyboard.type('typed_in_the_editor = 1');
      await until(async () => (await snap()).text.includes('typed_in_the_editor = 1'));

      // both at once: the editor types at the top while the device appends at the end, from the same old revision
      const base = (await snap()).rev;
      const before = (await snap()).text;
      await page.keyboard.press('Control+Home');
      await page.keyboard.type('# top\n');
      await device.request('doc.op', { path: file, rev: base, ops: [before.length, '\nend_marker = 2'], opid: 'n2' });
      await until(async () => { const t = (await snap()).text; return t.startsWith('# top\n') && t.endsWith('end_marker = 2'); });
      await expect(editorText(page)).toContainText('end_marker = 2');
      const final = (await snap()).text;

      // saving in the editor writes the merged text and the device is told
      await page.keyboard.press('Control+s');
      await expect(page.locator('.tab.dirty')).toHaveCount(0);
      expect(fs.readFileSync(file, 'utf8')).toBe(final);
      await until(() => events.some(([n]) => n === 'doc.saved'));

      // a save by the other device clears the dirty mark of the editor
      const s2 = await snap();
      await device.request('doc.op', { path: file, rev: s2.rev, ops: [s2.text.length, '\nlast = 3'], opid: 'n3' });
      await expect(page.locator('.tab.active.dirty')).toBeVisible();
      await device.request('doc.save', { path: file });
      await expect(page.locator('.tab.dirty')).toHaveCount(0);
      expect(fs.readFileSync(file, 'utf8')).toContain('last = 3');

      // an edit made on disk by some other program reaches the editor and the device
      fs.writeFileSync(file, 'fresh_from_disk = 1\n');
      await expect(editorText(page)).toContainText('fresh_from_disk = 1');
      await until(async () => (await snap()).text === 'fresh_from_disk = 1\n');
      await expect(page.locator('.tab.dirty')).toHaveCount(0);

      device.closeAll();
      await page.evaluate(() => window.scrub.rpc('host.stop'));
    } finally {
      fs.writeFileSync(file, original);
      fs.rmSync(work, { recursive: true, force: true });
      await scrub.reset();
    }
  });

  test('a second window pairs, works on the host, and its edits show up in the host window', async ({ scrub }) => {
    const { page } = scrub;
    const file = scrub.file('analysis.scrub');
    const original = fs.readFileSync(file, 'utf8');
    const port = await freePort();
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'scrub-thin-e2e-'));
    let thin: Awaited<ReturnType<typeof electron.launch>> | null = null;
    try {
      await page.evaluate((p) => window.scrub.rpc('host.start', { roots: [p.root], bind: 'local', port: p.port, name: 'E2E Host' }), { root: scrub.project, port });
      const { link } = await page.evaluate(() => window.scrub.rpc<{ link: string }>('host.newPairing', { role: 'control' }));
      await scrub.openFromExplorer('analysis.scrub');

      thin = await electron.launch({
        args: [path.join(APP_DIR, 'dist', 'main', 'main.js'), `--user-data-dir=${path.join(root, 'user-data')}`],
        cwd: APP_DIR,
        env: { ...process.env, SCRUB_E2E: '1', SCRUB_CONFIG_DIR: path.join(root, 'config') } as Record<string, string>,
      });
      const tp = await thin.firstWindow();
      await tp.waitForSelector('body.ready', { timeout: 30_000 });
      expect(await tp.evaluate(() => window.scrub.app.sync)).toBeNull();

      // pairing swaps the window over to the host (it reloads itself)
      await tp.evaluate((l) => window.scrub.rpc('sync.pair', { link: l }), link);
      await tp.waitForFunction(() => !!window.scrub.app.sync && document.body.classList.contains('ready'), null, { timeout: 30_000 });
      const sync = await tp.evaluate(() => window.scrub.app.sync);
      expect(sync).toMatchObject({ mode: 'remote', state: 'connected', name: 'E2E Host', role: 'control' });
      await expect(tp.locator('.statusbar')).toContainText('E2E Host');

      // the explorer shows the host's folder and the file opens with the host's text
      const row = tp.locator('.explorer .tree-row', { has: tp.locator('.tree-label', { hasText: /^analysis\.scrub$/ }) });
      await row.click();
      await expect(tp.locator('.editor-group.active-group .tab.active .tab-label')).toHaveText('analysis.scrub');
      await expect(editorText(tp)).toContainText('close_avg = mean(close)');

      // typing in the thin window appears in the host window, live
      await editorText(tp).click();
      await tp.keyboard.press('Control+End');
      await tp.keyboard.type('from_the_thin_client = 1');
      await expect(editorText(page)).toContainText('from_the_thin_client = 1');
      // and back
      await editorText(page).click();
      await page.keyboard.press('Control+Home');
      await page.keyboard.type('# from the host\n');
      await expect(editorText(tp)).toContainText('# from the host');

      // saving in the thin window writes the file on the host
      await tp.keyboard.press('Control+s');
      await expect(tp.locator('.tab.dirty')).toHaveCount(0);
      await expect(page.locator('.tab.dirty')).toHaveCount(0);
      const saved = fs.readFileSync(file, 'utf8');
      expect(saved).toContain('from_the_thin_client = 1');
      expect(saved.startsWith('# from the host\n')).toBe(true);

      // going back to this device
      await tp.evaluate(() => window.scrub.rpc('sync.disconnect'));
      await tp.waitForFunction(() => window.scrub.app.sync === null && document.body.classList.contains('ready'), null, { timeout: 30_000 });
    } finally {
      await thin?.close().catch(() => undefined);
      fs.rmSync(root, { recursive: true, force: true });
      await page.evaluate(() => window.scrub.rpc('host.stop')).catch(() => undefined);
      fs.writeFileSync(file, original);
      await scrub.reset();
    }
  });

  // ---------------------------------------------------------------------------------------------------------------
  // a headless host on another "machine": connection loss and a restarted host

  const REPO = path.resolve(APP_DIR, '..');
  const BIN = process.env.SCRUB_BIN ?? path.join(REPO, 'target', 'dev', 'debug', process.platform === 'win32' ? 'scrub.exe' : 'scrub');

  async function startHeadless(cfg: string, share: string, port: number): Promise<{ child: ChildProcess; link: string }> {
    const child = spawn(BIN, ['host', '--root', share, '--bind', 'local', '--port', String(port), '--name', 'Far Host'], {
      env: { ...process.env, SCRUB_CONFIG_DIR: cfg, SCRUB_HOME: REPO }, stdio: ['pipe', 'pipe', 'ignore'],
    });
    const rl = readline.createInterface({ input: child.stdout! });
    const link = await new Promise<string>((resolve, reject) => {
      const to = setTimeout(() => reject(new Error('the headless host printed no pairing link')), 20_000);
      rl.on('line', (l) => { if (l.startsWith('scrub://pair')) { clearTimeout(to); resolve(l); } });
    });
    return { child, link };
  }

  async function launchThin(root: string): Promise<{ app: Awaited<ReturnType<typeof electron.launch>>; page: Page }> {
    const app = await electron.launch({
      args: [path.join(APP_DIR, 'dist', 'main', 'main.js'), `--user-data-dir=${path.join(root, 'user-data')}`],
      cwd: APP_DIR,
      env: { ...process.env, SCRUB_E2E: '1', SCRUB_CONFIG_DIR: path.join(root, 'config') } as Record<string, string>,
    });
    const page = await app.firstWindow();
    await page.waitForSelector('body.ready', { timeout: 30_000 });
    return { app, page };
  }

  /** Closes a window without the "unsaved changes" question (nobody is there to answer it). */
  async function closeThin(t: { app: Awaited<ReturnType<typeof electron.launch>>; page: Page } | null): Promise<void> {
    if (!t) return;
    await t.page.evaluate(() => window.scrub.window.action('forceClose')).catch(() => undefined);
    await t.app.close().catch(() => undefined);
  }

  async function pairThin(page: Page, link: string): Promise<void> {
    await page.evaluate((l) => window.scrub.rpc('sync.pair', { link: l }), link);
    await page.waitForFunction(() => !!window.scrub.app.sync && document.body.classList.contains('ready'), null, { timeout: 30_000 });
  }

  test('edits made while the connection is down are merged with what happened on the host meanwhile', async () => {
    test.setTimeout(120_000);
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'scrub-drop-e2e-'));
    const share = path.join(root, 'share');
    fs.mkdirSync(share);
    const file = path.join(share, 'live.scrub');
    fs.writeFileSync(file, 'one = 1\ntwo = 2\n');
    const port = await freePort();
    const host = await startHeadless(path.join(root, 'hostcfg'), share, port);
    let thin: Awaited<ReturnType<typeof launchThin>> | null = null;
    let device: RemoteBackend | null = null;
    try {
      thin = await launchThin(path.join(root, 'thin'));
      await pairThin(thin.page, host.link);
      const tp = thin.page;
      await tp.locator('.explorer .tree-row', { has: tp.locator('.tree-label', { hasText: /^live\.scrub$/ }) }).click();
      await expect(editorText(tp)).toContainText('two = 2');

      // a second device (Node) joins the same document through its own pairing
      host.child.stdin!.write('pair control\n');
      const link2 = await new Promise<string>((resolve) => {
        const rl = readline.createInterface({ input: host.child.stdout! });
        rl.on('line', (l) => { if (l.startsWith('scrub://pair')) { rl.close(); resolve(l); } });
      });
      device = new RemoteBackend(new HostStore(path.join(root, 'hosts.json')), () => 'Node Device');
      await device.connectNew(parsePairLink(link2));
      const snap = () => device!.request<{ rev: number; text: string }>('doc.snapshot', { path: file });
      const first = await device.request<{ rev: number; text: string }>('doc.open', { path: file });

      // the link breaks; the thin window keeps working and says so
      await tp.evaluate(() => window.scrub.rpc('sync.debugDrop'));
      await expect(tp.locator('.statusbar')).toContainText('reconnecting');
      await editorText(tp).click();
      await tp.keyboard.press('Control+End');
      await tp.keyboard.type('typed_offline = 1');
      // meanwhile the other device changes the top of the file on the host
      await device.request('doc.op', { path: file, rev: first.rev, ops: ['# header\n', first.text.length], opid: 'd1' });

      // the connection returns by itself: both changes end up in the same text, on both sides, and in the file
      await expect(tp.locator('.statusbar')).not.toContainText('reconnecting', { timeout: 30_000 });
      await until(async () => { const t = (await snap()).text; return t.startsWith('# header\n') && t.includes('typed_offline = 1'); }, 30_000);
      await expect(editorText(tp)).toContainText('# header');
      await expect(editorText(tp)).toContainText('typed_offline = 1');
      await tp.keyboard.press('Control+s');
      await expect(tp.locator('.tab.dirty')).toHaveCount(0);
      const onDisk = fs.readFileSync(file, 'utf8');
      expect(onDisk.startsWith('# header\none = 1')).toBe(true);
      expect(onDisk).toContain('typed_offline = 1');
      expect((await snap()).text).toBe(onDisk);
    } finally {
      device?.closeAll();
      await closeThin(thin);
      host.child.kill();
      fs.rmSync(root, { recursive: true, force: true });
    }
  });

  test('a host that restarted loses unsaved edits of its devices only into an untitled copy, never silently', async () => {
    test.setTimeout(120_000);
    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'scrub-restart-e2e-'));
    const share = path.join(root, 'share');
    fs.mkdirSync(share);
    const file = path.join(share, 'live.scrub');
    fs.writeFileSync(file, 'alpha = 1\n');
    const port = await freePort();
    let host = await startHeadless(path.join(root, 'hostcfg'), share, port);
    let thin: Awaited<ReturnType<typeof launchThin>> | null = null;
    try {
      thin = await launchThin(path.join(root, 'thin'));
      await pairThin(thin.page, host.link);
      const tp = thin.page;
      await tp.locator('.explorer .tree-row', { has: tp.locator('.tree-label', { hasText: /^live\.scrub$/ }) }).click();
      await expect(editorText(tp)).toContainText('alpha = 1');
      await editorText(tp).click();
      await tp.keyboard.press('Control+End');
      await tp.keyboard.type('unsaved_work = 1');
      await expect(tp.locator('.tab.active.dirty')).toBeVisible();

      // the host process dies (its unsaved copy of the document is gone), the file on disk changes, the host comes back
      host.child.kill();
      await expect(tp.locator('.statusbar')).toContainText('reconnecting', { timeout: 30_000 });
      fs.writeFileSync(file, 'alpha = 1\nbeta = 2\n');
      host = await startHeadless(path.join(root, 'hostcfg'), share, port);

      // the window shows the host's text again, and what was typed is kept in a new untitled file
      await expect(tp.locator('.statusbar')).not.toContainText('reconnecting', { timeout: 30_000 });
      await expect(tp.locator('.tab .tab-label', { hasText: /^Untitled-/ })).toBeVisible({ timeout: 15_000 });
      await expect(tp.locator('.toast', { hasText: 'could not be merged' })).toBeVisible();
      await tp.locator('.tab .tab-label', { hasText: 'live.scrub' }).click();
      await expect(editorText(tp)).toContainText('beta = 2');
      await expect(editorText(tp)).not.toContainText('unsaved_work');
      await tp.locator('.tab .tab-label', { hasText: /^Untitled-/ }).click();
      await expect(editorText(tp)).toContainText('unsaved_work = 1');
    } finally {
      await closeThin(thin);
      host.child.kill();
      fs.rmSync(root, { recursive: true, force: true });
    }
  });
});
