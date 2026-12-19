// Porter (1980) stemmer. Operates on lowercase ascii words; anything else is returned untouched.

const step2map: Record<string, string> = {
  ational: 'ate', tional: 'tion', enci: 'ence', anci: 'ance', izer: 'ize', bli: 'ble', alli: 'al',
  entli: 'ent', eli: 'e', ousli: 'ous', ization: 'ize', ation: 'ate', ator: 'ate', alism: 'al',
  iveness: 'ive', fulness: 'ful', ousness: 'ous', aliti: 'al', iviti: 'ive', biliti: 'ble', logi: 'log',
};
const step3map: Record<string, string> = {
  icate: 'ic', ative: '', alize: 'al', iciti: 'ic', ical: 'ic', ful: '', ness: '',
};

const C = '[^aeiou]';
const V = '[aeiouy]';
const CC = `${C}[^aeiouy]*`;
const VV = `${V}[aeiou]*`;
const mgr0 = new RegExp(`^(${CC})?${VV}${CC}`);
const meq1 = new RegExp(`^(${CC})?${VV}${CC}(${VV})?$`);
const mgr1 = new RegExp(`^(${CC})?${VV}${CC}${VV}${CC}`);
const sV = new RegExp(`^(${CC})?${V}`);
const reStep2 = /^(.+?)(ational|tional|enci|anci|izer|bli|alli|entli|eli|ousli|ization|ation|ator|alism|iveness|fulness|ousness|aliti|iviti|biliti|logi)$/;
const reStep3 = /^(.+?)(icate|ative|alize|iciti|ical|ful|ness)$/;
const reStep4 = /^(.+?)(al|ance|ence|er|ic|able|ible|ant|ement|ment|ent|ou|ism|ate|iti|ous|ive|ize)$/;
const reStep4b = /^(.+?)(s|t)(ion)$/;

export function porterStem(word: string): string {
  if (word.length < 3 || !/^[a-z]+$/.test(word)) return word;
  let w = word;
  const first = w[0];
  if (first === 'y') w = 'Y' + w.slice(1);

  let m: RegExpExecArray | null;
  // step 1a
  if (/^(.+?)(ss|i)es$/.test(w)) w = w.replace(/^(.+?)(ss|i)es$/, '$1$2');
  else if (/^(.+?)([^s])s$/.test(w)) w = w.replace(/^(.+?)([^s])s$/, '$1$2');
  // step 1b
  if ((m = /^(.+?)eed$/.exec(w))) {
    if (mgr0.test(m[1])) w = w.slice(0, -1);
  } else if ((m = /^(.+?)(ed|ing)$/.exec(w)) && sV.test(m[1])) {
    w = m[1];
    if (/(at|bl|iz)$/.test(w)) w += 'e';
    else if (/([^aeiouylsz])\1$/.test(w)) w = w.slice(0, -1);
    else if (new RegExp(`^${CC}${V}[^aeiouwxy]$`).test(w)) w += 'e';
  }
  // step 1c
  if ((m = /^(.+?)y$/.exec(w)) && sV.test(m[1])) w = m[1] + 'i';
  // step 2
  if ((m = reStep2.exec(w)) && mgr0.test(m[1])) w = m[1] + step2map[m[2]];
  // step 3
  if ((m = reStep3.exec(w)) && mgr0.test(m[1])) w = m[1] + step3map[m[2]];
  // step 4
  if ((m = reStep4.exec(w))) {
    if (mgr1.test(m[1])) w = m[1];
  } else if ((m = reStep4b.exec(w)) && mgr1.test(m[1] + m[2])) {
    w = m[1] + m[2];
  }
  // step 5
  if ((m = /^(.+?)e$/.exec(w))) {
    if (mgr1.test(m[1]) || (meq1.test(m[1]) && !new RegExp(`^${CC}${V}[^aeiouwxy]$`).test(m[1]))) w = m[1];
  }
  if (/ll$/.test(w) && mgr1.test(w)) w = w.slice(0, -1);

  if (first === 'y') w = 'y' + w.slice(1);
  return w;
}
