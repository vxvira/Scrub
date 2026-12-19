// Paints a chart Scene (src/lib/charts) onto a 2D canvas. The scene already holds pixel geometry, so this only
// translates draw commands, axes, legend and colorbar into canvas calls.

import type { DrawCmd, Scene, ChartTheme, AxisScene, Pts } from '../../../lib/charts/types.ts';

type Ctx = CanvasRenderingContext2D;

const imageCache = new WeakMap<Uint8ClampedArray, HTMLCanvasElement>();

export function makeMeasure(theme: ChartTheme): (text: string, size: number) => number {
  const c = document.createElement('canvas').getContext('2d')!;
  const cache = new Map<string, number>();
  return (text, size) => {
    const key = `${size}|${text}`;
    let w = cache.get(key);
    if (w === undefined) {
      c.font = `${size}px ${theme.font}`;
      w = c.measureText(text).width;
      if (cache.size > 4000) cache.clear();
      cache.set(key, w);
    }
    return w;
  };
}

function setStroke(ctx: Ctx, color: string, width: number, alpha: number, dash: number[] | null): void {
  ctx.strokeStyle = color;
  ctx.lineWidth = width;
  ctx.globalAlpha = alpha;
  ctx.setLineDash(dash ?? []);
}

function tracePolyline(ctx: Ctx, pts: Pts, close: boolean): void {
  let open = false;
  for (let i = 0; i + 1 < pts.length; i += 2) {
    const x = pts[i]!;
    const y = pts[i + 1]!;
    if (x !== x || y !== y) {
      if (open && close) ctx.closePath();
      open = false;
      continue;
    }
    if (!open) { ctx.moveTo(x, y); open = true; } else ctx.lineTo(x, y);
  }
  if (open && close) ctx.closePath();
}

function drawCmd(ctx: Ctx, cmd: DrawCmd, theme: ChartTheme): void {
  switch (cmd.k) {
    case 'poly': {
      ctx.beginPath();
      tracePolyline(ctx, cmd.pts, false);
      setStroke(ctx, cmd.color, cmd.width, cmd.alpha, cmd.dash);
      ctx.lineJoin = 'round';
      ctx.stroke();
      break;
    }
    case 'fillpoly': {
      ctx.beginPath();
      tracePolyline(ctx, cmd.pts, true);
      ctx.globalAlpha = cmd.alpha;
      ctx.fillStyle = cmd.fill;
      ctx.fill();
      if (cmd.stroke && cmd.strokeWidth > 0) { setStroke(ctx, cmd.stroke, cmd.strokeWidth, cmd.alpha, null); ctx.stroke(); }
      break;
    }
    case 'segs': {
      ctx.beginPath();
      const p = cmd.pts;
      for (let i = 0; i + 3 < p.length; i += 4) { ctx.moveTo(p[i]!, p[i + 1]!); ctx.lineTo(p[i + 2]!, p[i + 3]!); }
      setStroke(ctx, cmd.color, cmd.width, cmd.alpha, cmd.dash);
      ctx.stroke();
      break;
    }
    case 'rects': {
      const p = cmd.pts;
      ctx.globalAlpha = cmd.alpha;
      if (cmd.fill) {
        ctx.fillStyle = cmd.fill;
        for (let i = 0; i + 3 < p.length; i += 4) ctx.fillRect(p[i]!, p[i + 1]!, p[i + 2]!, p[i + 3]!);
      }
      if (cmd.stroke && cmd.strokeWidth > 0) {
        ctx.strokeStyle = cmd.stroke;
        ctx.lineWidth = cmd.strokeWidth;
        ctx.setLineDash([]);
        for (let i = 0; i + 3 < p.length; i += 4) ctx.strokeRect(p[i]! + 0.5, p[i + 1]! + 0.5, Math.max(0, p[i + 2]! - 1), Math.max(0, p[i + 3]! - 1));
      }
      break;
    }
    case 'dots': {
      const p = cmd.pts;
      ctx.globalAlpha = cmd.alpha;
      if (cmd.fill) {
        ctx.fillStyle = cmd.fill;
        ctx.beginPath();
        for (let i = 0; i + 2 < p.length; i += 3) {
          const r = p[i + 2]!;
          if (r <= 1) { ctx.rect(p[i]! - 0.75, p[i + 1]! - 0.75, 1.5, 1.5); continue; }
          ctx.moveTo(p[i]! + r, p[i + 1]!);
          ctx.arc(p[i]!, p[i + 1]!, r, 0, Math.PI * 2);
        }
        ctx.fill();
      }
      if (cmd.stroke && cmd.strokeWidth > 0) {
        ctx.strokeStyle = cmd.stroke;
        ctx.lineWidth = cmd.strokeWidth;
        ctx.setLineDash([]);
        ctx.beginPath();
        for (let i = 0; i + 2 < p.length; i += 3) {
          const r = Math.max(p[i + 2]!, 1);
          ctx.moveTo(p[i]! + r, p[i + 1]!);
          ctx.arc(p[i]!, p[i + 1]!, r, 0, Math.PI * 2);
        }
        ctx.stroke();
      }
      break;
    }
    case 'text': {
      ctx.globalAlpha = cmd.alpha;
      ctx.fillStyle = cmd.color;
      ctx.font = `${cmd.size}px ${theme.font}`;
      ctx.textAlign = cmd.align;
      ctx.textBaseline = 'middle';
      ctx.fillText(cmd.text, cmd.x, cmd.y);
      break;
    }
    case 'image': {
      let off = imageCache.get(cmd.data);
      if (!off) {
        off = document.createElement('canvas');
        off.width = cmd.w;
        off.height = cmd.h;
        off.getContext('2d')!.putImageData(new ImageData(new Uint8ClampedArray(cmd.data), cmd.w, cmd.h), 0, 0);
        imageCache.set(cmd.data, off);
      }
      ctx.globalAlpha = cmd.alpha;
      ctx.imageSmoothingEnabled = cmd.smooth;
      ctx.drawImage(off, cmd.rect.x, cmd.rect.y, cmd.rect.w, cmd.rect.h);
      break;
    }
  }
}

