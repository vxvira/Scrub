// Languages: `scrub` (the Scrub language), `scrub-config` (scrub.toml, .scrubmap, .theme, keybindings.toml: TOML-ish) and
// `scrub-chart` (.chart files). Tokens map to theme syntax colors in monaco/theme.ts.

import { monaco } from './setup.ts';

// docs/SPEC.md section 1 / crates/scrub-lang/src/lexer.rs RESERVED
export const RESERVED = (
  'load use python module as over from to step when then otherwise end walk limit branch at in give ' +
  'jmp skip stop repeat times while for each record define gives show say debug plot chart using with ' +
  'save where sort by desc asc summarize join on left first last of select drop rename stack describe ' +
  'add and or not is between before after crosses above below ago true false none outer idx ' +
  'int float bool text time clock list table any matrix tz'
).split(/\s+/);

const TYPE_WORDS = new Set(['int', 'float', 'bool', 'text', 'time', 'clock', 'list', 'table', 'any', 'matrix', 'tz']);
const CONSTANT_WORDS = new Set(['true', 'false', 'none']);
const VARIABLE_WORDS = new Set(['idx', 'steps']);

export const KEYWORDS = RESERVED.filter((w) => !TYPE_WORDS.has(w) && !CONSTANT_WORDS.has(w) && !VARIABLE_WORDS.has(w));
export const TYPES = [...TYPE_WORDS];
export const CONSTANT_LITERALS = [...CONSTANT_WORDS];

export interface CatalogNames {
  functions: string[];
  constants: string[];
}

