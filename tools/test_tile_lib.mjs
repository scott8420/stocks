// node tools/test_tile_lib.mjs [build/tile-fixture.json]
// The tile's pure helpers. Run after stocks_selftest, which writes
// build/tile-fixture.json with model/Snapshot: the JS side parses exactly
// what the C++ side wrote.
import {readFileSync, existsSync} from 'node:fs';
import {parseSnapshot, subtitle, ageText, dirClass, prettyMinus, MINUS} from '../extension/stocks-tile@scott8420.github.io/lib.js';

let pass = 0, fail = 0;
function check(name, ok, detail = '') {
    if (ok) { pass++; console.log(`  PASS  ${name}`); }
    else { fail++; console.log(`  FAIL  ${name}  ${detail}`); }
}

const fixture = process.argv[2] ?? new URL('../build/tile-fixture.json', import.meta.url).pathname;
if (existsSync(fixture)) {
    const s = parseSnapshot(readFileSync(fixture, 'utf8'));
    check('fixture: the C++ file parses', !s.error && s.items.length === 2, JSON.stringify(s));
    check('fixture: fields', s.items[0].label === 'Dow' && s.items[0].price === '44,789.90' &&
          s.items[0].dir === 1 && s.items[1].dir === -1 && s.updated === 1765400400 && s.demo === true);
    check('fixture: minus made pretty', s.items[1].change === `${MINUS}1.10%`, s.items[1].change);
    check('fixture: subtitle', subtitle(s) === `Dow +0.42% · Russell 2000 ${MINUS}1.10%`, subtitle(s));
} else {
    check('fixture: build/tile-fixture.json exists (run ./build/stocks_selftest first)', false, fixture);
}

check('parse: not JSON -> error', !!parseSnapshot('nope').error);
check('parse: empty file -> error', !!parseSnapshot('').error);
check('parse: wrong version -> error', !!parseSnapshot('{"version":2,"items":[]}').error);
const bad = parseSnapshot('{"version":1,"items":[{"label":"A"},null,{"price":"1"},{"label":"B","change":"+1%","dir":5}]}');
check('parse: tolerant (bad items dropped, dashes for missing)',
      !bad.error && bad.items.length === 2 && bad.items[0].price === '—' && bad.items[1].dir === 1);
check('parse: no updated -> 0', parseSnapshot('{"version":1,"items":[]}').updated === 0);
check('subtitle: error -> Open Stocks', subtitle({error: 'x'}) === 'Open Stocks');
check('subtitle: no changes yet', subtitle({items: [{label: 'Dow', change: ''}]}) === 'No quotes yet');
check('subtitle: max 2', subtitle({items: [{label: 'A', change: '+1%'}, {label: 'B', change: '+2%'}, {label: 'C', change: '+3%'}]})
      === 'A +1% · B +2%');
check('minus: only a leading hyphen', prettyMinus('-1') === `${MINUS}1` && prettyMinus('+1') === '+1' && prettyMinus('a-b') === 'a-b');
const now = 1765400400;
check('age: none', ageText(0, now) === 'No quotes yet');
check('age: just now', ageText(now - 30, now) === 'Updated just now');
check('age: minutes', ageText(now - 600, now) === 'Updated 10 min ago');
check('age: hours', ageText(now - 7200, now) === 'Updated 2 h ago');
check('age: days -> a date', /^Updated [A-Z][a-z]{2} \d+$/.test(ageText(now - 3 * 86400, now)));
check('age: clock skew is not negative', ageText(now + 100, now) === 'Updated just now');
check('dirClass', dirClass(1) === 'stocks-tile-up' && dirClass(-2) === 'stocks-tile-down' && dirClass(0) === 'stocks-tile-flat');

console.log('-----------------------------------------------');
console.log(`${pass} pass / ${fail} fail`);
process.exit(fail ? 1 : 0);
