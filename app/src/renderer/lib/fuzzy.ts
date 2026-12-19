// Fuzzy matching for quick open and the command palette (fzy-style: best alignment of a subsequence, rewarding
// consecutive characters and word/path boundaries). Erasable TypeScript only.

const GAP_LEADING = -0.005;
const GAP_TRAILING = -0.005;
const GAP_INNER = -0.01;
const CONSECUTIVE = 1.0;
const B_SLASH = 0.9;
const B_WORD = 0.8;
const B_CAPITAL = 0.7;
const B_DOT = 0.6;

export interface Match {
  score: number;
  /** Indices into the target of each matched query character. */
  positions: number[];
}

function isLower(c: string): boolean { return c >= 'a' && c <= 'z'; }
function isUpper(c: string): boolean { return c >= 'A' && c <= 'Z'; }

function bonusAt(target: string, i: number): number {
  if (i === 0) return B_SLASH;
  const prev = target[i - 1]!;
  if (prev === '/' || prev === '\\') return B_SLASH;
  if (prev === '-' || prev === '_' || prev === ' ') return B_WORD;
  if (prev === '.') return B_DOT;
  if (isLower(prev) && isUpper(target[i]!)) return B_CAPITAL;
  return 0;
}

function hasSubsequence(lq: string, lt: string): boolean {
  let j = 0;
  for (let i = 0; i < lq.length; i++) {
    j = lt.indexOf(lq[i]!, j);
    if (j < 0) return false;
    j++;
  }
  return true;
}

/**
 * Scores `query` against `target`. Returns null when the query is not a subsequence of the target (case-insensitive).
 * Empty query matches everything with score 0.
 */
export function fuzzyMatch(query: string, target: string, wantPositions = false): Match | null {
  const q = query.replace(/\s+/g, '');
  if (q.length === 0) return { score: 0, positions: [] };
  const n = q.length;
  const m = target.length;
  if (n > m) return null;
  const lq = q.toLowerCase();
  const lt = target.toLowerCase();
  if (!hasSubsequence(lq, lt)) return null;
  if (m > 1024) {
    // Pathological length: cheap approximation instead of the O(n*m) table.
    const idx = lt.indexOf(lq);
    return idx >= 0 ? { score: 1 + n - idx * 0.001, positions: wantPositions ? Array.from({ length: n }, (_, k) => idx + k) : [] } : { score: 0.1, positions: [] };
  }

  const bonus = new Float64Array(m);
  for (let j = 0; j < m; j++) bonus[j] = bonusAt(target, j);

  const NEG = -Infinity;
  const D: Float64Array[] = [];
  const M: Float64Array[] = [];
  for (let i = 0; i < n; i++) {
    const Di = new Float64Array(m);
    const Mi = new Float64Array(m);
    let prev = NEG;
    const gap = i === n - 1 ? GAP_TRAILING : GAP_INNER;
    for (let j = 0; j < m; j++) {
      if (lq[i] === lt[j]) {
        let score = NEG;
        if (i === 0) score = j * GAP_LEADING + bonus[j]!;
        else if (j > 0) score = Math.max(M[i - 1]![j - 1]! + bonus[j]!, D[i - 1]![j - 1]! + CONSECUTIVE);
        Di[j] = score;
        prev = Math.max(score, prev + gap);
      } else {
        Di[j] = NEG;
        prev = prev + gap;
      }
      Mi[j] = prev;
    }
    D.push(Di);
    M.push(Mi);
  }
  const score = M[n - 1]![m - 1]!;
  if (!Number.isFinite(score)) return null;
  if (!wantPositions) return { score, positions: [] };

  // Traceback.
  const positions = new Array<number>(n);
  let matchRequired = false;
  for (let i = n - 1, j = m - 1; i >= 0; i--) {
    for (; j >= 0; j--) {
      if (Number.isFinite(D[i]![j]!) && (matchRequired || D[i]![j] === M[i]![j])) {
        matchRequired = i > 0 && j > 0 && M[i]![j] === D[i - 1]![j - 1]! + CONSECUTIVE;
        positions[i] = j--;
        break;
      }
    }
  }
  return { score, positions };
}

export interface Ranked<T> {
  item: T;
  score: number;
  /** Positions inside the primary (label) string. */
  labelPositions: number[];
  /** Positions inside the secondary (description) string, when that is what matched. */
  descPositions: number[];
}

/**
 * Ranks items by a label and an optional description (for files: label = basename, description = relative folder).
 * A match on the label beats a match on label+description; ties keep input order (stable).
 */
export function rankItems<T>(query: string, items: readonly T[], label: (t: T) => string, desc?: (t: T) => string, limit = 200): Ranked<T>[] {
  const q = query.trim();
  if (!q) return items.slice(0, limit).map((item) => ({ item, score: 0, labelPositions: [], descPositions: [] }));
  const out: Array<Ranked<T> & { order: number }> = [];
  let order = 0;
  for (const item of items) {
    const l = label(item);
    const direct = fuzzyMatch(q, l, false);
    let best: { score: number; label: boolean } | null = direct ? { score: direct.score + 2, label: true } : null;
    if (desc) {
      const d = desc(item);
      if (d) {
        const joined = d + '/' + l;
        const both = fuzzyMatch(q, joined, false);
        if (both && (!best || both.score > best.score)) best = { score: both.score, label: false };
      }
    }
    if (best) out.push({ item, score: best.score, labelPositions: [], descPositions: [], order: order++ });
    else order++;
  }
  out.sort((a, b) => b.score - a.score || a.order - b.order);
  const top = out.slice(0, limit);
  for (const r of top) {
    const l = label(r.item);
    const direct = fuzzyMatch(q, l, true);
    if (direct && (!desc || direct.score + 2 >= r.score - 1e-9)) {
      r.labelPositions = direct.positions;
    } else if (desc) {
      const d = desc(r.item);
      const joined = d + '/' + l;
      const both = fuzzyMatch(q, joined, true);
      if (both) {
        for (const p of both.positions) {
          if (p >= d.length + 1) r.labelPositions.push(p - d.length - 1);
          else r.descPositions.push(p);
        }
      }
    }
  }
  return top;
}
