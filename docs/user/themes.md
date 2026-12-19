# Themes

Scrub looks like VS Code, and themes work the same way: pick one, preview it live, or write your own. A theme is a
small text file of colors. The app ships 16 complete themes you can copy from.

## Picking a theme

Open the command palette (`Ctrl+Shift+P`) and run **Preferences: Color Theme**, or click the theme name in the status
bar. Moving through the list previews each theme live. `Enter` keeps it and `Esc` goes back to the one you had.
Your choice is stored in `scrub.toml` as `ui.theme`.

Built in: Scrub Dark, Scrub Light, Midnight, Solarized Dark, Solarized Light, Monokai, Dracula, One Dark, Nord,
Gruvbox Dark, Gruvbox Light, Tokyo Night, High Contrast, Ayu Mirage, Catppuccin Mocha and Synthwave.

## Where themes live

| Place | Holds |
|---|---|
| `themes/*.theme` in the config folder | one theme per file |
| `themes.toml` in the config folder | any number of themes, each a top-level table |
| `themes/*.theme` in a project folder | themes only for that project |
| the install's `themes` folder | the 16 built-ins |

If two themes share a name, the project one wins over the config one, and the config one wins over the built-in.
Saving any theme file reloads it at once; there is nothing to restart. Run **Preferences: Open Settings File
(scrub.toml)** to find the config folder.

## A theme file

```toml nocheck
name = "Midnight"
base = "dark"          # "dark" or "light": any color you leave out is derived from this base

[ui]
background = "#0b0e14"
foreground = "#c8d3e6"
sidebar    = "#0f131a"
accent     = "#7aa2f7"
border     = "#1b2230"
selection  = "#2a3b5c"

[syntax]
keyword = "#c792ea"
number  = "#f78c6c"
string  = "#c3e88d"
comment = "#566176"

[chart]
up     = "#26a69a"
down   = "#ef5350"
series = ["#7aa2f7", "#f78c6c", "#c3e88d", "#c792ea", "#ffcb6b", "#89ddff"]
```

You only need the colors you want to change. A color you leave out is derived from the ones you did set (a hover color
from the background, a focus ring from the accent), so a theme of ten lines is already a complete theme. Colors are
`#rrggbb` or `#rrggbbaa`; an invalid color is ignored and replaced by the derived one.
A theme in `themes.toml` is the same thing written as `[midnight]`, `[midnight.ui]`, `[midnight.syntax]` and
`[midnight.chart]`.

The easiest start is to copy the built-in theme closest to what you want and edit it.

## Workbench colors (`[ui]`)

| Key | What it colors |
|---|---|
| `background` | Editor and workbench base background. |
| `foreground` | Default text color. |
| `muted` | Secondary text: line numbers, descriptions, inactive tabs, placeholders. |
| `accent` | Brand/focus accent: active tab marker, badges, progress, links. |
| `accent_foreground` | Text drawn on top of the accent color. |
| `border` | Separators between parts of the workbench. |
| `focus` | Keyboard focus ring. |
| `selection` | Editor text selection background. |
| `hover` | Hover background of list rows, menu items and buttons. |
| `list_active` | Background of the selected row in trees, lists and menus. |
| `title_bar` | Title bar and menu bar background. |
| `title_bar_foreground` | Title bar text and window control glyphs. |
| `activity_bar` | Activity bar (left icon strip) background. |
| `activity_bar_foreground` | Active activity bar icon. |
| `activity_bar_inactive` | Inactive activity bar icon. |
| `sidebar` | Side bar background. |
| `tab_active` | Active editor tab background. |
| `tab_inactive` | Inactive editor tab and tab strip background. |
| `status_bar` | Status bar background. |
| `status_bar_foreground` | Status bar text. |
| `panel` | Bottom panel background (terminal, output, problems, plots). |
| `input` | Text input and dropdown background. |
| `input_border` | Text input border. |
| `button` | Primary button background. |
| `button_foreground` | Primary button text. |
| `button_hover` | Primary button hover background. |
| `scrollbar` | Scrollbar thumb. |
| `scrollbar_hover` | Scrollbar thumb on hover and drag. |
| `widget` | Floating widgets: menus, quick pick, notifications, hovers, find widget. |
| `error` | Errors: squiggles, failed runs, problem counts. |
| `warning` | Warnings. |
| `info` | Informational messages and hints. |
| `success` | Success states: finished runs, saved indicators. |
| `line_highlight` | Editor current line background. |
| `cursor` | Editor caret. |
| `match_highlight` | Find match and search result highlight background. |

## Code colors (`[syntax]`)

These color the editor, the notebook cells and the code shown in docs.

| Key | What it colors |
|---|---|
| `keyword` | Language keywords: over, load, when, end... |
| `number` | Numeric literals. |
| `string` | String literals. |
| `comment` | Comments. |
| `function` | Function names and calls. |
| `type` | Type names: int, float, table... |
| `operator` | Operators and punctuation. |
| `constant` | Constants: pi, true, none, escapes. |
| `variable` | Variables and columns. |
| `identifier` | Other identifiers. |
| `time` | Clock, date and time literals. |
| `error` | Invalid tokens. |

## Chart colors (`[chart]`)

| Key | What it colors |
|---|---|
| `up` | Rising / positive color. |
| `down` | Falling / negative color. |
| `series` | A list of at least 6 colors. Charts take their series colors from it in order. |

Charts can also use these in a `.chart` file as `theme.up`, `theme.down` and `theme.series`, so a chart follows the
active theme (see [Charts](charts.md)). A chart can still override a color with `with up: "#00ff88"`.

## Checking a theme

`python tools/theme_check.py` (from the Scrub source folder) checks every built-in theme for missing keys, invalid colors
and low-contrast code colors. It expects a complete theme, so a short theme of your own that relies on derived colors
is reported as having missing keys; that is expected and the app still loads it.
