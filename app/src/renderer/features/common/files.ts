// File access through the preload bridge: JSON, raw bytes and writes with a clear error message.

export async function readText(path: string, opts?: ScrubReadOptions): Promise<string> {
  const text = await window.scrub.fs.readFile(path, 'utf8', opts);
  return text.charCodeAt(0) === 0xfeff ? text.slice(1) : text;
}

export async function readJson<T = any>(path: string): Promise<T> {
  return JSON.parse(await readText(path)) as T;
}

export async function readBytes(path: string): Promise<Uint8Array> {
  return window.scrub.fs.readFile(path, null);
}

export async function writeText(path: string, text: string): Promise<void> {
  await window.scrub.fs.writeFile(path, text);
}

export async function exists(path: string): Promise<boolean> {
  try { await window.scrub.fs.stat(path); return true; } catch { return false; }
}

export function errMessage(e: unknown): string {
  if (e && typeof e === 'object' && 'message' in e) return String((e as { message: unknown }).message);
  return String(e);
}
