// Static data for the mock sidecar: reserved words, fake catalog, keyword docs, docs pages.
// Shapes follow docs/PROTOCOL.md ("catalog.json") and docs/CATALOG.md (sig grammar, categories, kinds).

export const RESERVED = (`
load use python module as over from to step when then otherwise end walk limit branch at in give
jmp skip stop repeat times while for each record define gives show say debug plot chart using with
save where sort by desc asc summarize join on left first last of select drop rename stack describe
add and or not is between before after crosses above below ago true false none outer idx
int float bool text time clock list table any matrix tz
`).split(/\s+/).filter(Boolean);

// Dataset columns the diagnose engine treats as always known.
export const COLUMNS = ["open", "high", "low", "close", "volume", "clock"];

// Other names that exist at run time but are not reserved words.
export const EXTRA_KNOWN = ["rows", "row", "steps", "candles", "line", "lines", "bars", "scatter", "area", "histogram", "heatmap",
  "dot", "box", "rule", "up", "down", "width", "color", "opacity", "size", "label", "theme", "print", "len"];

// name, aliases, category, kind, sig, summary, formula (TeX), keywords, example, result, see_also
const RAW = [
  ["abs", "absolute", "math/elementary", "pure", "(x: float) -> float", "Absolute value.", "|x|", "magnitude modulus absolute value", "abs(-3)", "3", "sign"],
  ["sqrt", "", "math/elementary", "pure", "(x: float) -> float", "Square root; NaN for negative input.", "\\sqrt{x}", "square root radical", "sqrt(16)", "4", "pow"],
  ["exp", "", "math/elementary", "pure", "(x: float) -> float", "Natural exponential e^x.", "e^{x}", "exponential growth euler", "exp(0)", "1", "log"],
  ["log", "ln", "math/elementary", "pure", "(x: float) -> float", "Natural logarithm.", "\\ln x", "logarithm ln natural log", "log(1)", "0", "exp"],
  ["pow", "power", "math/elementary", "pure", "(x: float, y: float) -> float", "x raised to the power y.", "x^{y}", "power exponent raise", "pow(2, 10)", "1024", "sqrt,exp"],
  ["clamp", "", "math/elementary", "pure", "(x: float, lo: float, hi: float) -> float", "Limit x to the range [lo, hi].", "\\min(\\max(x, lo), hi)", "limit bound saturate", "clamp(15, 0, 10)", "10", "min,max"],
  ["sign", "signum", "math/elementary", "pure", "(x: float) -> float", "-1, 0 or 1 according to the sign of x.", "", "sign signum direction", "sign(-2.5)", "-1", "abs"],
  ["round", "", "math/rounding", "pure", "(x: float, digits: int = 0) -> float", "Round to the given number of decimal digits (half away from zero).", "", "round nearest decimals", "round(2.567, 2)", "2.57", "floor,ceil"],
  ["floor", "", "math/rounding", "pure", "(x: float) -> float", "Largest integer not above x.", "\\lfloor x \\rfloor", "floor round down integer", "floor(2.7)", "2", "ceil,round"],
  ["ceil", "ceiling", "math/rounding", "pure", "(x: float) -> float", "Smallest integer not below x.", "\\lceil x \\rceil", "ceiling round up integer", "ceil(2.1)", "3", "floor,round"],
  ["sin", "", "math/trig", "pure", "(x: float) -> float", "Sine of x (radians).", "\\sin x", "sine trigonometry radians", "sin(0)", "0", "cos,tan"],
  ["cos", "", "math/trig", "pure", "(x: float) -> float", "Cosine of x (radians).", "\\cos x", "cosine trigonometry radians", "cos(0)", "1", "sin,tan"],
  ["tan", "", "math/trig", "pure", "(x: float) -> float", "Tangent of x (radians).", "\\tan x", "tangent trigonometry radians", "tan(0)", "0", "sin,cos"],
  ["atan2", "", "math/trig", "pure", "(y: float, x: float) -> float", "Angle of the point (x, y) in radians.", "\\operatorname{atan2}(y, x)", "arctangent angle quadrant", "atan2(1, 1)", "0.785398163397448", "tan"],
  ["normcdf", "norm_cdf", "stats/distributions", "pure", "(x: float, mu: float = 0.0, sigma: float = 1.0) -> float", "Normal cumulative distribution function.", "\\Phi(x) = \\frac{1}{2}\\left[1 + \\operatorname{erf}\\left(\\frac{x-\\mu}{\\sigma\\sqrt{2}}\\right)\\right]", "gaussian cdf probability bell curve", "normcdf(0)", "0.5", "normpdf,norminv"],
  ["normpdf", "norm_pdf", "stats/distributions", "pure", "(x: float, mu: float = 0.0, sigma: float = 1.0) -> float", "Normal probability density function.", "\\varphi(x) = \\frac{1}{\\sigma\\sqrt{2\\pi}} e^{-\\frac{(x-\\mu)^2}{2\\sigma^2}}", "gaussian pdf density bell curve", "normpdf(0)", "0.398942280401433", "normcdf,norminv"],
  ["norminv", "norm_ppf", "stats/distributions", "pure", "(p: float, mu: float = 0.0, sigma: float = 1.0) -> float", "Inverse of the normal CDF (quantile function).", "\\Phi^{-1}(p)", "gaussian quantile ppf inverse probit", "norminv(0.975)", "1.95996398454005", "normcdf"],
  ["zscore", "z_score,standard_score", "stats/normalization", "pure", "(x: float, mean: float, sd: float) -> float", "Standard deviations a value sits from the mean.", "z = \\frac{x - \\mu}{\\sigma}", "standardize normalize outlier sigma", "zscore(12, 10, 2)", "1", "stdev,mean"],
  ["mean", "avg,average", "stats/descriptive", "series", "(xs: series) -> float", "Arithmetic mean, skipping NaN.", "\\bar{x} = \\frac{1}{n}\\sum_{i=1}^{n} x_i", "average mean expected value", "mean([1, 2, 3, 4])", "2.5", "median,sum"],
  ["median", "", "stats/descriptive", "series", "(xs: series) -> float", "Middle value of the sorted series.", "", "middle median 50th percentile", "median([3, 1, 2])", "2", "mean,percentile"],
  ["sum", "total", "stats/descriptive", "series", "(xs: series) -> float", "Sum of the values, skipping NaN.", "\\sum_{i=1}^{n} x_i", "total add sum", "sum([1, 2, 3.5])", "6.5", "mean,cumsum"],
  ["min", "", "stats/descriptive", "series", "(xs: series) -> float", "Smallest value, skipping NaN.", "", "minimum smallest lowest", "min([3, 1, 2])", "1", "max,lowest"],
  ["max", "", "stats/descriptive", "series", "(xs: series) -> float", "Largest value, skipping NaN.", "", "maximum largest highest", "max([3, 1, 2])", "3", "min,highest"],
  ["count", "", "stats/descriptive", "series", "(xs: series) -> int", "Number of non-NaN values.", "", "count length how many", "count([1, 2, 3])", "3", "length"],
  ["stdev", "std,stddev", "stats/dispersion", "series", "(xs: series) -> float", "Sample standard deviation (n - 1).", "s = \\sqrt{\\frac{1}{n-1}\\sum_{i=1}^{n}(x_i - \\bar{x})^2}", "standard deviation volatility spread", "stdev([1, 2, 3, 4])", "1.29099444873581", "variance,zscore"],
  ["variance", "var", "stats/dispersion", "series", "(xs: series) -> float", "Sample variance (n - 1).", "s^2 = \\frac{1}{n-1}\\sum_{i=1}^{n}(x_i - \\bar{x})^2", "variance spread dispersion", "variance([1, 2, 3, 4])", "1.66666666666667", "stdev"],
  ["corr", "correlation,pearson", "stats/correlation", "series", "(xs: series, ys: series) -> float", "Pearson correlation over pairwise complete values.", "r = \\frac{\\operatorname{cov}(x,y)}{s_x s_y}", "correlation pearson relationship", "corr([1, 2, 3, 4], [2, 4, 6, 8])", "1", "cov,slope"],
  ["cov", "covariance", "stats/correlation", "series", "(xs: series, ys: series) -> float", "Sample covariance over pairwise complete values.", "\\operatorname{cov}(x,y) = \\frac{1}{n-1}\\sum (x_i-\\bar{x})(y_i-\\bar{y})", "covariance joint variability", "cov([1, 2, 3], [1, 2, 3])", "1", "corr,variance"],
  ["percentile", "quantile", "stats/descriptive", "series", "(xs: series, p: float) -> float", "Value below which p percent of the data fall (linear interpolation).", "", "percentile quantile rank cut", "percentile([1, 2, 3, 4, 5], 50)", "3", "median"],
  ["unique", "distinct", "series/shape", "series", "(xs: series) -> series", "Distinct values in order of first appearance.", "", "distinct dedupe unique", "unique([1, 2, 2, 3, 1])", "[1, 2, 3]", "sort_values,count"],
  ["sort_values", "sorted", "series/shape", "series", "(xs: series, descending: bool = false) -> series", "Return the values sorted.", "", "sort order ascending descending", "sort_values([3, 1, 2])", "[1, 2, 3]", "unique"],
  ["first_n", "take", "series/shape", "series", "(xs: series, n: int) -> series", "The first n values.", "", "head take first rows", "first_n([5, 6, 7, 8], 2)", "[5, 6]", "length"],
  ["length", "len", "series/shape", "series", "(xs: series) -> int", "Number of elements, including NaN.", "", "length size count elements", "length([1, 2, 3])", "3", "count,first_n"],
  ["cumsum", "cum_sum", "series/cumulative", "series", "(xs: series) -> series", "Running total.", "S_k = \\sum_{i \\le k} x_i", "cumulative running total", "cumsum([1, 2, 3])", "[1, 3, 6]", "sum,diff"],
  ["diff", "", "series/transform", "series", "(xs: series, lag: int = 1) -> series", "Difference between each value and the one lag rows earlier.", "\\Delta x_t = x_t - x_{t-lag}", "difference change delta", "diff([1, 4, 9])", "[nan, 3, 5]", "shift,cumsum"],
  ["shift", "lag", "series/transform", "series", "(xs: series, n: int) -> series", "Move values n rows later (positive n) filling with NaN.", "", "lag shift delay previous", "shift([1, 2, 3], 1)", "[nan, 1, 2]", "diff"],
  ["linreg", "linear_regression", "series/regression", "series", "(xs: series, ys: series) -> (slope: float, intercept: float, r2: float)", "Ordinary least squares fit of ys on xs.", "y = a + b x", "regression fit line least squares trend", "linreg([1, 2, 3], [2, 4, 6])", "(2, 0, 1)", "slope,corr"],
  ["slope", "", "series/regression", "series", "(xs: series, ys: series) -> float", "Slope of the least squares line of ys on xs.", "b = \\frac{\\operatorname{cov}(x,y)}{\\operatorname{var}(x)}", "slope trend gradient beta", "slope([1, 2, 3], [2, 4, 6])", "2", "linreg,corr"],
  ["sma", "", "indicators/moving-average", "stream", "(x: float, n: int) -> float", "Simple moving average of the last n values.", "\\mathrm{SMA}_t = \\frac{1}{n}\\sum_{i=0}^{n-1} x_{t-i}", "moving average simple trend smooth", "over nq\n    avg = sma(close, 20)\nend", "", "ema,rolling_mean"],
  ["ema", "", "indicators/moving-average", "stream", "(x: float, n: int) -> float", "Exponential moving average with alpha = 2 / (n + 1).", "\\mathrm{EMA}_t = \\alpha x_t + (1-\\alpha)\\,\\mathrm{EMA}_{t-1}", "exponential moving average smooth trend", "over nq\n    fast = ema(close, 12)\nend", "", "sma,macd"],
  ["rolling_mean", "", "indicators/moving-average", "stream", "(x: float, n: int) -> float", "Mean of the last n values (NaN until n values seen).", "", "rolling window average mean", "over nq\n    m = rolling_mean(close, 10)\nend", "", "sma,rolling_std"],
  ["rolling_std", "", "indicators/volatility", "stream", "(x: float, n: int) -> float", "Sample standard deviation of the last n values.", "", "rolling window standard deviation volatility", "over nq\n    s = rolling_std(close, 20)\nend", "", "rolling_mean,bollinger"],
  ["rsi", "", "indicators/momentum", "stream", "(x: float, n: int = 14) -> float", "Wilder relative strength index, 0 to 100.", "\\mathrm{RSI} = 100 - \\frac{100}{1 + RS}", "relative strength index momentum overbought oversold", "over nq\n    r = rsi(close, 14)\nend", "", "ema,stochastic"],
  ["macd", "", "indicators/momentum", "stream", "(x: float, fast: int = 12, slow: int = 26, signal: int = 9) -> (macd: float, signal: float, hist: float)", "Moving average convergence divergence line, signal line and histogram.", "\\mathrm{MACD} = \\mathrm{EMA}_{fast} - \\mathrm{EMA}_{slow}", "moving average convergence divergence momentum trend", "over nq\n    m, s, h = macd(close)\nend", "", "ema,rsi"],
  ["stochastic", "stoch", "indicators/momentum", "stream", "(high: float, low: float, close: float, n: int = 14) -> float", "Stochastic oscillator %K, 0 to 100.", "\\%K = 100\\,\\frac{C - L_n}{H_n - L_n}", "stochastic oscillator momentum overbought", "over nq\n    k = stochastic(high, low, close, 14)\nend", "", "rsi,highest,lowest"],
  ["atr", "average_true_range", "indicators/volatility", "stream", "(high: float, low: float, close: float, n: int = 14) -> float", "Wilder average true range.", "\\mathrm{TR}_t = \\max(H_t - L_t, |H_t - C_{t-1}|, |L_t - C_{t-1}|)", "average true range volatility stop distance", "over nq\n    a = atr(high, low, close, 14)\nend", "", "rolling_std,ema"],
  ["bollinger", "bbands", "indicators/volatility", "stream", "(x: float, n: int = 20, k: float = 2.0) -> (mid: float, upper: float, lower: float)", "Bollinger bands: moving average and k standard deviations either side.", "\\mathrm{mid} \\pm k\\,\\sigma_n", "bollinger bands volatility envelope", "over nq\n    mid, up, lo = bollinger(close, 20, 2.0)\nend", "", "sma,rolling_std"],
  ["highest", "rolling_max", "indicators/range", "stream", "(x: float, n: int) -> float", "Highest value of the last n rows.", "", "highest maximum window breakout donchian", "over nq\n    hh = highest(high, 20)\nend", "", "lowest,max"],
  ["lowest", "rolling_min", "indicators/range", "stream", "(x: float, n: int) -> float", "Lowest value of the last n rows.", "", "lowest minimum window breakdown donchian", "over nq\n    ll = lowest(low, 20)\nend", "", "highest,min"],
  ["vwap", "", "indicators/volume", "stream", "(price: float, volume: float) -> float", "Cumulative volume-weighted average price.", "\\mathrm{VWAP}_t = \\frac{\\sum p_i v_i}{\\sum v_i}", "volume weighted average price vwap", "over nq\n    v = vwap(close, volume)\nend", "", "sma,obv"],
  ["obv", "on_balance_volume", "indicators/volume", "stream", "(close: float, volume: float) -> float", "On-balance volume: running sum of signed volume.", "", "on balance volume obv flow", "over nq\n    o = obv(close, volume)\nend", "", "vwap"],
];

