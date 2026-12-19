// Markdown helpers: math extraction and the sanitizer policy. Run: node --test app/test/features/markdown.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';

import { extractMath, isAllowedAttr, isAllowedTag, safeUrl, MATH_TOKEN_RE, DROP_WITH_CONTENT } from '../../src/renderer/features/common/markdown-core.ts';

test('inline and display math become tokens', () => {
  const r = extractMath('Let $x^2$ be and\n\n$$\\sum_i a_i$$\n');
  assert.equal(r.items.length, 2);
  assert.deepEqual(r.items[0], { tex: 'x^2', display: false });
  assert.deepEqual(r.items[1], { tex: '\\sum_i a_i', display: true });
  assert.equal([...r.text.matchAll(MATH_TOKEN_RE)].length, 2);
  assert.ok(!r.text.includes('$'));
});

test('prices are not math', () => {
  const r = extractMath('It costs $5 and $10 today, or $ 5 and 6 $.');
  assert.equal(r.items.length, 0);
  assert.equal(r.text, 'It costs $5 and $10 today, or $ 5 and 6 $.');
});

test('escaped dollars and code are left alone', () => {
  const r = extractMath('Use \\$x\\$ here, `$y$` inline\n\n```\n$z$\n```\n');
  assert.equal(r.items.length, 0);
  assert.ok(r.text.includes('`$y$`'));
  assert.ok(r.text.includes('$z$'));
});

test('math after a fence still works and an unclosed dollar is plain text', () => {
  const r = extractMath('```\ncode\n```\nthen $a+b$ and a lone $ sign');
  assert.equal(r.items.length, 1);
  assert.equal(r.items[0].tex, 'a+b');
  assert.ok(r.text.includes('lone $ sign'));
});

test('tags: formatting is allowed, active content is not', () => {
  for (const t of ['p', 'a', 'img', 'table', 'code', 'pre', 'h1', 'details']) assert.ok(isAllowedTag(t), t);
  for (const t of ['script', 'iframe', 'style', 'object', 'form', 'svg']) assert.ok(!isAllowedTag(t), t);
  for (const t of ['script', 'style', 'iframe', 'svg']) assert.ok(DROP_WITH_CONTENT.has(t), t);
});

test('attributes: handlers, style and ids are dropped', () => {
  assert.equal(isAllowedAttr('a', 'onclick', 'x()'), false);
  assert.equal(isAllowedAttr('img', 'onerror', 'x()'), false);
  assert.equal(isAllowedAttr('p', 'style', 'color:red'), false);
  assert.equal(isAllowedAttr('p', 'id', 'app'), false);
  assert.equal(isAllowedAttr('a', 'name', 'x'), false);
  assert.equal(isAllowedAttr('p', 'class', 'x'), true);
  assert.equal(isAllowedAttr('a', 'href', 'https://example.com'), true);
  assert.equal(isAllowedAttr('a', 'href', 'javascript:alert(1)'), false);
  assert.equal(isAllowedAttr('a', 'href', ' JaVa\tScript:alert(1)'), false);
  assert.equal(isAllowedAttr('input', 'type', 'text'), false);
  assert.equal(isAllowedAttr('input', 'type', 'checkbox'), true);
  assert.equal(isAllowedAttr('td', 'colspan', '2'), true);
  assert.equal(isAllowedAttr('div', 'srcdoc', '<script>'), false);
});

test('urls', () => {
  assert.equal(safeUrl('#section'), true);
  assert.equal(safeUrl('../other.md'), true);
  assert.equal(safeUrl('other.md'), true);
  assert.equal(safeUrl('//evil.example/x'), false);
  assert.equal(safeUrl('mailto:a@b.c'), true);
  assert.equal(safeUrl('vbscript:x'), false);
  assert.equal(safeUrl('data:text/html;base64,AAAA'), false);
  assert.equal(safeUrl('data:image/svg+xml;base64,AAAA', true), false);
  assert.equal(safeUrl('data:image/png;base64,AAAA', true), true);
  assert.equal(safeUrl('data:image/png;base64,AAAA', false), false);
  assert.equal(safeUrl('file:///C:/x.png', true), true);
  assert.equal(safeUrl('file:///C:/x.html', false), false);
});
