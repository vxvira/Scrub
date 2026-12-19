// Layout tree for editor groups: leaves are groups, inner nodes split their area horizontally (row) or vertically
// (column). Sizes are flex weights; sashes between siblings resize neighbours.

import { h } from '../lib/dom.ts';
import { createSash } from '../workbench/sash.ts';
import type { EditorGroup } from './group.ts';

export type Direction = 'left' | 'right' | 'up' | 'down';

class SplitNode {
  readonly orientation: 'row' | 'column';
  readonly el: HTMLElement;
  children: Array<SplitNode | EditorGroup> = [];
  weights: number[] = [];

  constructor(orientation: 'row' | 'column') {
    this.orientation = orientation;
    this.el = h(`div.grid-split.${orientation}`);
  }
}

type Node = SplitNode | EditorGroup;

const MIN_PX = 120;

function elOf(n: Node): HTMLElement {
  return n.el;
}

export class EditorGrid {
  readonly host: HTMLElement;
  private root: Node;
  private parents = new Map<Node, SplitNode>();

  constructor(first: EditorGroup) {
    this.host = h('div.editor-grid');
    this.root = first;
    this.host.appendChild(first.el);
    first.el.style.flex = '1 1 0';
  }

  groups(): EditorGroup[] {
    const out: EditorGroup[] = [];
    const walk = (n: Node) => { if (n instanceof SplitNode) n.children.forEach(walk); else out.push(n); };
    walk(this.root);
    return out;
  }

  /** Inserts `fresh` next to `target` in the given direction. */
  add(target: EditorGroup, fresh: EditorGroup, dir: Direction): void {
    const orientation = dir === 'left' || dir === 'right' ? 'row' : 'column';
    const before = dir === 'left' || dir === 'up';
    const parent = this.parents.get(target);
    if (parent && parent.orientation === orientation) {
      const i = parent.children.indexOf(target);
      const half = parent.weights[i]! / 2;
      parent.weights[i] = half;
      this.insertChild(parent, before ? i : i + 1, fresh, half);
      this.render(parent);
      return;
    }
    // Wrap the target in a new split node of the wanted orientation.
    const split = new SplitNode(orientation);
    this.replace(target, split);
    split.children = before ? [fresh, target] : [target, fresh];
    split.weights = [1, 1];
    this.parents.set(target, split);
    this.parents.set(fresh, split);
    this.render(split);
  }

  private insertChild(parent: SplitNode, index: number, child: Node, weight: number): void {
    parent.children.splice(index, 0, child);
    parent.weights.splice(index, 0, weight);
    this.parents.set(child, parent);
  }

  private replace(oldNode: Node, newNode: Node): void {
    const parent = this.parents.get(oldNode);
    if (!parent) {
      this.root = newNode;
      this.host.replaceChildren(elOf(newNode));
      this.parents.delete(oldNode);
      return;
    }
    const i = parent.children.indexOf(oldNode);
    parent.children[i] = newNode;
    this.parents.set(newNode, parent);
    this.parents.delete(oldNode);
    this.render(parent);
  }

  remove(group: EditorGroup): void {
    const parent = this.parents.get(group);
    if (!parent) return; // the last group is never removed
    const i = parent.children.indexOf(group);
    const freed = parent.weights[i]!;
    parent.children.splice(i, 1);
    parent.weights.splice(i, 1);
    this.parents.delete(group);
    if (parent.weights.length > 0) {
      const k = Math.max(0, i - 1);
      parent.weights[k] = (parent.weights[k] ?? 0) + freed;
    }
    if (parent.children.length === 1) {
      const only = parent.children[0]!;
      this.parents.delete(only);
      const grand = this.parents.get(parent);
      if (grand) {
        const gi = grand.children.indexOf(parent);
        grand.children[gi] = only;
        this.parents.set(only, grand);
        this.parents.delete(parent);
        // A split that now sits directly in a split of the same orientation merges into it.
        if (only instanceof SplitNode && only.orientation === grand.orientation) this.flatten(grand, only);
        this.render(grand);
      } else {
        this.root = only;
        this.parents.delete(parent);
        this.host.replaceChildren(elOf(only));
        if (!(only instanceof SplitNode)) only.el.style.flex = '1 1 0';
      }
    } else {
      this.render(parent);
    }
  }

  private flatten(grand: SplitNode, child: SplitNode): void {
    const gi = grand.children.indexOf(child);
    const total = grand.weights[gi]!;
    const sum = child.weights.reduce((a, b) => a + b, 0) || 1;
    grand.children.splice(gi, 1, ...child.children);
    grand.weights.splice(gi, 1, ...child.weights.map((w) => (w / sum) * total));
    for (const c of child.children) this.parents.set(c, grand);
    this.parents.delete(child);
  }

  /** Collapses every group into `keep`. Returns the removed groups so the caller can dispose them. */
  collapseTo(keep: EditorGroup): EditorGroup[] {
    const others = this.groups().filter((g) => g !== keep);
    this.parents.clear();
    this.root = keep;
    this.host.replaceChildren(keep.el);
    keep.el.style.flex = '1 1 0';
    return others;
  }

  neighbour(group: EditorGroup, dir: Direction): EditorGroup | null {
    const list = this.groups();
    const i = list.indexOf(group);
    if (i < 0) return null;
    return (dir === 'right' || dir === 'down' ? list[i + 1] : list[i - 1]) ?? null;
  }

  private render(node: SplitNode): void {
    const frag = document.createDocumentFragment();
    node.children.forEach((c, i) => {
      const el = elOf(c);
      el.style.flex = `${node.weights[i]} 1 0`;
      el.style.minWidth = '0';
      el.style.minHeight = '0';
      frag.appendChild(el);
      if (i < node.children.length - 1) frag.appendChild(this.makeSash(node, i));
    });
    node.el.replaceChildren(frag);
  }

  private makeSash(node: SplitNode, index: number): HTMLElement {
    let startA = 0;
    let startB = 0;
    let sumW = 0;
    const horizontal = node.orientation === 'row';
    return createSash({
      orientation: horizontal ? 'vertical' : 'horizontal',
      onStart: () => {
        const a = elOf(node.children[index]!).getBoundingClientRect();
        const b = elOf(node.children[index + 1]!).getBoundingClientRect();
        startA = horizontal ? a.width : a.height;
        startB = horizontal ? b.width : b.height;
        sumW = node.weights[index]! + node.weights[index + 1]!;
      },
      onDrag: (d) => {
        const total = startA + startB;
        const a = Math.min(total - MIN_PX, Math.max(MIN_PX, startA + d));
        node.weights[index] = (a / total) * sumW;
        node.weights[index + 1] = ((total - a) / total) * sumW;
        elOf(node.children[index]!).style.flex = `${node.weights[index]} 1 0`;
        elOf(node.children[index + 1]!).style.flex = `${node.weights[index + 1]} 1 0`;
      },
      onReset: () => {
        const sum = node.weights[index]! + node.weights[index + 1]!;
        node.weights[index] = sum / 2;
        node.weights[index + 1] = sum / 2;
        this.render(node);
      },
    });
  }
}