function splitTop(s) {
  const out = [];
  let depth = 0;
  let cur = "";
  for (const ch of s) {
    if (ch === "(") depth++;
    if (ch === ")") depth--;
    if (ch === "," && depth === 0) { out.push(cur.trim()); cur = ""; } else cur += ch;
  }
  if (cur.trim()) out.push(cur.trim());
  return out;
}

export function parseSig(sig) {
  const open = sig.indexOf("(");
  let depth = 0;
  let close = -1;
  for (let i = open; i < sig.length; i++) {
    if (sig[i] === "(") depth++;
    if (sig[i] === ")" && --depth === 0) { close = i; break; }
  }
  const params = splitTop(sig.slice(open + 1, close)).map((p) => {
    const m = /^([A-Za-z_]\w*)\s*:\s*([A-Za-z_]\w*)(?:\s*=\s*(.+))?$/.exec(p);
    return { name: m[1], type: m[2], default: m[3] === undefined ? null : m[3].trim() };
  });
  const returns = sig.slice(close + 1).replace(/^\s*->\s*/, "").trim();
  return { params, returns };
}

const DESC = {
  pure: "Scalar function: NaN in gives NaN out.",
  series: "Whole-series function: NaN values are skipped; an empty input gives NaN.",
  stream: "Per-row stateful function for use inside an over block: NaN until enough rows have been seen.",
};

