// Device sync as the workbench sees it: is this window working on a host, is the connection up, may this device edit,
// and does the engine keep live documents (`doc.sync`). The connection itself lives in the main process
// (src/main/remote.ts); see docs/SYNC.md.

import { Emitter } from '../lib/disposable.ts';
import { services } from '../api.ts';

export interface HostingInfo {
  running: boolean;
  name?: string;
  port?: number;
  fingerprint?: string;
  bind?: string;
  addresses?: string[];
  roots?: string[];
  devices?: Array<{ id: string; name: string; role: string; created: number; lastSeen: number; connected: boolean }>;
  connections?: Array<{ conn: number; device: string; name: string; role: string }>;
  warning?: string;
}

const LOCAL: ScrubSyncStatus = { mode: 'local', state: 'local' };

export class SyncService {
  /** Live connection state (changes while the window stays open: connected, reconnecting). */
  status: ScrubSyncStatus = window.scrub.app.sync ?? LOCAL;
  /** What this window was opened for. Switching between this device and a host reloads the window. */
  readonly remote: boolean = window.scrub.app.sync != null;
  hosting: HostingInfo = { running: false };
  readonly onDidChange = new Emitter<void>();
  private features: Promise<boolean> | null = null;

  init(): void {
    window.scrub.on<ScrubSyncStatus>('sync.state', (s) => {
      this.status = s;
      services.contextKeys?.set('syncConnected', s.state === 'connected');
      this.onDidChange.fire();
      if (s.state === 'connected' && this.remote) services.notifications.info(`Connected to ${s.name ?? 'the host'} again.`, { id: 'sync:state', timeout: 3000 });
      else if (s.state === 'reconnecting') {
        services.notifications.warn(`Lost the connection to ${s.name ?? 'the host'}. Reconnecting...`, { id: 'sync:state', hint: 'Your edits are kept and are sent when the connection is back.' });
      }
    });
    window.scrub.on<{ message: string }>('sync.revoked', (m) => {
      services.notifications.error(`This device is no longer allowed to connect: ${m.message}`, { id: 'sync:revoked' });
    });
    window.scrub.on('host.changed', () => { void this.refreshHosting(); });
    services.contextKeys?.set('syncRemote', this.remote);
    services.contextKeys?.set('syncConnected', this.status.state === 'connected');
    if (!this.remote) void this.refreshHosting();
  }

  get connected(): boolean {
    return this.status.state === 'connected';
  }

  /** A view-only device cannot change anything on the host. */
  get readOnly(): boolean {
    return this.remote && this.status.role === 'view';
  }

  /** The host's shared folders (empty on this device's own engine). */
  get roots(): string[] {
    return this.remote ? (this.status.roots ?? window.scrub.app.sync?.roots ?? []) : [];
  }

  /** Whether documents go through the engine's live document store (OT). False only for the mock engine. */
  docSyncAvailable(): Promise<boolean> {
    if (this.remote) return Promise.resolve(true);
    this.features ??= services.rpc.call<{ features?: string[] }>('hello', {}, { silent: true })
      .then((h) => Array.isArray(h.features) && h.features.includes('doc.sync'))
      .catch(() => false);
    return this.features;
  }

  async refreshHosting(): Promise<HostingInfo> {
    try {
      this.hosting = await services.rpc.call<HostingInfo>('host.status', {}, { silent: true });
    } catch {
      this.hosting = { running: false };
    }
    this.onDidChange.fire();
    return this.hosting;
  }
}
