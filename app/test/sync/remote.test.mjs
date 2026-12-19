// The Electron-side sync client (src/main/remote-link.ts + remote.ts) against a real `scrub host` process: pairing,
// certificate pinning, reconnect with the saved credentials, file operations, watches and the host-side sandbox.
// Needs the engine binary (target/dev/debug/scrub[.exe], or SCRUB_BIN); skipped when it is not built.
// Run: node --test app/test/sync/remote.test.mjs
import { test, before, after } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import readline from 'node:readline';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';

import { HostStore, RemoteBackend, parsePairLink, runsLocally, isLocalEngineEvent } from '../../src/main/remote.ts';
import { RemoteLink } from '../../src/main/remote-link.ts';

const REPO = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..', '..');
const exe = process.platform === 'win32' ? 'scrub.exe' : 'scrub';
const BIN = process.env.SCRUB_BIN ?? [path.join(REPO, 'target', 'dev', 'debug', exe), path.join(REPO, 'target', 'debug', exe), path.join(REPO, 'target', 'release', exe)].find((p) => fs.existsSync(p));
const skip = BIN ? false : 'the scrub engine is not built';

const WORK = fs.mkdtempSync(path.join(os.tmpdir(), 'scrub-remote-'));
const SHARE = path.join(WORK, 'share');
const HOSTCFG = path.join(WORK, 'hostcfg');
const SECRET = path.join(WORK, 'secret');
let host = null;
let port = 0;

function freePort() {
  return new Promise((res) => {
    const s = net.createServer().listen(0, '127.0.0.1', () => { const p = s.address().port; s.close(() => res(p)); });
  });
}

async function startHost() {
  const child = spawn(BIN, ['host', '--root', SHARE, '--bind', 'local', '--port', String(port), '--name', 'Test Host'], {
    env: { ...process.env, SCRUB_CONFIG_DIR: HOSTCFG, SCRUB_HOME: REPO },
    stdio: ['pipe', 'pipe', 'ignore'],
  });
  const rl = readline.createInterface({ input: child.stdout });
  const lines = [];
  const waiters = [];
  rl.on('line', (l) => { lines.push(l); for (const w of waiters.splice(0)) w(); });
  const next = async (pred, ms = 20_000) => {
    const end = Date.now() + ms;
    for (;;) {
      const i = lines.findIndex(pred);
      if (i >= 0) return lines.splice(0, i + 1).pop();
      if (Date.now() > end) throw new Error(`host printed nothing matching; got ${JSON.stringify(lines)}`);
      await new Promise((r) => { waiters.push(r); setTimeout(r, 200); });
    }
  };
  await next((l) => l.startsWith('Pairing link'));
  const link = await next((l) => l.startsWith('scrub://pair'));
  return { child, link, say: (s) => child.stdin.write(s + '\n') };
}

const stop = (h) => new Promise((res) => { h.child.once('exit', res); h.child.kill(); });
const until = async (pred, ms = 15_000) => {
  const end = Date.now() + ms;
  while (!pred()) {
    if (Date.now() > end) throw new Error('timed out waiting for a condition');
    await new Promise((r) => setTimeout(r, 50));
  }
};

before(async () => {
  fs.mkdirSync(SHARE, { recursive: true });
  fs.mkdirSync(SECRET, { recursive: true });
  fs.writeFileSync(path.join(SECRET, 'pw.txt'), 'hunter2');
  fs.writeFileSync(path.join(SHARE, 'a.scrub'), 'x = 1\ny = 2\n');
  if (BIN) {
    port = await freePort();
    host = await startHost();
  }
});

after(async () => {
  if (host) await stop(host);
  fs.rmSync(WORK, { recursive: true, force: true });
});

const crypt = { encrypt: (s) => Buffer.from(s).reverse().toString('base64'), decrypt: (b) => Buffer.from(b, 'base64').reverse().toString() };

test('routing rules', () => {
  for (const m of ['hello', 'format', 'config.load', 'catalog.search', 'docs.page', 'sidecar.status', 'sync.connect', 'host.start']) assert.equal(runsLocally(m), true, m);
  for (const m of ['run', 'run.stop', 'pty.open', 'doc.open', 'fs.readFile', 'diagnose', 'data.excerpt', 'toolchain.status', 'session.vars']) assert.equal(runsLocally(m), false, m);
  assert.equal(isLocalEngineEvent('run.stdout'), true);
  assert.equal(isLocalEngineEvent('pty.data'), true);
  assert.equal(isLocalEngineEvent('file.changed'), true);
  assert.equal(isLocalEngineEvent('sidecar.state'), false);
  assert.equal(isLocalEngineEvent('host.changed'), false);
});

