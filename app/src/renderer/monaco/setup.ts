// Monaco bootstrap: worker wiring and the (lean) Monaco namespace used across the renderer.

import * as monaco from './monaco-lean.ts';

// Workers are separate classic-script bundles (see build.mjs); the path is relative to index.html.
self.MonacoEnvironment = {
  getWorker(_workerId: string, label: string): Worker {
    switch (label) {
      case 'json': return new Worker('./workers/json.worker.js');
      case 'css': case 'scss': case 'less': return new Worker('./workers/css.worker.js');
      default: return new Worker('./workers/editor.worker.js');
    }
  },
};

export { monaco };
export type Monaco = typeof monaco;
export type CodeEditor = monaco.editor.IStandaloneCodeEditor;
export type TextModel = monaco.editor.ITextModel;
