// Evaluation queries for the math search. Shared by search-eval.test.ts and search-eval.mjs.
// A case passes when one of `expect` (a name or alias) is in the top 3 results, or at rank 1 when top1 is set.
// Cases whose expected names are all missing from the catalog under test are skipped, so the same file
// works against the supplementary fixture and against the full catalog.

import type { Kind } from '../src/lib/search/types.ts';

export interface EvalCase {
  q: string;
  /** Any of these names/aliases/ids counts as a hit. */
  expect?: string[];
  /** Must be rank 1 instead of top 3. */
  top1?: boolean;
  /** Check every one of the top results (up to `topN`) satisfies a property instead of naming a function. */
  allKind?: Kind;
  allSig?: string[];
  allRet?: string;
  noneNamed?: RegExp;
  topN?: number;
  group: string;
  /** Written after tuning, never tuned against. */
  holdout?: boolean;
}

const cases: EvalCase[] = [];
function add(group: string, rows: Array<[string, string[]] | [string, string[], 1]>, holdout = false): void {
  for (const r of rows) cases.push({ q: r[0], expect: r[1], top1: r.length === 3 && r[2] === 1, group, holdout });
}

// ---- exact names and aliases: rank 1
add('exact', [
  ['stdev', ['stdev'], 1], ['zscore', ['zscore'], 1], ['rolling_mean', ['rolling_mean'], 1], ['sharpe_ratio', ['sharpe_ratio'], 1],
  ['max_drawdown', ['max_drawdown'], 1], ['atan2', ['atan2'], 1], ['log1p', ['log1p'], 1], ['hypot', ['hypot'], 1],
  ['kelly_fraction', ['kelly_fraction'], 1], ['erf', ['erf'], 1], ['gcd', ['gcd'], 1], ['levenshtein', ['levenshtein'], 1],
  ['black_scholes_call', ['black_scholes_call'], 1], ['cagr', ['cagr'], 1], ['ema', ['ema'], 1], ['rsi', ['rsi'], 1], ['macd', ['macd'], 1],
  ['vwap', ['vwap'], 1], ['sigmoid', ['sigmoid'], 1], ['factorial', ['factorial'], 1], ['speed_of_light', ['speed_of_light'], 1],
  ['pi', ['pi'], 1], ['jmp', ['jmp'], 1], ['branch', ['branch'], 1], ['median', ['median'], 1], ['variance', ['variance'], 1],
  ['correlation', ['correlation'], 1], ['skewness', ['skewness'], 1], ['rolling_zscore', ['rolling_zscore'], 1], ['percent_rank', ['percent_rank'], 1],
  ['fibonacci', ['fibonacci'], 1], ['haversine', ['haversine'], 1], ['bollinger', ['bollinger'], 1], ['atr', ['atr'], 1], ['npv', ['npv'], 1],
  ['trapz', ['trapz'], 1], ['normal_cdf', ['normal_cdf'], 1], ['cum_sum', ['cum_sum', 'cumsum'], 1], ['drawdown_series', ['drawdown_series'], 1],
]);
add('alias', [
  ['avg', ['mean']], ['std', ['stdev']], ['ols', ['linreg']], ['ncr', ['combinations']], ['sd', ['stdev']], ['cumsum', ['cum_sum']], ['ewma', ['ema', 'ewm_mean']],
  ['c0', ['speed_of_light']], ['fft', ['fft_magnitude']], ['probit', ['normal_ppf']], ['hcf', ['gcd']], ['geomean', ['geometric_mean']],
  ['expit', ['sigmoid']], ['moving_average', ['sma', 'rolling_mean']], ['pearson', ['correlation']], ['cov', ['covariance']],
]);

