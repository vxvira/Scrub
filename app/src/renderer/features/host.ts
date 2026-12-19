// The seam between the feature modules and the workbench. `registerFeatures(api)` stores the api object once; every
// module reaches services through it. Pure modules (everything that is unit tested) never import this file.

import type * as ApiModule from '../api.ts';

/** The workbench extension API: the module `renderer/api.ts` itself (`import * as api from './api.ts'`). */
export type WorkbenchApi = typeof ApiModule;
export type Services = WorkbenchApi['services'];

let current: WorkbenchApi | null = null;

export function setApi(api: WorkbenchApi): void {
  current = api;
}

export function api(): WorkbenchApi {
  if (!current) throw new Error('features: registerFeatures() has not been called yet');
  return current;
}

export function svc(): Services {
  return api().services;
}

export function rpc<T = any>(method: string, params: object = {}, silent = false): Promise<T> {
  return svc().rpc.call<T>(method, params, silent ? { silent: true } : {});
}

/** Opens a path (a real file or a virtual `scrub-view:` document) in the workbench. */
export function openPath(path: string, opts: { line?: number; col?: number; preview?: boolean; group?: 'active' | 'side'; background?: boolean } = {}): Promise<void> {
  const editors = svc().editors as unknown as { openFile(p: string, o?: object): Promise<unknown> };
  return Promise.resolve(editors.openFile(path, opts)).then(() => undefined);
}

export function notifyError(message: string, hint?: string): void {
  svc().notifications.error(message, hint ? { hint } : {});
}
