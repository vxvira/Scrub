// Device sync commands and the status bar item (docs/SYNC.md): share this workspace, pair devices, connect to a host.

import { executeCommand, registerCommand, services } from '../api.ts';
import { basename } from '../lib/paths.ts';
import type { HostingInfo } from '../services/sync.ts';
import type { QuickItem } from '../workbench/quickinput.ts';

const CAT = 'Sync';
const HOSTING_KEY = 'sync.hosting';

interface SavedHostRow { id: string; name: string; hosts: string[]; port: number; role: string; lastUsed: number }
interface SyncStatusReply extends ScrubSyncStatus { hosts: SavedHostRow[]; deviceName: string; notice: string | null }

const call = <T>(method: string, params: object = {}) => services.rpc.call<T>(method, params);
const errText = (e: unknown) => (e as { message?: string })?.message ?? String(e);

function ago(ms: number): string {
  if (!ms) return 'never';
  const s = Math.max(0, Math.round((Date.now() - ms) / 1000));
  if (s < 60) return 'just now';
  if (s < 3600) return `${Math.floor(s / 60)} min ago`;
  if (s < 86400) return `${Math.floor(s / 3600)} h ago`;
  return `${Math.floor(s / 86400)} d ago`;
}

function inRemoteWindow(what: string): boolean {
  if (!services.sync.remote) return false;
  services.notifications.info(`${what} is done on the machine that hosts the files. This window is working on ${services.sync.status.name ?? 'a host'}.`, { id: 'sync:remote-only' });
  return true;
}

/** Shows a pairing link in an input box; Enter copies it. */
async function showLink(link: string, role: string, hosting: HostingInfo): Promise<void> {
  const where = (hosting.addresses ?? []).slice(0, 3).join(', ') || 'this computer';
  const text = await services.quickInput.input({
    prompt: `Pairing link (${role === 'view' ? 'view only' : 'can edit and run'}; valid 10 minutes, works once; reachable at ${where}). Enter copies it.`,
    value: link,
  });
  if (text === undefined) return;
  try {
    await navigator.clipboard.writeText(link);
    services.notifications.info('Pairing link copied. On the other device: Connect to Host... and paste it.', { id: 'sync:link', timeout: 6000 });
  } catch {
    services.notifications.warn('Could not copy the link. Select it in the box and copy it yourself.', { id: 'sync:link' });
  }
}

async function pickRole(): Promise<'control' | 'view' | undefined> {
  const items: Array<QuickItem & { data: 'control' | 'view' }> = [
    { label: 'Can edit and run', description: 'full access to the shared folder, can run code on this computer', icon: 'edit', data: 'control' },
    { label: 'View only', description: 'can read files and watch edits, cannot change or run anything', icon: 'eye', data: 'view' },
  ];
  return (await services.quickInput.pick({ placeholder: 'What may the other device do?', items }))?.data;
}

async function share(): Promise<void> {
  if (inRemoteWindow('Sharing')) return;
  const root = services.workspace.root;
  if (!root) {
    services.notifications.info('Open a folder first: it is the folder the other devices will work in.');
    return;
  }
  const info = services.sync.hosting;
  if (!info.running) {
    const go = await services.dialogs.confirm<boolean>({
      title: 'Share this workspace', severity: 'warning',
      message: `Let your other devices work in ${basename(root)}?`,
      detail: 'Code lives and runs on this computer. A device you pair can read and change every file in this folder and run programs on this computer, so pair only devices you own and keep pairing links private. The connection is encrypted and pinned to this computer\'s certificate; use it on your own network or a private network such as Tailscale, not on the open internet.',
      buttons: [{ label: 'Share', value: true, primary: true }, { label: 'Cancel', value: false }], cancelValue: false,
    });
    if (!go) return;
  }
  const role = await pickRole();
  if (!role) return;
  try {
    const st = await call<HostingInfo>('host.start', { roots: [root], bind: 'lan' });
    services.storage.set(HOSTING_KEY, { roots: [root], bind: 'lan' });
    const { link } = await call<{ link: string }>('host.newPairing', { role });
    await services.sync.refreshHosting();
    if (st.warning) services.notifications.warn(st.warning, { id: 'sync:warn' });
    await showLink(link, role, services.sync.hosting);
  } catch { /* shown by the rpc layer */ }
}

async function pairDevice(): Promise<void> {
  if (inRemoteWindow('Pairing a device')) return;
  if (!services.sync.hosting.running) { await share(); return; }
  const role = await pickRole();
  if (!role) return;
  try {
    const { link } = await call<{ link: string }>('host.newPairing', { role });
    await showLink(link, role, services.sync.hosting);
  } catch { /* shown */ }
}

