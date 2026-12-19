// Open documents: one ref-counted Monaco TextModel per file path. A model is disposed when the last tab closes (memory),
// external changes are merged or flagged, and saving goes through the preload fs API.

import { bus, services } from '../api.ts';
import { Emitter, type Disposable } from '../lib/disposable.ts';
import { basename, dirname, extname, isUntitled, pathKey } from '../lib/paths.ts';
import { attachDiagnostics, showRunMarkers } from '../monaco/providers.ts';
import { languageForPath } from '../monaco/scrub-language.ts';
import { monaco, type TextModel } from '../monaco/setup.ts';
import { BINARY_EXTENSIONS } from '../services/workspace.ts';

export interface Doc {
  readonly path: string;
  readonly model: TextModel;
  refs: number;
  savedAlt: number;
  dirty: boolean;
  hadBom: boolean;
  diskMtime: number;
  /** The file vanished from disk while open. */
  missing: boolean;
  conflictShown: boolean;
  unwatch: (() => void) | null;
  diagnostics: Disposable | null;
}

const DEFAULT_MAX_MB = 16;

export class DocumentService {
  readonly onDidChangeDirty = new Emitter<Doc>();
  private docs = new Map<string, Doc>();
  private loading = new Map<string, Promise<Doc>>();
  private untitledCounter = 0;
  private autoSaveTimers = new Map<string, number>();
  autoSave: boolean = services.storage.get('autoSave', false);

  get(path: string): Doc | undefined { return this.docs.get(pathKey(path)); }
  all(): Doc[] { return [...this.docs.values()]; }

  /** Gets (loading if needed) the document for a path and takes a reference. Release it with release(). */
  async acquire(path: string): Promise<Doc> {
    const key = pathKey(path);
    const have = this.docs.get(key);
    if (have) { have.refs++; return have; }
    let p = this.loading.get(key);
    if (!p) {
      p = this.load(path);
      this.loading.set(key, p);
      p.then(() => this.loading.delete(key), () => this.loading.delete(key));
    }
    const doc = await p;
    doc.refs++;
    return doc;
  }

  release(doc: Doc): void {
    if (--doc.refs > 0) return;
    this.dispose(doc);
  }

  /** New unsaved buffer. */
  createUntitled(content = '', language = 'scrub'): string {
    const path = `untitled:Untitled-${++this.untitledCounter}`;
    const model = monaco.editor.createModel(content, language, monaco.Uri.parse(path));
    const doc = this.register(path, model, 0, false);
    doc.dirty = content.length > 0;
    return path;
  }

  private async load(path: string): Promise<Doc> {
    if (isUntitled(path)) throw new Error(`Untitled buffer ${path} no longer exists.`);
    const ext = extname(path).toLowerCase();
    if (BINARY_EXTENSIONS.has(ext)) throw new Error(`${basename(path)} is a binary file and cannot be opened in the text editor.`);
    const maxMb = services.storage.get<number>('pref.maxFileMb', DEFAULT_MAX_MB);
    const st = await window.scrub.fs.stat(path);
    if (st.isDirectory) throw new Error(`${path} is a folder.`);
    if (st.size > maxMb * 1024 * 1024) {
      throw new Error(`${basename(path)} is ${(st.size / 1048576).toFixed(1)} MB, above the ${maxMb} MB editor limit. Use the terminal or a data view for large files.`);
    }
    let text = await window.scrub.fs.readFile(path, 'utf8', { maxBytes: maxMb * 1024 * 1024 });
    if (text.slice(0, 8192).includes('\u0000')) throw new Error(`${basename(path)} looks like a binary file and cannot be opened in the text editor.`);
    const hadBom = text.charCodeAt(0) === 0xfeff;
    if (hadBom) text = text.slice(1);
    const lang = languageForPath(path);
    const model = monaco.editor.createModel(text, lang, monaco.Uri.file(path));
    if (/\r\n/.test(text.slice(0, 65536))) model.setEOL(monaco.editor.EndOfLineSequence.CRLF);
    else model.setEOL(monaco.editor.EndOfLineSequence.LF);
    const doc = this.register(path, model, st.mtimeMs, hadBom);
    doc.unwatch = window.scrub.fs.watch([path], () => { void this.onDiskChange(doc); });
    return doc;
  }

