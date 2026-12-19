// Built-in fallbacks. They mirror stdlib/themes/Scrub Dark.theme and Scrub Light.theme so the app is fully usable when no
// theme file can be loaded (and fill gaps in partial user themes).

export interface Palette {
  ui: Record<string, string>;
  syntax: Record<string, string>;
  chart: { up: string; down: string; series: string[] };
}

export const DARK: Palette = {
  ui: {
    background: '#1e1e1e', foreground: '#cccccc', muted: '#858585', accent: '#007acc', accent_foreground: '#ffffff',
    border: '#3c3c3c', focus: '#007fd4', selection: '#264f78', hover: '#2a2d2e', list_active: '#04395e',
    title_bar: '#3c3c3c', title_bar_foreground: '#cccccc', activity_bar: '#333333', activity_bar_foreground: '#ffffff',
    activity_bar_inactive: '#8c8c8c', sidebar: '#252526', tab_active: '#1e1e1e', tab_inactive: '#2d2d2d',
    status_bar: '#007acc', status_bar_foreground: '#ffffff', panel: '#1e1e1e', input: '#3c3c3c', input_border: '#4a4a4a',
    button: '#0e639c', button_foreground: '#ffffff', button_hover: '#1177bb', scrollbar: '#79797966',
    scrollbar_hover: '#646464b3', widget: '#252526', error: '#f14c4c', warning: '#cca700', info: '#3794ff',
    success: '#89d185', line_highlight: '#282828', cursor: '#aeafad', match_highlight: '#515c6a',
  },
  syntax: {
    keyword: '#569cd6', number: '#b5cea8', string: '#ce9178', comment: '#6a9955', function: '#dcdcaa', type: '#4ec9b0',
    operator: '#d4d4d4', constant: '#4fc1ff', variable: '#9cdcfe', identifier: '#d4d4d4', time: '#d7ba7d', error: '#f48771',
  },
  chart: {
    up: '#26a69a', down: '#ef5350',
    series: ['#4fc1ff', '#ce9178', '#b5cea8', '#c586c0', '#dcdcaa', '#4ec9b0', '#569cd6', '#d7ba7d'],
  },
};

export const LIGHT: Palette = {
  ui: {
    background: '#ffffff', foreground: '#3b3b3b', muted: '#6e6e6e', accent: '#005fb8', accent_foreground: '#ffffff',
    border: '#d4d4d4', focus: '#005fb8', selection: '#add6ff', hover: '#e8e8e8', list_active: '#dbe7f5',
    title_bar: '#ececec', title_bar_foreground: '#3b3b3b', activity_bar: '#f0f0f0', activity_bar_foreground: '#1f1f1f',
    activity_bar_inactive: '#616161', sidebar: '#f5f5f5', tab_active: '#ffffff', tab_inactive: '#ececec',
    status_bar: '#005fb8', status_bar_foreground: '#ffffff', panel: '#ffffff', input: '#ffffff', input_border: '#c4c4c4',
    button: '#005fb8', button_foreground: '#ffffff', button_hover: '#0258a8', scrollbar: '#64646466',
    scrollbar_hover: '#646464b3', widget: '#f3f3f3', error: '#e51400', warning: '#9a6700', info: '#1a6fd1',
    success: '#2e7d32', line_highlight: '#f3f3f3', cursor: '#000000', match_highlight: '#ea5c0055',
  },
  syntax: {
    keyword: '#0000ff', number: '#087a52', string: '#a31515', comment: '#5f7f5f', function: '#795e26', type: '#267f99',
    operator: '#3b3b3b', constant: '#0070c1', variable: '#001080', identifier: '#3b3b3b', time: '#9a5a00', error: '#cd3131',
  },
  chart: {
    up: '#1a9e7f', down: '#d64545',
    series: ['#0b6bcb', '#d9822b', '#2f9e44', '#8250df', '#9a6700', '#1098ad', '#c2255c', '#5c7cfa'],
  },
};