test('pairing links parse and reject nonsense', () => {
  const l = parsePairLink('scrub://pair?h=192.168.1.5,fe80%3A%3A1&p=47615&fp=' + 'ab'.repeat(32) + '&t=tok&n=My%20PC');
  assert.deepEqual(l.hosts, ['192.168.1.5', 'fe80::1']);
  assert.equal(l.port, 47615);
  assert.equal(l.name, 'My PC');
  assert.throws(() => parsePairLink('http://x'), /starts with scrub/);
  assert.throws(() => parsePairLink('scrub://pair?h=a&p=1&fp=zz'), /fingerprint/);
  assert.throws(() => parsePairLink('scrub://pair?h=a&p=0&fp=' + 'ab'.repeat(32)), /port/);
});

test('pair, work on the host, stay inside the share, reconnect by saved credentials', { skip }, async () => {
  const store = new HostStore(path.join(WORK, 'hosts.json'), crypt);
  const be = new RemoteBackend(store, () => 'Test Laptop');
  const states = [];
  be.on('state', (s) => states.push(s.state));
  const events = [];
  be.on('event', (n, p) => events.push([n, p]));

  const summary = await be.connectNew(parsePairLink(host.link));
  assert.equal(summary.name, 'Test Host');
  assert.equal(summary.role, 'control');
  assert.deepEqual(states, ['connecting', 'connected']);
  assert.equal(be.active, true);
  assert.equal(path.resolve(be.roots[0]), path.resolve(SHARE));

  // credentials are stored sealed, never as the raw secret
  const saved = JSON.parse(fs.readFileSync(path.join(WORK, 'hosts.json'), 'utf8'));
  assert.match(saved.hosts[0].secret, /^enc:/);
  assert.equal(saved.auto, summary.id);

  // files
  const f = path.join(SHARE, 'a.scrub');
  assert.equal(await be.fs('readFile', [f, 'utf8']), 'x = 1\ny = 2\n');
  assert.deepEqual([...(await be.fs('readFile', [f, null]))].slice(0, 5), [...Buffer.from('x = 1')]);
  await be.fs('writeFile', [path.join(SHARE, 'b.bin'), new Uint8Array([0, 255, 7])]);
  assert.deepEqual([...fs.readFileSync(path.join(SHARE, 'b.bin'))], [0, 255, 7]);
  await be.fs('writeFile', [path.join(SHARE, 'c.txt'), 'héllo']);
  assert.equal(fs.readFileSync(path.join(SHARE, 'c.txt'), 'utf8'), 'héllo');
  assert.equal((await be.fs('stat', [f])).isFile, true);
  const names = (await be.fs('readDir', [SHARE])).map((e) => e.name).sort();
  assert.deepEqual(names, ['a.scrub', 'b.bin', 'c.txt']);
  await be.fs('mkdir', [path.join(SHARE, 'd', 'e'), { recursive: true }]);
  await be.fs('rename', [path.join(SHARE, 'c.txt'), path.join(SHARE, 'd', 'c.txt')]);
  await assert.rejects(be.fs('rename', [path.join(SHARE, 'b.bin'), path.join(SHARE, 'a.scrub')]), (e) => e.code === 'EEXIST');
  await assert.rejects(be.fs('readFile', [path.join(SHARE, 'nope'), 'utf8']), (e) => e.code === 'ENOENT');

  // the sandbox
  await assert.rejects(be.fs('readFile', [path.join(SECRET, 'pw.txt'), 'utf8']), (e) => e.code === 'E_FORBIDDEN');
  await assert.rejects(be.fs('readFile', [path.join(SHARE, '..', 'secret', 'pw.txt'), 'utf8']), (e) => e.code === 'E_FORBIDDEN');
  await assert.rejects(be.fs('remove', [SHARE, { trash: false, recursive: true }]), (e) => e.code === 'E_FORBIDDEN');
  assert.ok(fs.existsSync(SHARE));
  // a remote remove goes to the host's trash, not into the void
  await be.fs('remove', [path.join(SHARE, 'd', 'c.txt')]);
  assert.equal(fs.existsSync(path.join(SHARE, 'd', 'c.txt')), false);

  // the engine itself: a live document
  const open = await be.request('doc.open', { path: f });
  assert.equal(open.text, 'x = 1\ny = 2\n');
  assert.equal(open.rev, 0);

  // watching: a change made on the host reaches this device
  const id = await be.fs('watch', [[SHARE]]);
  fs.writeFileSync(path.join(SHARE, 'watched.txt'), 'hi');
  await until(() => events.some(([n, p]) => n === 'file.changed' && String(p.path).endsWith('watched.txt')));
  await be.fs('unwatch', [id]);

  // disconnect and come back with the saved credentials (the HMAC path, no pairing token)
  be.disconnect();
  assert.equal(be.state.state, 'local');
  assert.equal(store.auto, null);
  const again = await be.connectSaved(summary.id);
  assert.equal(again.id, summary.id);
  assert.equal(await be.fs('readFile', [f, 'utf8']), 'x = 1\ny = 2\n');
  be.disconnect();
});

