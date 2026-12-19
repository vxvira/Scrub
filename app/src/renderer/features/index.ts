// Single entry point of the feature modules: notebook editor, output renderers and Plots panel, data tools, docs search.
// Call once from main.ts after the workbench services exist and after the built-in views were registered, because the
// views registered here (`plots`, `datasets`, `variables`, `docs`) replace the placeholders of the same id.

import * as workbenchApi from '../api.ts';
import { DisposableStore } from '../lib/disposable.ts';
import { trackEditors } from './common/monaco.ts';
import { registerData } from './data/index.ts';
import { registerDocs } from './docs/index.ts';
import { setApi, type WorkbenchApi } from './host.ts';
import { registerNotebook } from './notebook/index.ts';
import { registerOutputs } from './outputs/index.ts';

export type { WorkbenchApi };

let store: DisposableStore | null = null;

export function registerFeatures(api: WorkbenchApi): void {
  store?.dispose();
  setApi(api);
  trackEditors();
  store = new DisposableStore();
  store.add(registerOutputs());
  store.add(registerData());
  store.add(registerDocs());
  store.add(registerNotebook());
}

/**
 * Same as `registerFeatures(api)` in the shape of main.ts's FEATURES list (`FeatureModule['activate']`): append this to
 * that list, after the built-in modules, so the views registered here replace the stand-in views of the same title.
 */
export function activate(parent: DisposableStore): void {
  registerFeatures(workbenchApi);
  parent.addFn(() => { store?.dispose(); store = null; });
}
