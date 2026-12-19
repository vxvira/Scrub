import { registerEditor } from '../../api.ts';
import { DisposableStore, type Disposable } from '../../lib/disposable.ts';
import { isViewPath } from '../common/view-paths.ts';
import { DataViewerEditor } from './data-viewer.ts';
import { isDataFile, isMapFile } from './excerpt-model.ts';
import { GridEditor } from './grid-editor.ts';
import { createScrubmapEditor } from './scrubmap-editor.ts';
import { registerDatasetsView, registerVariablesView } from './views.ts';

/** Data viewer, column map editor, grid tab, and the Datasets / Variables sidebar views. */
export function registerData(): Disposable {
  const store = new DisposableStore();
  store.add(registerEditor({
    id: 'scrub.dataViewer', label: 'Data Viewer',
    match: (p) => (isDataFile(p) ? 50 : 0),
    create: (p, ctx) => new DataViewerEditor(p, ctx),
  }));
  store.add(registerEditor({
    id: 'scrub.scrubmap', label: 'Column Map',
    match: (p) => (isMapFile(p) ? 100 : 0),
    create: (p, ctx) => createScrubmapEditor(p, ctx),
  }));
  store.add(registerEditor({
    id: 'scrub.grid', label: 'Table',
    match: (p) => (isViewPath(p, 'grid') ? 100 : 0),
    create: (p, ctx) => new GridEditor(p, ctx),
  }));
  store.add(registerDatasetsView());
  store.add(registerVariablesView());
  return store;
}