  private register(path: string, model: TextModel, mtime: number, hadBom: boolean): Doc {
    const doc: Doc = {
      path, model, refs: 0, savedAlt: model.getAlternativeVersionId(), dirty: false, hadBom, diskMtime: mtime,
      missing: false, conflictShown: false, unwatch: null, diagnostics: null,
    };
    this.docs.set(pathKey(path), doc);
    const lang = model.getLanguageId();
    if (lang === 'scrub') doc.diagnostics = attachDiagnostics(model, path);
    model.onDidChangeContent(() => this.touch(doc));
    model.onDidChangeLanguage(() => {
      doc.diagnostics?.dispose();
      doc.diagnostics = model.getLanguageId() === 'scrub' ? attachDiagnostics(model, path) : null;
    });
    showRunMarkers(model, path);
    return doc;
  }

  private touch(doc: Doc): void {
    const dirty = isUntitled(doc.path) ? doc.model.getValueLength() > 0 : doc.model.getAlternativeVersionId() !== doc.savedAlt;
    if (dirty !== doc.dirty) {
      doc.dirty = dirty;
      this.onDidChangeDirty.fire(doc);
      bus.emit('document.dirtyChanged', { path: doc.path, dirty });
    }
    if (this.autoSave && dirty && !isUntitled(doc.path)) this.scheduleAutoSave(doc);
  }

  private scheduleAutoSave(doc: Doc): void {
    const key = pathKey(doc.path);
    const prev = this.autoSaveTimers.get(key);
    if (prev !== undefined) window.clearTimeout(prev);
    this.autoSaveTimers.set(key, window.setTimeout(() => {
      this.autoSaveTimers.delete(key);
      if (doc.dirty && this.docs.get(key) === doc) void this.save(doc).catch(() => undefined);
    }, 1000));
  }

  setAutoSave(on: boolean): void {
    this.autoSave = on;
    services.storage.set('autoSave', on);
    if (on) for (const d of this.docs.values()) if (d.dirty && !isUntitled(d.path)) this.scheduleAutoSave(d);
  }

  private dispose(doc: Doc): void {
    const key = pathKey(doc.path);
    const t = this.autoSaveTimers.get(key);
    if (t !== undefined) { window.clearTimeout(t); this.autoSaveTimers.delete(key); }
    doc.unwatch?.();
    doc.diagnostics?.dispose();
    this.docs.delete(key);
    doc.model.dispose();
    services.diagnostics.clear('run', doc.path);
  }

  // ------------------------------------------------------------------------------------------
  // Saving

  /** Writes the document. Returns false when cancelled (untitled and the dialog was dismissed). */
  async save(doc: Doc): Promise<boolean> {
    if (isUntitled(doc.path)) return (await this.saveAs(doc)) !== null;
    if (services.storage.get<boolean>('pref.formatOnSave', false) && doc.model.getLanguageId() === 'scrub') {
      const r = await services.rpc.tryCall<{ text: string }>('format', { text: doc.model.getValue() }, { silent: true });
      if (r && r.text !== doc.model.getValue()) doc.model.pushEditOperations([], [{ range: doc.model.getFullModelRange(), text: r.text }], () => null);
    }
    try {
      await this.write(doc, doc.path);
    } catch (e) {
      services.notifications.error(`Could not save ${basename(doc.path)}: ${(e as { message?: string }).message ?? String(e)}`, {
        hint: (e as { hint?: string }).hint ?? 'Check that the file is not read-only or open in another program.',
      });
      return false;
    }
    return true;
  }

