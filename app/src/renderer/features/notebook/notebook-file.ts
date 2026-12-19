// Reading, writing and watching the `.scrubnb` file of one notebook. Only the text format is stored (cells, no outputs).

import type { Disposable } from '../../lib/disposable.ts';
import { basename } from '../../lib/paths.ts';
import { errMessage, readText, writeText } from '../common/files.ts';
import { api, notifyError } from '../host.ts';
import { parseNotebook, serializeNotebook, type CellData, type ParsedNotebook } from './format.ts';

export class NotebookFile {
  path: string;
  readonly eol: '\n' | '\r\n';
  /** Text last read from or written to disk: a watcher event with the same text is our own save. */
  private lastText: string;

  constructor(path: string, text: string, parsed: ParsedNotebook) {
    this.path = path;
    this.eol = parsed.eol;
    this.lastText = text;
  }

  static async open(path: string): Promise<{ file: NotebookFile; parsed: ParsedNotebook }> {
    const text = await readText(path);
    const parsed = parseNotebook(text);
    return { file: new NotebookFile(path, text, parsed), parsed };
  }

  /** Writes the cells. Returns false (error already shown) when the write failed. */
  async save(cells: readonly CellData[], target: string = this.path): Promise<boolean> {
    const text = serializeNotebook(cells, this.eol);
    try {
      await writeText(target, text);
    } catch (e) {
      notifyError(`Could not save ${basename(target)}: ${errMessage(e)}`, 'Check that the file is not read-only or open in another program.');
      return false;
    }
    this.lastText = text;
    this.path = target;
    api().bus.emit('document.saved', { path: target });
    return true;
  }

  /** Calls `onChange` with the new cells when the file changes on disk (not for our own writes). */
  watch(onChange: (cells: CellData[]) => void): Disposable {
    let busy = false;
    const unwatch = window.scrub.fs.watch([this.path], () => {
      if (busy) return;
      busy = true;
      void readText(this.path).then((text) => {
        if (text === this.lastText) return;
        this.lastText = text;
        onChange(parseNotebook(text).cells);
      }).catch(() => undefined).finally(() => { busy = false; });
    });
    return { dispose: () => unwatch() };
  }
}
