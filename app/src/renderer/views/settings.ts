// The Settings editor (scrub:settings): a form generated from settings-schema.ts, writing through config.save.

import { executeCommand, registerCommand, registerEditor, services, type EditorContext } from '../api.ts';
import { PageEditor } from '../editors/page-editor.ts';
import { applyAllOptions } from '../editors/text-editor.ts';
import { clear, h, icon } from '../lib/dom.ts';
import { SETTINGS, coerceNumber, matchesFilter, parseList, type SettingDef } from './settings-schema.ts';

export const SETTINGS_PATH = 'scrub:settings';

type Scope = 'global' | 'project';

class SettingsEditor extends PageEditor {
  readonly type = 'settings';
  private scope: Scope = 'global';
  private filter = '';
  private list!: HTMLElement;
  private scopeTabs!: HTMLElement;

  constructor(path: string, ctx: EditorContext) {
    super(path, ctx, 'settings');
    ctx.setTitle('Settings');
    this.build();
    this.store.add(services.config.onDidChange.event(() => this.renderList()));
    this.store.add(services.workspace.onDidChangeRoot.event(() => { if (!services.workspace.root) this.scope = 'global'; this.renderScopes(); this.renderList(); }));
  }

  override focus(): void {
    (this.body.querySelector('input.settings-search') as HTMLInputElement | null)?.focus();
  }

  private build(): void {
    const search = h<HTMLInputElement>('input.settings-search', { type: 'search', placeholder: 'Search settings', 'aria-label': 'Search settings' });
    search.addEventListener('input', () => { this.filter = search.value; this.renderList(); });
    this.scopeTabs = h('div.settings-scopes', { role: 'tablist' });
    this.list = h('div.settings-list');
    this.body.append(
      h('div.settings-head', null,
        h('h1', null, 'Settings'),
        h('button.link', { onclick: () => void executeCommand('preferences.openSettingsFile').catch(() => undefined) }, 'Open settings file (scrub.toml)')),
      search, this.scopeTabs, this.list);
    this.renderScopes();
    this.renderList();
  }

  private renderScopes(): void {
    clear(this.scopeTabs);
    const tab = (scope: Scope, label: string, disabled = false) => h('button.settings-scope', {
      role: 'tab', 'aria-selected': String(this.scope === scope), disabled, title: disabled ? 'Open a folder to edit project settings.' : '',
      class: this.scope === scope ? 'active' : '',
      onclick: () => { this.scope = scope; this.renderScopes(); this.renderList(); },
    }, label);
    this.scopeTabs.append(tab('global', 'User'), tab('project', 'Project', !services.workspace.root));
  }

  private options(def: SettingDef): string[] {
    if (def.dynamicOptions === 'themes') return services.theme.list().map((t) => t.name);
    return [...(def.options ?? [])];
  }

  private value(def: SettingDef): unknown {
    if (def.store === 'app') return services.storage.get(def.key, def.default);
    return services.config.get(def.key, def.default);
  }

  private async write(def: SettingDef, value: unknown): Promise<void> {
    if (def.store === 'app') {
      services.storage.set(def.key, value);
      this.renderList();
      return;
    }
    // A local view toggle (View menu) would otherwise shadow the saved value.
    const shadow: Record<string, string> = { 'ui.word_wrap': 'pref.wordWrap', 'ui.minimap': 'pref.minimap', 'ui.font_size': 'pref.fontSize' };
    const local = shadow[def.key];
    if (local) services.storage.remove(local);
    try {
      if (def.key === 'ui.theme') await services.theme.setTheme(String(value));
      else await services.config.set(def.key, value, this.scope);
    } catch {
      // rpc layer already showed the error; restore the control from the saved value
    }
    applyAllOptions();
    this.renderList();
  }