export function scrubMonarch(names: CatalogNames): monaco.languages.IMonarchLanguage {
  return {
    defaultToken: '',
    tokenPostfix: '.scrub',
    ignoreCase: false,
    keywords: KEYWORDS,
    typeKeywords: TYPES,
    constants: [...CONSTANT_LITERALS, ...names.constants],
    variables: [...VARIABLE_WORDS],
    functions: names.functions,
    tokenizer: {
      root: [
        [/#.*$/, 'comment'],
        [/"/, { token: 'string.quote', next: '@string' }],
        // 2024-03-15, 2024-03-15 09:30, 2024-03-15T09:30:00.123
        [/\d{4}-\d{2}-\d{2}(?:[ T]\d{2}:\d{2}(?::\d{2}(?:\.\d+)?)?)?/, 'time'],
        // 09:30, 16:00:15
        [/\b\d{1,2}:\d{2}(?::\d{2}(?:\.\d+)?)?\b/, 'time'],
        [/0[xX][0-9a-fA-F_]+/, 'number.hex'],
        [/(?:\d[\d_]*(?:\.[\d_]*)?|\.\d[\d_]*)(?:[eE][+-]?\d+)?/, 'number'],
        [/![a-z]+/, 'type'], // !int !long !float !double
        [/[A-Za-z_]\w*(?=\s*\()/, { cases: { '@keywords': 'keyword', '@typeKeywords': 'type', '@default': 'function' } }],
        [/[A-Za-z_]\w*/, {
          cases: {
            '@typeKeywords': 'type',
            '@constants': 'constant',
            '@keywords': 'keyword',
            '@variables': 'variable',
            '@functions': 'function',
            '@default': 'identifier',
          },
        }],
        [/[+\-*/^%<>=]=?|!=|\.\.\./, 'operator'],
        [/[()[\]{},.:]/, 'delimiter'],
        [/\s+/, 'white'],
      ],
      string: [
        [/\\[nt"\\{]/, 'string.escape'],
        [/\{/, { token: 'delimiter.interp', next: '@interp' }],
        [/[^\\"{]+/, 'string'],
        [/\\./, 'string.escape.invalid'],
        [/"/, { token: 'string.quote', next: '@pop' }],
      ],
      interp: [
        [/\}/, { token: 'delimiter.interp', next: '@pop' }],
        { include: 'root' },
      ],
    },
  };
}

const scrubConfiguration: monaco.languages.LanguageConfiguration = {
  comments: { lineComment: '#' },
  brackets: [['(', ')'], ['[', ']'], ['{', '}']],
  autoClosingPairs: [
    { open: '(', close: ')' },
    { open: '[', close: ']' },
    { open: '{', close: '}', notIn: ['comment'] },
    { open: '"', close: '"', notIn: ['string', 'comment'] },
  ],
  surroundingPairs: [{ open: '(', close: ')' }, { open: '[', close: ']' }, { open: '{', close: '}' }, { open: '"', close: '"' }],
  wordPattern: /[A-Za-z_]\w*|\d[\d_]*(?:\.\d+)?/g,
  indentationRules: {
    // A block opener that is not closed on the same line (`when x then stmt` is a single line statement).
    increaseIndentPattern: /^\s*(?:over|walk|branch|repeat|while|for\s+each|define|chart|summarize|record|otherwise)\b(?!.*\bend\s*$)(?!.*\bthen\b.*\S).*$|^\s*when\b(?!.*\bthen\b\s*\S)(?!.*\bend\s*$).*$/,
    decreaseIndentPattern: /^\s*(?:end|otherwise)\b/,
  },
  onEnterRules: [
    { beforeText: /^\s*#.*$/, afterText: /^.+$/, action: { indentAction: monaco.languages.IndentAction.None, appendText: '# ' } },
  ],
  folding: {
    offSide: false,
    markers: { start: /^\s*#region\b/, end: /^\s*#endregion\b/ },
  },
};

const configMonarch: monaco.languages.IMonarchLanguage = {
  defaultToken: '',
  tokenPostfix: '.scrubcfg',
  tokenizer: {
    root: [
      [/#.*$/, 'comment'],
      [/^\s*\[\[?[^\]\n]+\]\]?/, 'type'],
      [/"""/, { token: 'string', next: '@mlstring' }],
      [/"/, { token: 'string.quote', next: '@dqstring' }],
      [/'[^'\n]*'/, 'string'],
      [/[A-Za-z_][\w-]*(?=\s*=)/, 'variable'],
      [/\b(?:true|false)\b/, 'constant'],
      [/\d{4}-\d{2}-\d{2}(?:[T ]\d{2}:\d{2}(?::\d{2}(?:\.\d+)?)?(?:Z|[+-]\d{2}:\d{2})?)?/, 'time'],
      [/0[xX][0-9a-fA-F_]+/, 'number.hex'],
      [/[+-]?\d[\d_]*(?:\.[\d_]+)?(?:[eE][+-]?\d+)?/, 'number'],
      [/[=,[\]{}.]/, 'delimiter'],
      [/\s+/, 'white'],
    ],
    dqstring: [
      [/\\(?:[btnfr"\\]|u[0-9a-fA-F]{4}|U[0-9a-fA-F]{8})/, 'string.escape'],
      [/[^\\"]+/, 'string'],
      [/\\./, 'string.escape.invalid'],
      [/"/, { token: 'string.quote', next: '@pop' }],
    ],
    mlstring: [
      [/"""/, { token: 'string', next: '@pop' }],
      [/[^"]+|"/, 'string'],
    ],
  },
};

const CHART_KEYWORDS = [
  'title', 'takes', 'option', 'axis', 'is', 'from', 'to', 'draw', 'each', 'row', 'all', 'end', 'at', 'color', 'width',
  'size', 'opacity', 'label', 'legend', 'layout', 'then', 'otherwise', 'and', 'or', 'not', 'using', 'with',
];
const CHART_MARKS = ['line', 'box', 'dot', 'area', 'bar', 'rule', 'text'];
const CHART_FUNCS = ['min', 'max', 'abs', 'sqrt', 'log', 'exp'];

const chartMonarch: monaco.languages.IMonarchLanguage = {
  defaultToken: '',
  tokenPostfix: '.scrubchart',
  keywords: CHART_KEYWORDS,
  marks: CHART_MARKS,
  funcs: CHART_FUNCS,
  tokenizer: {
    root: [
      [/#.*$/, 'comment'],
      [/"(?:[^"\\]|\\.)*"/, 'string'],
      [/0[xX][0-9a-fA-F_]+/, 'number.hex'],
      [/(?:\d[\d_]*(?:\.[\d_]*)?|\.\d[\d_]*)(?:[eE][+-]?\d+)?/, 'number'],
      [/\btheme\.[A-Za-z_]\w*/, 'constant'],
      [/[A-Za-z_]\w*(?=\s*\()/, { cases: { '@funcs': 'function', '@default': 'function' } }],
      [/[A-Za-z_]\w*/, { cases: { '@marks': 'type', '@keywords': 'keyword', '@default': 'identifier' } }],
      [/[+\-*/^%<>=!]=?/, 'operator'],
      [/[()[\]{},.:]/, 'delimiter'],
      [/\s+/, 'white'],
    ],
  },
};

let registered = false;

export function registerLanguages(): void {
  if (registered) return;
  registered = true;
  const L = monaco.languages;
  L.register({ id: 'scrub', extensions: ['.scrub', '.scrubnb'], aliases: ['Scrub', 'scrub'] });
  L.setLanguageConfiguration('scrub', scrubConfiguration);
  L.setMonarchTokensProvider('scrub', scrubMonarch({ functions: [], constants: [] }));

  L.register({
    id: 'scrub-config',
    extensions: ['.scrubmap', '.theme', '.toml'],
    filenames: ['scrub.toml', 'themes.toml', 'keybindings.toml', 'snippets.toml'],
    aliases: ['Scrub Config', 'TOML'],
  });
  L.setLanguageConfiguration('scrub-config', {
    comments: { lineComment: '#' },
    brackets: [['[', ']'], ['{', '}']],
    autoClosingPairs: [{ open: '[', close: ']' }, { open: '{', close: '}' }, { open: '"', close: '"', notIn: ['string'] }, { open: "'", close: "'", notIn: ['string'] }],
    surroundingPairs: [{ open: '[', close: ']' }, { open: '"', close: '"' }, { open: "'", close: "'" }],
  });
  L.setMonarchTokensProvider('scrub-config', configMonarch);

  L.register({ id: 'scrub-chart', extensions: ['.chart'], aliases: ['Scrub Chart'] });
  L.setLanguageConfiguration('scrub-chart', {
    comments: { lineComment: '#' },
    brackets: [['(', ')'], ['[', ']']],
    autoClosingPairs: [{ open: '(', close: ')' }, { open: '[', close: ']' }, { open: '"', close: '"', notIn: ['string'] }],
    indentationRules: { increaseIndentPattern: /^\s*draw\b.*$/, decreaseIndentPattern: /^\s*end\b/ },
  });
  L.setMonarchTokensProvider('scrub-chart', chartMonarch);

}

/** Re-registers the tokenizer once the catalog (function and constant names) is known. */
export function updateScrubTokenizer(names: CatalogNames): void {
  monaco.languages.setMonarchTokensProvider('scrub', scrubMonarch(names));
}

const EXT_TO_LANG: Record<string, string> = {
  '.scrub': 'scrub', '.scrubnb': 'scrub', '.scrubmap': 'scrub-config', '.theme': 'scrub-config', '.toml': 'scrub-config',
  '.chart': 'scrub-chart', '.json': 'json', '.jsonc': 'json', '.css': 'css', '.scss': 'scss', '.less': 'less',
  '.md': 'markdown', '.markdown': 'markdown', '.py': 'python', '.pyw': 'python', '.cpp': 'cpp', '.cc': 'cpp', '.cxx': 'cpp',
  '.hpp': 'cpp', '.h': 'cpp', '.hh': 'cpp', '.sh': 'shell', '.bash': 'shell', '.yaml': 'yaml', '.yml': 'yaml',
  '.xml': 'xml', '.svg': 'xml', '.js': 'javascript', '.mjs': 'javascript', '.cjs': 'javascript', '.ts': 'typescript',
  '.tsx': 'typescript', '.rs': 'rust',
};

const LANG_LABELS: Record<string, string> = {
  scrub: 'Scrub', 'scrub-config': 'Scrub Config (TOML)', 'scrub-chart': 'Scrub Chart', json: 'JSON', css: 'CSS', scss: 'SCSS',
  less: 'Less', markdown: 'Markdown', python: 'Python', cpp: 'C++', shell: 'Shell Script', yaml: 'YAML', xml: 'XML',
  javascript: 'JavaScript', typescript: 'TypeScript', rust: 'Rust', plaintext: 'Plain Text',
};

export function languageForPath(path: string): string {
  const name = path.replace(/\\/g, '/').split('/').pop() ?? path;
  if (name === 'scrub.toml' || name === 'themes.toml' || name === 'keybindings.toml' || name === 'snippets.toml') return 'scrub-config';
  const i = name.lastIndexOf('.');
  const ext = i > 0 ? name.slice(i).toLowerCase() : '';
  return EXT_TO_LANG[ext] ?? 'plaintext';
}

export function languageLabel(id: string): string {
  return LANG_LABELS[id] ?? id;
}

export function languageIds(): string[] {
  return Object.keys(LANG_LABELS);
}