function drawYAxis(ctx: Ctx, a: AxisScene, scene: Scene): void {
  const { theme, fontSize: fs } = scene;
  const g = a.gutter;
  const left = a.side === 'left';
  ctx.globalAlpha = 1;
  ctx.font = `${fs}px ${theme.font}`;
  ctx.textBaseline = 'middle';
  ctx.fillStyle = theme.muted;
  ctx.strokeStyle = theme.muted;
  ctx.lineWidth = 1;
  const edge = left ? g.x + g.w : g.x;
  ctx.textAlign = left ? 'right' : 'left';
  ctx.beginPath();
  for (const t of a.ticks) {
    const y = Math.round(t.pos) + 0.5;
    ctx.moveTo(edge, y);
    ctx.lineTo(edge + (left ? -4 : 4), y);
  }
  ctx.stroke();
  for (const t of a.ticks) ctx.fillText(t.label, edge + (left ? -8 : 8), t.pos);
  if (a.label) {
    ctx.save();
    ctx.translate(left ? g.x + fs / 2 + 2 : g.x + g.w - fs / 2 - 2, g.y + g.h / 2);
    ctx.rotate(left ? -Math.PI / 2 : Math.PI / 2);
    ctx.textAlign = 'center';
    ctx.fillStyle = theme.fg;
    ctx.fillText(a.label, 0, 0);
    ctx.restore();
  }
}