export const FUNCTIONS = RAW.map(([name, aliases, category, kind, sig, summary, formula, keywords, example, result, see]) => {
  const { params, returns } = parseSig(sig);
  return {
    name,
    aliases: aliases ? aliases.split(",") : [],
    category,
    kind,
    sig,
    summary,
    formula,
    description: `${summary} ${DESC[kind]} (Mock catalog entry; values are illustrative.)`,
    keywords: keywords.split(" "),
    example,
    result,
    see_also: see ? see.split(",") : [],
    params,
    returns,
  };
});

// nan and inf cannot be JSON numbers, so their value is the text the language uses.
export const CONSTANTS = [
  { name: "pi", aliases: [], category: "constants/math", type: "float", value: "3.141592653589793", unit: "", summary: "Ratio of a circle's circumference to its diameter.", keywords: ["circle", "archimedes"] },
  { name: "e", aliases: ["euler"], category: "constants/math", type: "float", value: "2.718281828459045", unit: "", summary: "Euler's number, base of the natural logarithm.", keywords: ["euler", "exponential", "natural"] },
  { name: "tau", aliases: [], category: "constants/math", type: "float", value: "6.283185307179586", unit: "", summary: "Full turn in radians, 2 pi.", keywords: ["turn", "circle", "two pi"] },
  { name: "nan", aliases: [], category: "constants/math", type: "float", value: "nan", unit: "", summary: "Not a number: the missing value for floats.", keywords: ["missing", "null", "not a number"] },
  { name: "inf", aliases: ["infinity"], category: "constants/math", type: "float", value: "inf", unit: "", summary: "Positive infinity.", keywords: ["infinity", "unbounded"] },
  { name: "speed_of_light", aliases: ["c0"], category: "constants/physics", type: "float", value: "299792458.0", unit: "m/s", summary: "Speed of light in vacuum.", keywords: ["c", "light speed", "relativity"] },
  { name: "standard_gravity", aliases: ["g0"], category: "constants/physics", type: "float", value: "9.80665", unit: "m/s^2", summary: "Standard acceleration of gravity.", keywords: ["gravity", "g", "acceleration"] },
];