async function stopSharing(): Promise<void> {
  if (!services.sync.hosting.running) { services.notifications.info('This workspace is not being shared.'); return; }
  const n = services.sync.hosting.connections?.length ?? 0;
  const ok = await services.dialogs.confirm<boolean>({
    title: 'Stop sharing', severity: 'warning',
    message: n > 0 ? `Disconnect ${n} device${n === 1 ? '' : 's'} and stop sharing?` : 'Stop sharing this workspace?',
    detail: 'Paired devices stay paired; they can connect again when you share again.',
    buttons: [{ label: 'Stop sharing', value: true, primary: true, danger: true }, { label: 'Cancel', value: false }], cancelValue: false,
  });
  if (!ok) return;
  services.storage.remove(HOSTING_KEY);
  try { await call('host.stop'); } catch { /* shown */ }
  await services.sync.refreshHosting();
}

async function devices(): Promise<void> {
  const info = await services.sync.refreshHosting();
  const list = info.devices ?? [];
  if (list.length === 0) { services.notifications.info('No device is paired yet. Use "Share This Workspace..." to make a pairing link.'); return; }
  const items: Array<QuickItem & { data: string }> = list.map((d) => ({
    label: d.name || d.id, description: `${d.role === 'view' ? 'view only' : 'can edit and run'}  ·  ${d.connected ? 'connected now' : `last seen ${ago(d.lastSeen)}`}`,
    icon: d.connected ? 'vm-running' : 'vm', data: d.id,
  }));
  const pick = await services.quickInput.pick({ placeholder: 'Paired devices. Pick one to revoke its access', items });
  if (!pick) return;
  const ok = await services.dialogs.confirm<boolean>({
    title: 'Revoke device', severity: 'warning', message: `Revoke access for ${pick.label}?`,
    detail: 'It is disconnected at once and has to be paired again with a new link.',
    buttons: [{ label: 'Revoke', value: true, primary: true, danger: true }, { label: 'Cancel', value: false }], cancelValue: false,
  });
  if (!ok) return;
  try { await call('host.revoke', { device: pick.data }); } catch { /* shown */ }
  await services.sync.refreshHosting();
}

async function connect(): Promise<void> {
  if (services.sync.remote) {
    services.notifications.info('Disconnect from the current host first.', { id: 'sync:busy' });
    return;
  }
  const st = await call<SyncStatusReply>('sync.status');
  const items: Array<QuickItem & { data: string }> = st.hosts.map((h) => ({
    label: h.name, description: `${h.hosts[0] ?? ''}:${h.port}  ·  ${h.role === 'view' ? 'view only' : 'can edit and run'}  ·  last used ${ago(h.lastUsed)}`, icon: 'remote', data: h.id,
  }));
  items.push({ label: 'Pair with a new link...', description: 'paste the link shown on the other computer', icon: 'add', data: '' });
  const pick = await services.quickInput.pick({ placeholder: 'Connect to a host', items });
  if (!pick) return;
  let link = '';
  if (!pick.data) {
    const text = await services.quickInput.input({
      prompt: 'Paste the pairing link from the other computer (starts with scrub://pair)',
      validate: (v) => (v.trim().startsWith('scrub://pair?') ? null : 'That is not a pairing link.'),
    });
    if (!text) return;
    link = text.trim();
  }
  // the window reloads into the host's workspace: finish what is open here first
  if (!(await services.editors.closeAll())) return;
  const progress = services.notifications.progress('Connecting...');
  try {
    if (link) await call('sync.pair', { link });
    else await call('sync.connect', { id: pick.data });
    progress.done();
  } catch (e) {
    progress.done();
    services.notifications.error(`Could not connect: ${errText(e)}`, { id: 'sync:connect', hint: (e as { hint?: string })?.hint });
  }
}

async function disconnect(): Promise<void> {
  if (!services.sync.remote) { services.notifications.info('This window is not connected to a host.'); return; }
  if (!(await services.editors.closeAll())) return;
  try { await call('sync.disconnect'); } catch { /* shown */ }
}

async function forgetHost(): Promise<void> {
  const st = await call<SyncStatusReply>('sync.status');
  if (st.hosts.length === 0) { services.notifications.info('No host is paired with this device.'); return; }
  const items: Array<QuickItem & { data: string }> = st.hosts.map((h) => ({ label: h.name, description: `${h.hosts[0] ?? ''}:${h.port}`, icon: 'remote', data: h.id }));
  const pick = await services.quickInput.pick({ placeholder: 'Forget a paired host (the host keeps this device in its list until you revoke it there)', items });
  if (!pick) return;
  if (services.sync.remote && st.hostId === pick.data && !(await services.editors.closeAll())) return;
  try { await call('sync.forget', { id: pick.data }); } catch { /* shown */ }
}

