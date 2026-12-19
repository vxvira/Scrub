// Keybinding parser, formatter, when-clause evaluator, merge and chord resolution (pure module).
import test from 'node:test';
import assert from 'node:assert/strict';

const src = (p) => new URL(`../../src/${p}`, import.meta.url);
const K = await import(src('renderer/lib/keybinding-core.ts'));
const { DEFAULT_KEYBINDINGS } = await import(src('shared/default-keybindings.ts'));

const stroke = (spec, mac = false) => K.parseStroke(spec, mac);
const ev = (key, mods = {}, code = '') => ({ key, code, ctrlKey: !!mods.ctrl, shiftKey: !!mods.shift, altKey: !!mods.alt, metaKey: !!mods.meta });

test('parseStroke: modifiers, aliases and case', () => {
  assert.deepEqual(stroke('Ctrl+Shift+P'), { ctrl: true, shift: true, alt: false, meta: false, key: 'p' });
  assert.deepEqual(stroke('alt+left'), { ctrl: false, shift: false, alt: true, meta: false, key: 'left' });
  assert.deepEqual(stroke('control+esc'), { ctrl: true, shift: false, alt: false, meta: false, key: 'escape' });
  assert.deepEqual(stroke('f5'), { ctrl: false, shift: false, alt: false, meta: false, key: 'f5' });
  assert.equal(stroke('ctrl+PgDn').key, 'pagedown');
});

test('parseStroke: ctrlcmd means Ctrl off macOS and Cmd on macOS', () => {
  assert.deepEqual(stroke('ctrlcmd+s', false), { ctrl: true, shift: false, alt: false, meta: false, key: 's' });
  assert.deepEqual(stroke('ctrlcmd+s', true), { ctrl: false, shift: false, alt: false, meta: true, key: 's' });
});

test('parseStroke: a literal plus key and invalid specs', () => {
  assert.deepEqual(stroke('ctrl++'), { ctrl: true, shift: false, alt: false, meta: false, key: '+' });
  assert.equal(stroke(''), null);
  assert.equal(stroke('ctrl+shift'), null, 'a stroke needs a non-modifier key');
  assert.equal(stroke('hyper+x'), null, 'unknown modifier');
});

test('parseKeySpec: chords have one or two strokes', () => {
  assert.equal(K.parseKeySpec('ctrl+k ctrl+s', false).length, 2);
  assert.equal(K.parseKeySpec('ctrl+s', false).length, 1);
  assert.equal(K.parseKeySpec('ctrl+a ctrl+b ctrl+c', false), null);
  assert.equal(K.parseKeySpec('', false), null);
  assert.equal(K.parseKeySpec('ctrl+k bogus+x', false), null);
});

test('strokeFromEvent: normalizes keys, ignores bare modifiers', () => {
  assert.equal(K.strokeFromEvent(ev('Control', { ctrl: true })), null);
  assert.equal(K.strokeFromEvent(ev('Shift', { shift: true })), null);
  assert.deepEqual(K.strokeFromEvent(ev('P', { ctrl: true, shift: true }, 'KeyP')), stroke('ctrl+shift+p'));
  assert.deepEqual(K.strokeFromEvent(ev('ArrowLeft', { alt: true }, 'ArrowLeft')), stroke('alt+left'));
  assert.deepEqual(K.strokeFromEvent(ev('F5', {}, 'F5')), stroke('f5'));
  assert.equal(K.strokeFromEvent(ev('`', { ctrl: true }, 'Backquote')).key, '`');
  assert.equal(K.strokeFromEvent(ev('1', { shift: true }, 'Digit1')).key, '1');
  assert.equal(K.strokeFromEvent(ev('0', {}, 'Numpad0')).key, 'numpad0');
  assert.equal(K.strokeFromEvent(ev(' ', { ctrl: true }, 'Space')).key, 'space');
  assert.equal(K.strokeFromEvent(ev('Dead', {}, 'KeyE')), null);
});

test('strokeEquals and formatStroke', () => {
  assert.ok(K.strokeEquals(stroke('ctrl+s'), stroke('Ctrl+S')));
  assert.ok(!K.strokeEquals(stroke('ctrl+s'), stroke('ctrl+shift+s')));
  assert.equal(K.formatStroke(stroke('ctrl+shift+p'), false), 'Ctrl+Shift+P');
  assert.equal(K.formatStroke(stroke('alt+left'), false), 'Alt+LeftArrow');
  assert.equal(K.formatStroke(stroke('f5'), false), 'F5');
  assert.equal(K.formatStrokes(K.parseKeySpec('ctrl+k ctrl+s', false), false), 'Ctrl+K Ctrl+S');
  assert.equal(K.formatStroke(stroke('ctrlcmd+shift+p', true), true), '\u21E7\u2318P');
});

test('evalWhen: booleans, negation, comparison, grouping', () => {
  const ctx = (k) => ({ a: true, b: false, mode: 'edit', n: 0, text: 'x' })[k];
  assert.ok(K.evalWhen(undefined, ctx));
  assert.ok(K.evalWhen('  ', ctx));
  assert.ok(K.evalWhen('a', ctx));
  assert.ok(!K.evalWhen('b', ctx));
  assert.ok(!K.evalWhen('missing', ctx), 'unknown keys are false');
  assert.ok(K.evalWhen('!b', ctx));
  assert.ok(K.evalWhen('a && !b', ctx));
  assert.ok(K.evalWhen('b || a', ctx));
  assert.ok(!K.evalWhen('a && b', ctx));
  assert.ok(K.evalWhen("mode == 'edit'", ctx));
  assert.ok(K.evalWhen('mode != "view"', ctx));
  assert.ok(!K.evalWhen("mode == 'view'", ctx));
  assert.ok(K.evalWhen('(a || b) && !b', ctx));
  assert.ok(!K.evalWhen('!(a || b)', ctx));
  assert.ok(K.evalWhen('a && text', ctx));
});