  private control(def: SettingDef): HTMLElement {
    const v = this.value(def);
    const id = `setting-${def.key}`;
    switch (def.type) {
      case 'bool': {
        const cb = h<HTMLInputElement>('input', { type: 'checkbox', id, 'aria-label': def.label });
        cb.checked = Boolean(v);
        cb.addEventListener('change', () => void this.write(def, cb.checked));
        return cb;
      }
      case 'enum': {
        const sel = h<HTMLSelectElement>('select', { id, 'aria-label': def.label });
        const opts = this.options(def);
        if (!opts.includes(String(v))) opts.push(String(v));
        for (const o of opts) sel.appendChild(h<HTMLOptionElement>('option', { value: o }, o));
        sel.value = String(v);
        sel.addEventListener('change', () => void this.write(def, sel.value));
        return sel;
      }
      case 'number': {
        const input = h<HTMLInputElement>('input', { type: 'text', inputmode: 'numeric', id, 'aria-label': def.label });
        input.value = String(v);
        const commit = () => {
          const n = coerceNumber(input.value, def);
          if (n === null) {
            input.classList.add('invalid');
            input.title = `Enter a number${def.min !== undefined ? ` from ${def.min}` : ''}${def.max !== undefined ? ` to ${def.max}` : ''}.`;
            return;
          }
          input.classList.remove('invalid');
          input.title = '';
          if (n !== v) void this.write(def, n);
        };
        input.addEventListener('change', commit);
        input.addEventListener('keydown', (e) => { if (e.key === 'Enter') commit(); });
        return input;
      }
      case 'list': {
        const ta = h<HTMLTextAreaElement>('textarea', { id, rows: '3', 'aria-label': def.label, spellcheck: 'false' });
        ta.value = (Array.isArray(v) ? v : []).join('\n');
        ta.addEventListener('change', () => void this.write(def, parseList(ta.value)));
        return ta;
      }
      default: {
        const input = h<HTMLInputElement>('input', { type: 'text', id, 'aria-label': def.label, spellcheck: 'false' });
        input.value = String(v ?? '');
        input.addEventListener('change', () => void this.write(def, input.value));
        return input;
      }
    }
  }

  private renderList(): void {
    clear(this.list);
    const groups = new Map<string, SettingDef[]>();
    for (const s of SETTINGS) {
      if (!matchesFilter(s, this.filter)) continue;
      if (this.scope === 'project' && s.store === 'app') continue;
      (groups.get(s.group) ?? groups.set(s.group, []).get(s.group)!).push(s);
    }
    if (groups.size === 0) this.list.appendChild(h('div.settings-empty', null, 'No settings match your search.'));
    for (const [group, defs] of groups) {
      this.list.appendChild(h('h2.settings-group', null, group));
      for (const def of defs) {
        const modified = JSON.stringify(this.value(def)) !== JSON.stringify(def.default);
        const row = h('div.setting', { dataset: { key: def.key } },
          h('div.setting-title', null,
            h('label', { for: `setting-${def.key}` }, def.label),
            h('code.setting-key', null, def.store === 'toml' ? def.key : 'this computer only'),
            modified ? h('button.link.setting-reset', { title: `Reset to ${JSON.stringify(def.default)}`, onclick: () => void this.write(def, def.default) }, icon('discard'), ' Reset') : null),
          h('div.setting-desc', null, def.description, def.note ? ` ${def.note}` : ''),
          h('div.setting-control', null, this.control(def)));
        row.classList.toggle('modified', modified);
        this.list.appendChild(row);
      }
    }
  }
}

export function activateSettings(): void {
  registerEditor({ id: 'settings', label: 'Settings', match: (p) => (p === SETTINGS_PATH ? 1000 : 0), create: (p, ctx) => new SettingsEditor(p, ctx) });
  registerCommand('preferences.openSettings', async () => { await services.editors.openFile(SETTINGS_PATH, { preview: false }); }, { title: 'Preferences: Open Settings', category: 'Preferences', keywords: ['configuration', 'options'] });
}