async function menu(): Promise<void> {
  const s = services.sync;
  const items: Array<QuickItem & { data: string }> = [];
  if (s.remote) {
    items.push({ label: 'Disconnect', description: `leave ${s.status.name ?? 'the host'} and work on this device again`, icon: 'debug-disconnect', data: 'sync.disconnect' });
    items.push({ label: 'Forget a Paired Host...', icon: 'trash', data: 'sync.forgetHost' });
  } else {
    if (s.hosting.running) {
      items.push({ label: 'Pair Another Device...', description: 'make a new pairing link', icon: 'add', data: 'sync.pairDevice' });
      items.push({ label: 'Manage Paired Devices...', icon: 'vm', data: 'sync.devices' });
      items.push({ label: 'Stop Sharing', icon: 'debug-stop', data: 'sync.stopSharing' });
    } else {
      items.push({ label: 'Share This Workspace...', description: 'let your other devices work here', icon: 'broadcast', data: 'sync.share' });
      items.push({ label: 'Manage Paired Devices...', icon: 'vm', data: 'sync.devices' });
    }
    items.push({ label: 'Connect to Host...', description: 'work on another computer\'s files and engine', icon: 'remote', data: 'sync.connect' });
  }
  const pick = await services.quickInput.pick({ placeholder: 'Sync', items });
  if (pick) await executeCommand(pick.data);
}

export function activateSyncCommands(): void {
  registerCommand('sync.share', share, { title: 'Share This Workspace...', category: CAT, keywords: ['host', 'pair', 'devices', 'remote'] });
  registerCommand('sync.pairDevice', pairDevice, { title: 'Pair a Device...', category: CAT, keywords: ['link', 'qr', 'code'] });
  registerCommand('sync.stopSharing', stopSharing, { title: 'Stop Sharing', category: CAT });
  registerCommand('sync.devices', devices, { title: 'Manage Paired Devices...', category: CAT, keywords: ['revoke'] });
  registerCommand('sync.connect', connect, { title: 'Connect to Host...', category: CAT, keywords: ['remote', 'pair', 'thin client'] });
  registerCommand('sync.disconnect', disconnect, { title: 'Disconnect from Host', category: CAT });
  registerCommand('sync.forgetHost', forgetHost, { title: 'Forget a Paired Host...', category: CAT });
  registerCommand('sync.menu', menu, { title: 'Sync Options...', category: CAT });

  // status bar -------------------------------------------------------------------------------------------------
  const item = services.statusBar.addItem({ id: 'sync', side: 'left', priority: 95, command: 'sync.menu', text: '', visible: false });
  const render = () => {
    const s = services.sync;
    if (s.remote) {
      const name = s.status.name ?? 'host';
      if (s.status.state === 'reconnecting') {
        item.update({ text: `$(sync~spin) ${name}: reconnecting`, tooltip: s.status.message ?? 'The connection was lost. Edits are kept and sent when it is back.', tone: 'warning', visible: true });
      } else {
        item.update({
          text: `$(remote) ${name}${s.readOnly ? ' (view only)' : ''}`, tone: 'prominent', visible: true,
          tooltip: `Working on ${name}: files, terminals and runs are on that computer. Click for options.`,
        });
      }
    } else if (s.hosting.running) {
      const n = s.hosting.connections?.length ?? 0;
      item.update({
        text: `$(broadcast) Sharing${n > 0 ? ` · ${n}` : ''}`, tone: null, visible: true,
        tooltip: n > 0 ? `${n} device${n === 1 ? ' is' : 's are'} connected to this workspace. Click for options.` : 'This workspace can be opened from paired devices. Click for options.',
      });
    } else {
      item.update({ text: '', visible: false });
    }
  };
  services.sync.onDidChange.event(render);
  render();

  // what this window was doing last time ------------------------------------------------------------------------
  if (!services.sync.remote) {
    const saved = services.storage.get<{ roots: string[]; bind: string } | null>(HOSTING_KEY, null);
    if (saved?.roots?.length) {
      void services.rpc.call('host.start', { roots: saved.roots, bind: saved.bind === 'local' ? 'local' : 'lan' }, { silent: true })
        .then(() => services.sync.refreshHosting())
        .catch((e) => services.notifications.warn(`Could not resume sharing: ${errText(e)}`, { id: 'sync:resume' }));
    }
  }
  void call<SyncStatusReply>('sync.status').then((st) => {
    if (st.notice) {
      services.notifications.warn(st.notice, { id: 'sync:notice' });
      void call('sync.dismissNotice').catch(() => undefined);
    }
  }).catch(() => undefined);
}