test('a pairing link works once, and a different certificate is refused', { skip }, async () => {
  const store = new HostStore(path.join(WORK, 'hosts2.json'), crypt);
  const be = new RemoteBackend(store, () => 'Second');
  // the link of the previous test was spent
  await assert.rejects(be.connectNew(parsePairLink(host.link)), (e) => /denied|token|pair|expired|invalid/i.test(e.message));
  assert.equal(be.state.state, 'local');

  host.say('pair control');
  // read the fresh link from the live process output
  const link = await new Promise((resolve, reject) => {
    const to = setTimeout(() => reject(new Error('no new link')), 10_000);
    const rl = readline.createInterface({ input: host.child.stdout });
    rl.on('line', (l) => { if (l.startsWith('scrub://pair')) { clearTimeout(to); rl.close(); resolve(l); } });
  });
  const parsed = parsePairLink(link);
  const wrong = { ...parsed, fp: 'cd'.repeat(32) };
  await assert.rejects(be.connectNew(wrong), (e) => e.code === 'E_CERT');
  // the token survived the refused attempt (nothing was sent to the impostor), so the right certificate still works
  const ok = await be.connectNew(parsed);
  assert.equal(ok.role, 'control');
  be.disconnect(true);
  assert.equal(store.list().length, 0);
});

test('the connection recovers by itself after the host restarts', { skip }, async () => {
  host.say('pair control');
  const link = await new Promise((resolve, reject) => {
    const to = setTimeout(() => reject(new Error('no new link')), 10_000);
    const rl = readline.createInterface({ input: host.child.stdout });
    rl.on('line', (l) => { if (l.startsWith('scrub://pair')) { clearTimeout(to); rl.close(); resolve(l); } });
  });
  const store = new HostStore(path.join(WORK, 'hosts3.json'), crypt);
  const be = new RemoteBackend(store, () => 'Third');
  const states = [];
  be.on('state', (s) => states.push(s.state));
  await be.connectNew(parsePairLink(link));
  await stop(host);
  await until(() => be.state.state === 'reconnecting');
  await assert.rejects(be.request('doc.snapshot', { path: path.join(SHARE, 'a.scrub') }), (e) => e.code === 'E_DISCONNECTED');
  host = await startHost(); // same config dir and port: same certificate and the same paired devices
  await until(() => be.state.state === 'connected', 30_000);
  assert.equal(await be.fs('readFile', [path.join(SHARE, 'a.scrub'), 'utf8']), 'x = 1\ny = 2\n');
  assert.ok(states.includes('reconnecting'));

  // revoking the device on the host ends the session for good
  const revoked = new Promise((res) => be.once('revoked', res));
  const dev = JSON.parse(fs.readFileSync(path.join(HOSTCFG, 'sync', 'devices.json'), 'utf8'));
  const list = Array.isArray(dev) ? dev : dev.devices;
  host.say(`revoke ${list[list.length - 1].id}`);
  await Promise.race([revoked, new Promise((_, rej) => setTimeout(() => rej(new Error('the revoked device kept its session')), 30_000))]);
  assert.equal(be.state.state, 'local');
  assert.equal(store.list().length, 0);
  be.closeAll();
});

test('RemoteLink.connect needs a token or credentials', async () => {
  await assert.rejects(RemoteLink.connect({ hosts: ['127.0.0.1'], port: 1, fp: 'ab'.repeat(32), name: 'x' }), (e) => e.code === 'E_AUTH');
  await assert.rejects(RemoteLink.connect({ hosts: ['127.0.0.1'], port: 1, fp: 'ab'.repeat(32), name: 'x', pairToken: 't' }), (e) => e.code === 'E_CONNECT');
});