// ---- natural language questions
add('natural', [
  ['how do I calculate the standard deviation of a series', ['stdev', 'stdev_pop']],
  ['what is the average of a list of numbers', ['mean']],
  ['formula for compound annual growth rate', ['cagr']],
  ['how to compute volatility', ['stdev', 'rolling_std', 'realized_vol', 'annualize_volatility', 'annualize_vol', 'stdev_pop']],
  ['moving average', ['sma', 'rolling_mean', 'moving_average']],
  ['exponential smoothing', ['ema', 'ewm_mean', 'ewm_mean_span']],
  ['percent change between consecutive rows', ['pct_change', 'percent_change', 'simple_returns']],
  ['remove duplicates from a list', ['unique']],
  ['sort numbers from smallest to largest', ['sort_values']],
  ['fill missing values by interpolation', ['interpolate_linear', 'fill_nan_linear', 'fill_nan_interp', 'ffill']],
  ['worst peak to trough decline', ['max_drawdown', 'drawdown_series', 'top_drawdowns']],
  ['risk adjusted return', ['sharpe_ratio', 'sortino_ratio', 'calmar_ratio', 'treynor_ratio', 'information_ratio']],
  ['how much should I bet', ['kelly_fraction', 'position_size']],
  ['probability of k successes in n coin flips', ['binomial_pmf']],
  ['area under a curve from samples', ['trapz', 'simpson']],
  ['convert celsius to fahrenheit', ['celsius_to_fahrenheit']],
  ['distance between two gps coordinates', ['haversine']],
  ['number of ways to choose k items from n', ['combinations']],
  ['check whether a number is prime', ['is_prime']],
  ['how many days between two dates', ['days_between']],
  ['is it a weekend', ['is_weekend']],
  ['convert text to uppercase', ['upper']],
  ['remove spaces around text', ['trim']],
  ['edit distance between two strings', ['levenshtein']],
  ['inverse of the normal distribution', ['normal_ppf']],
  ['z critical value for 95 percent', ['normal_ppf']],
  ['is my data normally distributed', ['shapiro_wilk']],
  ['test if two means are different', ['t_test']],
  ['correlation between two series', ['correlation']],
  ['line of best fit', ['linreg', 'linreg_slope']],
  ['measure of fat tails', ['kurtosis']],
  ['asymmetry of a distribution', ['skewness']],
  ['what percentile is a value', ['percentile_rank', 'percent_rank']],
  ['detect outliers', ['modified_zscore', 'iqr_outlier_flags', 'hampel_flags', 'zscore_outlier_flags', 'tukey_fences', 'winsorize']],
  ['smooth noisy data', ['savgol_smooth', 'kalman_smooth', 'sma', 'ema', 'rolling_mean', 'rolling_median']],
  ['dominant frequency in a signal', ['periodogram', 'fft_magnitude']],
  ['momentum oscillator overbought oversold', ['rsi', 'stochastic', 'williams_r', 'cci', 'mfi']],
  ['highest high and lowest low channel', ['donchian']],
  ['trailing stop indicator', ['parabolic_sar', 'supertrend', 'atr']],
  ['how many contracts to trade for a given risk', ['position_size']],
  ['present value of a future cash flow', ['present_value', 'npv']],
  ['monthly loan payment', ['pmt']],
  ['price of a bond', ['bond_price']],
  ['option sensitivity to the underlying price', ['bs_delta', 'option_delta']],
  ['solve for implied volatility', ['implied_vol']],
  ['simulate a stock price path', ['gbm_paths']],
  ['rank of each element', ['rank', 'rank_values']],
  ['median absolute deviation', ['mad', 'median_abs_dev', 'median_abs_deviation']],
  ['income inequality coefficient', ['gini', 'gini_coefficient']],
  ['what is eulers number', ['e', 'euler_number']],
  ['acceleration due to gravity', ['standard_gravity']],
  ['boltzmann constant', ['boltzmann']],
  ['how many items in the series', ['count_valid', 'count', 'length']],
  ['smallest value in a series', ['min', 'minimum']],
  ['largest value', ['max', 'maximum']],
  ['sum of all values', ['total', 'sum']],
  ['most common value', ['mode']],
  ['middle value of sorted data', ['median']],
  ['how spread out is my data', ['stdev', 'variance', 'iqr', 'value_range', 'mad']],
  ['convert degrees to radians', ['radians', 'deg2rad']],
  ['square root of a number', ['sqrt']],
  ['natural logarithm', ['log']],
  ['round a price to the nearest tick', ['tick_round']],
  ['volume weighted average price', ['vwap']],
  ['average true range', ['atr']],
  ['relative strength index', ['rsi']],
]);

