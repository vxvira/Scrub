import { registerOutputRenderer } from '../../api.ts';
import { DisposableStore, type Disposable } from '../../lib/disposable.ts';
import { registerPlots } from './plots-panel.ts';
import { plotRenderer, tableRenderer, textRenderer, valueRenderer } from './renderers.ts';

/** Registers the table / plot / value / text output renderers and the Plots panel. */
export function registerOutputs(): Disposable {
  const store = new DisposableStore();
  store.add(registerOutputRenderer('table', tableRenderer));
  store.add(registerOutputRenderer('plot', plotRenderer));
  store.add(registerOutputRenderer('value', valueRenderer));
  store.add(registerOutputRenderer('text', textRenderer));
  store.add(registerPlots());
  return store;
}