// name | summary | syntax | example
const KW = `
load|Read a CSV or Parquet file into a table.|load "<path>" as <name> [tz "Zone/Name"] [using "<map>"]|load "nq_1m.csv" as nq
use|Import a python file or installed python module.|use python "<file.py>" as <name>|use python "helpers.py" as helpers
python|Selects the python bridge in a use statement.|use python ... as <name>|use python module "scipy.stats" as st
module|Import an installed python module instead of a file.|use python module "<module>" as <name>|use python module "math" as m
as|Names the result of load or use.|load "<path>" as <name>|load "x.csv" as x
over|Run the body once per row of a table.|over <table> [from e] [to e] [step e] ... end|over nq\\n    say close\\nend
from|Start row of an over block.|over <table> from <expr>|over nq from 100
to|Stop row of an over block (exclusive) or a jmp target.|over <table> to <expr>|over nq to 200
step|Default row advance of an over or walk block.|over <table> step <expr>|over nq step 5
when|Conditional (if).|when <cond> ... [otherwise when <cond> ...] [otherwise ...] end|when close > open then say "up"
then|One-line form of when, and the value form of a conditional expression.|when <cond> then <stmt>|when idx is 0 then say "first"
otherwise|Else branch of when or branch.|otherwise [when <cond>]|when x > 0 ... otherwise ... end
end|Closes over, when, branch, walk, loops and define.|end|over nq ... end
walk|Loop the branch cursor forward.|walk [limit N] [step e] ... end|branch at idx\\n    walk limit 10 ... end\\nend
limit|Cap the number of steps of a walk.|walk limit <n>|walk limit 100
branch|Run a body at another row with its own cursor.|[a, b =] branch at <index> [in <table>] ... end|hi = branch at idx + 5\\n    give high\\nend
at|Read a value at a given row.|<column> at <expr>|close at 500
in|Table of a branch, list of for each, or membership test.|for each x in <list>|x in [1, 2, 3]
give|End a branch or function with values.|give <v1>[, <v2>]|give high, low
jmp|End this iteration; the next one runs at the target row.|jmp <row> | jmp +n | jmp to next <cond>|jmp to next volume > 1000
skip|Advance to the next row (jmp +step).|skip|when volume is 0 then skip
stop|End the enclosing block or loop.|stop|when idx > 10 then stop
repeat|Run the body n times.|repeat <n> times ... end|repeat 3 times\\n    say "hi"\\nend
times|Part of repeat.|repeat <n> times|repeat 5 times
while|Loop while a condition holds.|while <cond> ... end|while x < 10\\n    x += 1\\nend
for|Loop header for each.|for each <x> in <list or table> ... end|for each r in trades
each|Part of for each.|for each <x> in <xs>|for each v in [1, 2, 3]
record|Append a row to a global table.|record <name>: <field>[, <field> = <expr>]|record trades: time, entry, held = n
define|Define a function.|define <f>(params) [gives type] ... give <expr> ... end|define half(x) gives float\\n    give x / 2\\nend
gives|Return type annotation of define.|define f(...) gives <type>|define half(x) gives float
show|Print an expression with its name; tables become a grid.|show <expr>|show trades
say|Print a text line.|say <text-expr>|say "mean is {m}"
debug|Print to stderr when debug is on.|debug <text-expr>|debug "row {idx}"
plot|Draw a chart of a table.|plot <type> <table> [using c1, c2] [from a to b] [with opt: value]|plot candles nq
chart|Compose several plot layers into one chart.|chart "title" ... plot ... end|chart "Equity"\\n    plot line eq\\nend
using|Pick columns for plot, or a mapping file for load.|plot <type> <table> using <cols>|plot line nq using clock, close
with|Chart options.|plot ... with <opt>: <value>|plot candles nq with up: "#00ff88"
save|Write a table to CSV or Parquet.|save <table> "<file>"|save trades "trades.parquet"
where|Filter rows.|<table> where <cond>|trades where pnl > 0
sort|Sort a table.|sort <table> by <col> [desc|asc]|sort trades by pnl desc
by|Part of sort, summarize and join.|sort <t> by <col>|sort trades by pnl
desc|Descending sort order.|sort ... by <col> desc|sort trades by pnl desc
asc|Ascending sort order.|sort ... by <col> asc|sort trades by time asc
summarize|Aggregate a table.|summarize <table> by <col>|summarize trades by side
join|Join two tables.|join <a> <b> on <col> [left|outer]|join a b on time
on|Join key.|join <a> <b> on <col>|join a b on time
left|Left join modifier.|join <a> <b> on <col> left|join a b on time left
first|True on the first row of an over block.|when first then ...|when first then say "start"
last|True on the last row of an over block.|when last then ...|when last then say "end"
of|Element type of a list declaration.|list of <type> <name> = []|list of float xs = []
select|Pick columns.|select <table> <cols>|select nq clock, close
drop|Remove columns.|drop <table> <cols>|drop nq volume
rename|Rename a column.|rename <table> <old> to <new>|rename nq px to price
stack|Stack tables vertically.|stack <a>, <b>|stack jan, feb
describe|Print summary statistics of a table.|describe <table>|describe nq
add|Add a derived column.|add <table> <name> = <expr>|add nq range = high - low
and|Logical and.|<a> and <b>|close > open and volume > 100
or|Logical or.|<a> or <b>|x < 0 or x > 10
not|Logical not.|not <a>|when not done
is|Comparison and tests.|<a> is [not] <b> | is between a and b|when volume is between 100 and 500
between|Inclusive range test.|<x> is between <a> and <b>|clock is between 09:30 and 16:00
before|Time comparison.|<t> is before <t2>|time is before 2024-01-01
after|Time comparison.|<t> is after <t2>|time is after 2024-01-01
crosses|Detect a crossing between this row and the previous one.|<a> crosses above|below <b>|fast crosses above slow
above|Direction of crosses.|<a> crosses above <b>|fast crosses above slow
below|Direction of crosses.|<a> crosses below <b>|fast crosses below slow
ago|Read a value some rows earlier.|<column> <n> ago|close 3 ago
true|Boolean literal.|true|done = true
false|Boolean literal.|false|done = false
none|Absence of a value.|none|x = none
outer|Read or write a parent variable from a branch.|outer.<name>|outer.total += 1
idx|Zero-based index of the current row.|idx|say "row {idx}"
int|Whole-number type (int64).|int <name> = <expr>|int n = 5
float|Floating-point type (double).|float <name> = <expr>|float x = 0.5
bool|Boolean type.|bool <name> = <expr>|bool ok = true
text|Text type.|text <name> = <expr>|text s = "hi"
time|Date-time type (ns since epoch, UTC).|time <name> = <expr>|time t = 2024-03-15 09:30
clock|Time-of-day type (ns since midnight).|clock <name> = <expr>|clock open_t = 09:30
list|List type.|list of <type> <name> = []|list of int xs = [1, 2, 3]
table|Table type.|table <name>|show nq
any|Dynamic value type.|any <name> = <expr>|any v = helpers.f(1)
matrix|Matrix type.|matrix of a, b, c|m = matrix of x, y
tz|Time zone for naive timestamps.|load ... tz "Zone/Name"|load "x.csv" as x tz "America/New_York"
`;

export const KEYWORDS = KW.trim().split("\n").map((line) => {
  // Some syntax fields contain "|", so only the first two and the last field are positional.
  const f = line.split("|");
  return { name: f[0], summary: f[1], syntax: f.slice(2, -1).join("|"), example: f[f.length - 1].replace(/\\n/g, "\n") };
});

export const PAGES = [
  { id: "getting-started", title: "Getting started", file: "getting-started.md", headings: ["Install", "Your first script", "Running a script", "Notebooks"] },
  { id: "language", title: "The Scrub language", file: "language.md", headings: ["Statements", "The over block", "jmp and branch", "Types", "Strings and formatting"] },
  { id: "functions", title: "Function reference", file: "functions.md", headings: ["Pure functions", "Series functions", "Stream functions", "Constants"] },
];