// ---- synonyms and concepts
add('synonym', [
  ['dispersion', ['stdev', 'variance', 'iqr', 'coef_variation', 'coefficient_of_variation']],
  ['sigma', ['stdev', 'stdev_pop']],
  ['co-movement of two assets', ['correlation', 'covariance', 'beta']],
  ['trend line', ['linreg', 'linreg_slope', 'rolling_slope']],
  ['bell curve density', ['normal_pdf']],
  ['significance p-value for means', ['t_test', 't_test_1samp']],
  ['shift a series by one row', ['lag', 'lead']],
  ['previous value', ['lag']],
  ['next row value', ['lead']],
  ['running total', ['cum_sum', 'cumsum']],
  ['highest so far', ['cum_max']],
  ['growth of one dollar', ['cumulative_returns', 'equity_from_returns', 'cum_returns']],
  ['least squares', ['linreg', 'lstsq', 'polyfit']],
  ['bayes theorem posterior', ['bayes_posterior']],
  ['markov chain steady state', ['markov_stationary']],
  ['time value of money discounting', ['present_value', 'npv', 'future_value']],
  ['interest rate risk of a bond', ['bond_duration']],
  ['euclidean length of a vector', ['norm', 'hypot']],
  ['angle between two vectors', ['cosine_similarity']],
  ['matrix determinant', ['det']],
  ['solve linear equations', ['solve_linear', 'lstsq']],
  ['principal components', ['pca']],
  ['downside risk', ['sortino_ratio', 'downside_deviation']],
  ['tail risk expected loss', ['expected_shortfall', 'value_at_risk']],
  ['win loss ratio', ['profit_factor', 'win_rate', 'payoff_ratio']],
  ['bid ask midpoint', ['mid_price', 'microprice']],
  ['order book pressure', ['order_imbalance', 'microprice']],
  ['gamma function generalized factorial', ['gamma_fn']],
  ['cylindrical harmonics', ['bessel_j0', 'bessel_j1']],
  ['two sample comparison nonparametric', ['mann_whitney', 'ks_test']],
  ['reversion speed', ['half_life']],
  ['persistence of a time series', ['hurst_exponent']],
  ['cumulative growth equity curve', ['cumulative_returns', 'equity_from_returns', 'cum_returns', 'equity_curve']],
  ['coefficient of determination', ['r_squared', 'rolling_r2']],
  ['confidence band for the average', ['confidence_interval', 'sem']],
  ['leap year check', ['is_leap_year']],
  ['business days between dates', ['business_days_between']],
  ['epoch timestamp', ['unix_seconds', 'from_unix']],
  ['join strings together', ['join_text']],
  ['find and replace in text', ['replace_text']],
  ['fraction of correct predictions', ['accuracy_score']],
  ['harmonic mean of precision and recall', ['f1_score']],
]);

// ---- typos
add('typo', [
  ['standrad deviation', ['stdev', 'stdev_pop']],
  ['corelation', ['correlation']],
  ['varience', ['variance', 'variance_pop']],
  ['skewnes', ['skewness']],
  ['kurtosys', ['kurtosis']],
  ['sharp ratio', ['sharpe_ratio']],
  ['movin average', ['sma', 'rolling_mean', 'moving_average']],
  ['exponetial moving average', ['ema']],
  ['drowdown', ['max_drawdown', 'drawdown_series']],
  ['bollinger bnads', ['bollinger']],
  ['fibonaci', ['fibonacci']],
  ['histagram', ['histogram', 'bin_counts', 'hist_counts']],
  ['percentil', ['percentile', 'percentile_rank']],
  ['medain', ['median']],
  ['autocorrelaton', ['autocorrelation']],
  ['stdv', ['stdev']],
  ['hypotenus', ['hypot']],
  ['logrithm', ['log']],
  ['intepolation', ['interp_linear', 'interpolate_linear', 'interp1d', 'lerp']],
  ['covarience', ['covariance']],
]);

// ---- formulas and symbols
add('formula', [
  ['σ', ['stdev', 'stdev_pop', 'zscore']],
  ['x - mean / sd', ['zscore', 'zscore_series']],
  ['(x - μ) / σ', ['zscore', 'zscore_series']],
  ['sqrt(x^2+y^2)', ['hypot']],
  ['e^x', ['exp']],
  ['n choose k', ['combinations']],
  ['\\binom{n}{k}', ['combinations', 'binomial_pmf']],
  ['1/(1+e^-x)', ['sigmoid']],
  ['n!', ['factorial']],
  ['√x', ['sqrt']],
  ['ln x', ['log']],
  ['x^y', ['pow']],
  ['sin(x)/cos(x)', ['tan']],
  ['(1+r)^n', ['future_value']],
  ['cov(x,y) / var(x)', ['beta', 'linreg_slope']],
  ['pi*r^2', ['circle_area']],
  ['1/2 m v^2', ['kinetic_energy']],
  ['9/5 C + 32', ['celsius_to_fahrenheit']],
  ['\\frac{x - \\mu}{\\sigma}', ['zscore', 'zscore_series']],
  ['\\sqrt{x^2 + y^2}', ['hypot']],
  ['S N(d1) - K e^{-rT} N(d2)', ['black_scholes_call']],
  ['2 pi r', ['circumference']],
]);

// ---- signature queries
cases.push({ q: '(series, int)', group: 'signature', allSig: ['series', 'int'], topN: 3 });
cases.push({ q: '(float, float) -> float', group: 'signature', allSig: ['float', 'float'], allRet: 'float', topN: 3 });
cases.push({ q: '-> matrix', group: 'signature', allRet: 'matrix', topN: 3 });
cases.push({ q: '(matrix) -> float', group: 'signature', allSig: ['matrix'], allRet: 'float', topN: 3 });
cases.push({ q: '(text, text)', group: 'signature', allSig: ['text', 'text'], topN: 3 });