/** Draws the complete scene. `ctx` must already be scaled for the device pixel ratio. */
export function drawScene(ctx: Ctx, scene: Scene): void {
  const { theme, width, height, fontSize: fs } = scene;
  ctx.save();
  ctx.setLineDash([]);
  ctx.globalAlpha = 1;
  ctx.fillStyle = theme.bg;
  ctx.fillRect(0, 0, width, height);

  if (scene.title) {
    ctx.fillStyle = theme.fg;
    ctx.font = `600 ${fs + 2}px ${theme.font}`;
    ctx.textAlign = 'left';
    ctx.textBaseline = 'middle';
    ctx.fillText(scene.title, scene.plotRect.x, 8 + Math.round(fs * 0.85));
  }

  // grid
  ctx.strokeStyle = theme.grid;
  ctx.lineWidth = 1;
  ctx.beginPath();
  for (const p of scene.panels) {
    const r = p.rect;
    if (scene.grid.y) for (const y of p.gridY) { const yy = Math.round(y) + 0.5; ctx.moveTo(r.x, yy); ctx.lineTo(r.x + r.w, yy); }
    if (scene.grid.x) for (const x of scene.gridX) { const xx = Math.round(x) + 0.5; ctx.moveTo(xx, r.y); ctx.lineTo(xx, r.y + r.h); }
  }
  ctx.stroke();

  // marks, clipped to their panel
  for (const p of scene.panels) {
    ctx.save();
    ctx.beginPath();
    ctx.rect(p.rect.x, p.rect.y, p.rect.w, p.rect.h);
    ctx.clip();
    for (const cmd of p.cmds) drawCmd(ctx, cmd, theme);
    ctx.restore();
    ctx.globalAlpha = 1;
    ctx.setLineDash([]);
    ctx.strokeStyle = theme.grid;
    ctx.lineWidth = 1;
    ctx.strokeRect(p.rect.x + 0.5, p.rect.y + 0.5, p.rect.w - 1, p.rect.h - 1);
  }

  // axes
  for (const p of scene.panels) for (const a of p.yAxes) drawYAxis(ctx, a, scene);
  const xa = scene.xAxis;
  ctx.font = `${fs}px ${theme.font}`;
  ctx.textAlign = 'center';
  ctx.textBaseline = 'top';
  ctx.fillStyle = theme.muted;
  ctx.strokeStyle = theme.muted;
  const lastPanel = scene.panels[scene.panels.length - 1];
  if (lastPanel) {
    const y0 = lastPanel.rect.y + lastPanel.rect.h;
    ctx.beginPath();
    for (const m of xa.minor) { const x = Math.round(m) + 0.5; ctx.moveTo(x, y0); ctx.lineTo(x, y0 + 2); }
    for (const t of xa.ticks) { const x = Math.round(t.pos) + 0.5; ctx.moveTo(x, y0); ctx.lineTo(x, y0 + (t.major ? 5 : 3)); }
    ctx.stroke();
    for (const t of xa.ticks) {
      ctx.font = `${t.major ? '600 ' : ''}${fs}px ${theme.font}`;
      ctx.fillText(t.label, t.pos, y0 + 7);
    }
    if (xa.label) {
      ctx.fillStyle = theme.fg;
      ctx.font = `${fs}px ${theme.font}`;
      ctx.fillText(xa.label, xa.gutter.x + xa.gutter.w / 2, y0 + 7 + fs + 6);
    }
  }

  // colorbar
  const cb = scene.colorbar;
  if (cb) {
    const grad = ctx.createLinearGradient(0, cb.rect.y, 0, cb.rect.y + cb.rect.h);
    cb.stops.forEach((c, i) => grad.addColorStop(cb.stops.length > 1 ? i / (cb.stops.length - 1) : 0, c));
    ctx.fillStyle = grad;
    ctx.fillRect(cb.rect.x, cb.rect.y, cb.rect.w, cb.rect.h);
    ctx.strokeStyle = theme.grid;
    ctx.strokeRect(cb.rect.x + 0.5, cb.rect.y + 0.5, cb.rect.w - 1, cb.rect.h - 1);
    ctx.fillStyle = theme.muted;
    ctx.font = `${fs}px ${theme.font}`;
    ctx.textAlign = 'left';
    ctx.textBaseline = 'middle';
    for (const t of cb.ticks) ctx.fillText(t.label, cb.rect.x + cb.rect.w + 4, t.pos);
    if (cb.label) { ctx.fillStyle = theme.fg; ctx.textBaseline = 'bottom'; ctx.fillText(cb.label, cb.rect.x, cb.rect.y - 4); }
  }

  // legend
  ctx.font = `${fs}px ${theme.font}`;
  ctx.textAlign = 'left';
  ctx.textBaseline = 'middle';
  for (const it of scene.legend) {
    const r = it.rect;
    ctx.globalAlpha = it.hidden ? 0.4 : 1;
    ctx.fillStyle = it.color;
    ctx.fillRect(r.x + 2, r.y + r.h / 2 - 4, 10, 8);
    ctx.fillStyle = it.hidden ? theme.muted : theme.fg;
    ctx.fillText(it.label, r.x + 16, r.y + r.h / 2);
    if (it.hidden) {
      const w = ctx.measureText(it.label).width;
      ctx.strokeStyle = theme.muted;
      ctx.beginPath();
      ctx.moveTo(r.x + 16, r.y + r.h / 2);
      ctx.lineTo(r.x + 16 + w, r.y + r.h / 2);
      ctx.stroke();
    }
  }
  ctx.restore();
}