  /** Prompts for a path and writes there. Returns the new path (the caller re-targets the tab) or null if cancelled. */
  async saveAs(doc: Doc): Promise<string | null> {
    const base = isUntitled(doc.path) ? (services.workspace.root ?? window.scrub.app.paths.documents) : dirname(doc.path);
    const name = isUntitled(doc.path) ? `${doc.path.slice(9).toLowerCase().replace(/-\d+$/, '')}.scrub` : basename(doc.path);
    const target = await window.scrub.dialog.save({
      title: 'Save As',
      defaultPath: `${base}${base.includes('\\') ? '\\' : '/'}${name}`,
      filters: [{ name: 'Scrub', extensions: ['scrub', 'scrubnb'] }, { name: 'All Files', extensions: ['*'] }],
    });
    if (!target) return null;
    try {
      await this.write(doc, target);
    } catch (e) {
      services.notifications.error(`Could not save ${basename(target)}: ${(e as { message?: string }).message ?? String(e)}`);
      return null;
    }
    return target;
  }

  private async write(doc: Doc, path: string): Promise<void> {
    const text = (doc.hadBom ? '\ufeff' : '') + doc.model.getValue();
    await window.scrub.fs.writeFile(path, text);
    const st = await window.scrub.fs.stat(path);
    if (pathKey(path) === pathKey(doc.path)) {
      doc.diskMtime = st.mtimeMs;
      doc.missing = false;
      doc.conflictShown = false;
      doc.savedAlt = doc.model.getAlternativeVersionId();
      this.touch(doc);
      bus.emit('document.saved', { path: doc.path });
    }
  }

  // ------------------------------------------------------------------------------------------
  // External changes

  private async onDiskChange(doc: Doc): Promise<void> {
    if (this.docs.get(pathKey(doc.path)) !== doc) return;
    let st: ScrubFsStat;
    try {
      st = await window.scrub.fs.stat(doc.path);
    } catch {
      if (!doc.missing) {
        doc.missing = true;
        services.notifications.warn(`${basename(doc.path)} was deleted or moved on disk. Save to recreate it.`, { id: `missing:${doc.path}` });
      }
      return;
    }
    doc.missing = false;
    if (Math.abs(st.mtimeMs - doc.diskMtime) < 2) return;
    if (!doc.dirty) { await this.reload(doc); return; }
    if (doc.conflictShown) return;
    doc.conflictShown = true;
    services.notifications.warn(`${basename(doc.path)} changed on disk, and you have unsaved edits.`, {
      id: `conflict:${doc.path}`,
      actions: [
        { label: 'Load from disk', run: () => this.reload(doc) },
        { label: 'Keep my version', run: () => { doc.diskMtime = st.mtimeMs; } },
      ],
    });
  }

  /** Replaces the buffer with the disk content (an undoable edit, so the view state survives). */
  async reload(doc: Doc): Promise<void> {
    try {
      const st = await window.scrub.fs.stat(doc.path);
      let text = await window.scrub.fs.readFile(doc.path, 'utf8');
      if (text.charCodeAt(0) === 0xfeff) text = text.slice(1);
      doc.diskMtime = st.mtimeMs;
      doc.conflictShown = false;
      if (text !== doc.model.getValue()) {
        doc.model.pushEditOperations([], [{ range: doc.model.getFullModelRange(), text }], () => null);
      }
      doc.savedAlt = doc.model.getAlternativeVersionId();
      this.touch(doc);
    } catch (e) {
      services.notifications.error(`Could not reload ${basename(doc.path)}: ${(e as { message?: string }).message ?? String(e)}`);
    }
  }

  /** Re-applies run diagnostics to every open model (after the Problems list changed). */
  refreshRunMarkers(path: string | null): void {
    if (path) { const d = this.get(path); if (d) showRunMarkers(d.model, d.path); return; }
    for (const d of this.docs.values()) showRunMarkers(d.model, d.path);
  }
}