// ---- operators and filters
cases.push({ q: 'kind:stream average', group: 'operator', allKind: 'stream', topN: 3 });
cases.push({ q: 'kind:const light', group: 'operator', allKind: 'const', topN: 1, expect: ['speed_of_light'] });
cases.push({ q: 'cat:linalg inverse', group: 'operator', expect: ['inverse'] });
cases.push({ q: '"standard deviation" -rolling', group: 'operator', expect: ['stdev'], noneNamed: /rolling/, topN: 10 });
cases.push({ q: 'kind:keyword loop', group: 'operator', allKind: 'keyword', topN: 3 });
cases.push({ q: 'cat:statistics regression', group: 'operator', expect: ['linreg', 'linreg_slope'] });

// ---- language keywords and doc pages
add('language', [
  ['how do I jump to another row', ['jmp']],
  ['look into the future', ['branch']],
  ['return a value from a branch', ['give']],
  ['loop over every row', ['over']],
  ['write results to a file', ['save']],
  ['if condition', ['when']],
  ['print debug output', ['debug', 'say']],
  ['crossover signal', ['crosses', 'crosses_above']],
  ['getting started tutorial', ['getting-started', 'Getting started']],
  ['custom chart types', ['charts', 'Charts and custom chart types']],
  ['dark theme configuration', ['themes', 'Themes and configuration']],
  ['call python code', ['python', 'use', 'Calling Python']],
  ['group by and aggregate', ['summarize']],
  ['stop the loop early', ['stop']],
  ['skip this row', ['skip']],
  ['read the value from a previous row', ['ago']],
  ['append a row to results', ['record']],
]);

// ---- holdout: written after tuning, not used for tuning
add('holdout', [
  ['sample variance', ['variance']],
  ['how to calculate the weighted average', ['weighted_mean', 'wavg']],
  ['smallest common multiple', ['lcm']],
  ['p-value of a chi square test', ['chi2_test']],
  ['number of trading days per year', ['trading_days_per_year']],
  ['difference between consecutive values', ['diff']],
  ['log returns of a price series', ['log_return', 'log_returns']],
  ['annualized volatility', ['annualize_vol', 'annualize_volatility', 'realized_vol']],
  ['rolling correlation window', ['rolling_corr']],
  ['sine of an angle', ['sin']],
  ['power spectral density', ['periodogram']],
  ['mean of positive numbers multiplicative', ['geometric_mean']],
  ['chance of rare events count', ['poisson_pmf']],
  ['distance from the mean in standard deviations', ['zscore', 'zscore_series', 'rolling_zscore']],
  ['rescale values to between 0 and 1', ['minmax_scale', 'rescale']],
  ['limit a number to a range', ['clip', 'clamp', 'clamp01']],
  ['cholesky factor', ['cholesky']],
  ['matrix multiplication', ['matmul']],
  ['transpose a matrix', ['transpose']],
  ['stochastic oscillator', ['stochastic']],
  ['commodity channel index', ['cci']],
  ['on balance volume', ['obv']],
  ['goodness of fit', ['r_squared', 'rolling_r2']],
  ['probability density of the normal distribution', ['normal_pdf']],
  ['tan inverse', ['atan']],
  ['date of the month end', ['end_of_month']],
  ['what quarter is this date in', ['quarter_of']],
  ['uppercase', ['upper']],
  ['stdevv', ['stdev']],
  ['rollin mean', ['rolling_mean']],
  ['expected shortfall cvar', ['expected_shortfall']],
  ['hurst', ['hurst_exponent']],
  ['inverse hyperbolic tangent', ['atanh']],
  ['n factorial', ['factorial']],
  ['count of non missing values', ['count_valid']],
  ['kendall rank correlation', ['kendall_tau']],
  ['spearman', ['spearman']],
  ['volume profile', ['volume_delta', 'vwap']],
  ['compound interest', ['future_value', 'compound_growth', 'effective_annual_rate', 'compound_rate']],
  ['difference of squares from the mean', ['variance', 'sum_squared_deviations', 'variance_pop']],
  ['ratio of gains to losses', ['profit_factor', 'omega_ratio', 'gain_to_pain_ratio', 'payoff_ratio']],
  ['market beta', ['beta']],
  ['average deviation from the mean', ['mean_abs_dev', 'mean_absolute_deviation', 'mad']],
  ['fraction of winning trades', ['win_rate', 'percent_positive_periods']],
  ['how fast does a series revert to the mean', ['half_life']],
], true);

export const CASES: EvalCase[] = cases;
