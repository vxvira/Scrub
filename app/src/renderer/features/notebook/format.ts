// `.scrubnb` text format (docs/FORMATS.md section 5). Pure: parse and serialize, no DOM.
//
//   #%% scrub-notebook v1
//   #%% markdown
//   # Title
//
//   #%% code
//   load "nq_1m.parquet" as nq
//
// Cells start at a `#%% markdown` or `#%% code` line and run to the next `#%%` line. Leading and trailing blank lines of
// a cell are not part of it. Outputs are never stored here.

export type CellType = 'code' | 'markdown';

export interface CellData {
  type: CellType;
  source: string;
}

export interface ParsedNotebook {
  cells: CellData[];
  /** The file had the `#%% scrub-notebook vN` header. */
  hadHeader: boolean;
  version: number;
  /** Line ending the file used; the serializer writes it back. */
  eol: '\n' | '\r\n';
}

export const HEADER = '#%% scrub-notebook v1';

const MARKER = /^#%%(?:[ \t]+(.*?))?[ \t]*$/;
const HEADER_RE = /^scrub-notebook(?:[ \t]+v(\d+))?$/i;

function markerKind(label: string | undefined): 'header' | CellType {
  const l = (label ?? '').trim();
  if (HEADER_RE.test(l)) return 'header';
  if (/^\[?(markdown|md)\]?$/i.test(l)) return 'markdown';
  return 'code'; // `code`, a bare `#%%` (Jupytext style) and anything unknown
}

export function isMarkerLine(line: string): boolean {
  return MARKER.test(line);
}

/** Drops blank (whitespace only) lines at both ends. */
export function trimBlankLines(lines: string[]): string[] {
  let a = 0;
  let b = lines.length;
  while (a < b && lines[a]!.trim() === '') a++;
  while (b > a && lines[b - 1]!.trim() === '') b--;
  return lines.slice(a, b);
}

export function detectEol(text: string): '\n' | '\r\n' {
  const crlf = (text.match(/\r\n/g) ?? []).length;
  const lf = (text.match(/\n/g) ?? []).length - crlf;
  return crlf > lf ? '\r\n' : '\n';
}

export function parseNotebook(textIn: string): ParsedNotebook {
  let text = textIn.charCodeAt(0) === 0xfeff ? textIn.slice(1) : textIn;
  const eol = detectEol(text);
  text = text.replace(/\r\n?/g, '\n');
  const lines = text.split('\n');
  const cells: CellData[] = [];
  let hadHeader = false;
  let version = 1;
  let cur: { type: CellType; lines: string[] } | null = null;
  let preamble: string[] = [];
  let seenMarker = false;

  const close = () => {
    if (cur) cells.push({ type: cur.type, source: trimBlankLines(cur.lines).join('\n') });
    cur = null;
  };

  for (const line of lines) {
    const m = MARKER.exec(line);
    if (!m) {
      if (cur) cur.lines.push(line);
      else preamble.push(line);
      continue;
    }
    const kind = markerKind(m[1]);
    if (kind === 'header') {
      if (!seenMarker && trimBlankLines(preamble).length === 0) {
        hadHeader = true;
        const v = HEADER_RE.exec((m[1] ?? '').trim())?.[1];
        if (v) version = Number(v);
        preamble = [];
        seenMarker = true;
      }
      // a repeated header is dropped
      continue;
    }
    if (!seenMarker) {
      // text before the first marker is a code cell of its own, so no content is lost
      const pre = trimBlankLines(preamble);
      if (pre.length) cells.push({ type: 'code', source: pre.join('\n') });
      preamble = [];
      seenMarker = true;
    } else close();
    cur = { type: kind, lines: [] };
  }
  if (cur) close();
  else if (!seenMarker) {
    // no markers at all: the whole file is one code cell
    const pre = trimBlankLines(preamble);
    if (pre.length) cells.push({ type: 'code', source: pre.join('\n') });
  } else {
    const pre = trimBlankLines(preamble);
    if (pre.length) cells.push({ type: 'code', source: pre.join('\n') });
  }
  return { cells, hadHeader, version, eol };
}

/** A source line that looks like a cell marker would split the cell on the next load: indent it by one space. */
export function escapeMarkers(source: string): string {
  return source.split('\n').map((l) => (isMarkerLine(l) ? ` ${l}` : l)).join('\n');
}

export function serializeNotebook(cells: readonly CellData[], eol: '\n' | '\r\n' = '\n'): string {
  const parts = cells.map((c) => {
    const body = trimBlankLines(escapeMarkers(c.source).split('\n')).join('\n');
    return body === '' ? `#%% ${c.type}\n` : `#%% ${c.type}\n${body}\n`;
  });
  const text = `${HEADER}\n${parts.join('\n')}`;
  return eol === '\n' ? text : text.replace(/\n/g, '\r\n');
}

/** Text of an empty new notebook with one code cell. */
export function newNotebookText(): string {
  return serializeNotebook([{ type: 'markdown', source: '# Untitled notebook' }, { type: 'code', source: '' }]);
}