test('evalWhen: precedence (&& binds tighter than ||) and malformed clauses are false', () => {
  const ctx = (k) => ({ a: true, b: false, c: false })[k];
  assert.ok(K.evalWhen('a || b && c', ctx));
  assert.ok(!K.evalWhen('(a || b) && c', ctx));
  for (const bad of ['a &&', '(a', 'a b', "mode == 'x", '&& a', 'a ? b']) assert.equal(K.evalWhen(bad, ctx), false, bad);
});

test('mergeBindings: user bindings override and can remove defaults', () => {
  const defaults = [
    { key: 'ctrl+s', command: 'file.save' },
    { key: 'ctrl+n', command: 'file.new' },
    { key: 'ctrl+b', command: 'view.toggleSidebar' },
    { key: 'ctrl+p', command: 'go.file' },
  ];
  const user = [
    { key: 'ctrl+alt+s', command: 'file.save' },
    { key: 'ctrl+b', command: '-view.toggleSidebar' },
    { key: 'ctrl+p', command: '-go.other' },
    { key: 'nonsense+', command: 'broken' },
    { key: 'ctrl+m' },
  ];
  const r = K.mergeBindings(defaults, user, false);
  const cmds = r.bindings.map((b) => `${b.spec}:${b.command}:${b.source}`);
  assert.ok(cmds.includes('ctrl+s:file.save:default'));
  assert.ok(cmds.includes('ctrl+alt+s:file.save:user'));
  assert.ok(!cmds.some((c) => c.includes('view.toggleSidebar')), 'removed with a "-command" entry');
  assert.ok(cmds.includes('ctrl+p:go.file:default'), 'removing a different command leaves it alone');
  assert.equal(r.errors.length, 2, 'invalid key and missing command are reported, not thrown');
});

test('mergeBindings: removal with a key only removes that key', () => {
  const r = K.mergeBindings([{ key: 'ctrl+w', command: 'editor.close' }, { key: 'ctrl+f4', command: 'editor.close' }], [{ key: 'ctrl+w', command: '-editor.close' }], false);
  assert.deepEqual(r.bindings.map((b) => b.spec), ['ctrl+f4']);
});

test('resolveStroke: single strokes, when clauses, user override, native bindings', () => {
  const merged = K.mergeBindings([
    { key: 'ctrl+s', command: 'file.save' },
    { key: 'escape', command: 'close.quick', when: 'inQuickOpen' },
    { key: 'escape', command: 'close.notification', when: 'notificationVisible' },
    { key: 'ctrl+c', command: 'edit.copy', native: true },
  ], [{ key: 'ctrl+s', command: 'file.saveAll' }], false).bindings;
  const ctx = (flags) => (k) => flags[k];
  assert.equal(K.resolveStroke(merged, [], stroke('ctrl+s'), ctx({})).binding.command, 'file.saveAll', 'later (user) binding wins');
  assert.equal(K.resolveStroke(merged, [], stroke('escape'), ctx({})).kind, 'none');
  assert.equal(K.resolveStroke(merged, [], stroke('escape'), ctx({ inQuickOpen: true })).binding.command, 'close.quick');
  assert.equal(K.resolveStroke(merged, [], stroke('escape'), ctx({ notificationVisible: true })).binding.command, 'close.notification');
  assert.equal(K.resolveStroke(merged, [], stroke('ctrl+c'), ctx({})).kind, 'none', 'native bindings are left to the browser');
});

test('resolveStroke: chords go pending, complete, or fall through', () => {
  const merged = K.mergeBindings([
    { key: 'ctrl+k ctrl+s', command: 'preferences.openKeybindings' },
    { key: 'ctrl+k ctrl+t', command: 'preferences.colorTheme' },
    { key: 'ctrl+k', command: 'never', when: 'false' },
  ], [], false).bindings;
  const none = () => undefined;
  const first = K.resolveStroke(merged, [], stroke('ctrl+k'), none);
  assert.equal(first.kind, 'pending');
  const done = K.resolveStroke(merged, [stroke('ctrl+k')], stroke('ctrl+t'), none);
  assert.equal(done.binding.command, 'preferences.colorTheme');
  assert.equal(K.resolveStroke(merged, [stroke('ctrl+k')], stroke('x'), none).kind, 'none');
});

test('bindingsFor: user bindings come first', () => {
  const merged = K.mergeBindings([{ key: 'ctrl+s', command: 'file.save' }], [{ key: 'ctrl+alt+s', command: 'file.save' }], false).bindings;
  assert.deepEqual(K.bindingsFor(merged, 'file.save').map((b) => b.spec), ['ctrl+alt+s', 'ctrl+s']);
  assert.deepEqual(K.bindingsFor(merged, 'nothing'), []);
});

test('default keybindings: all parse and no key+when pair is bound twice', () => {
  const r = K.mergeBindings(DEFAULT_KEYBINDINGS, [], false);
  assert.deepEqual(r.errors, []);
  assert.ok(r.bindings.length > 40);
  const seen = new Map();
  for (const b of r.bindings) {
    const id = `${K.formatStrokes(b.strokes, false)} when ${b.when ?? '-'}`;
    assert.ok(!seen.has(id), `${id} is bound to both ${seen.get(id)} and ${b.command}`);
    seen.set(id, b.command);
  }
  const mac = K.mergeBindings(DEFAULT_KEYBINDINGS, [], true);
  assert.deepEqual(mac.errors, []);
});
