// Stocks Tile -- the tile's pure helpers (no gi:// imports), so node tests
// them outside the shell: node tools/test_tile_lib.mjs
//
// The other half of model/Snapshot (C++): parseSnapshot reads exactly what
// Stocks writes to ~/.cache/stocks/ticker.json. Change one, change the other.

export const MINUS = '−';

// Text -> {items, updated, demo} or {error}. Tolerant: a bad item is dropped,
// a missing field is a dash.
export function parseSnapshot(text) {
    let j;
    try {
        j = JSON.parse(text);
    } catch (e) {
        return {error: 'Stocks has not written its ticker yet.'};
    }
    if (!j || typeof j !== 'object' || j.version !== 1 || !Array.isArray(j.items))
        return {error: 'Update Stocks: this ticker file is from another version.'};
    const items = [];
    for (const it of j.items) {
        if (!it || typeof it !== 'object' || typeof it.label !== 'string')
            continue;
        items.push({
            symbol: typeof it.symbol === 'string' ? it.symbol : '',
            label: it.label,
            price: typeof it.price === 'string' ? it.price : '—',
            change: typeof it.change === 'string' ? prettyMinus(it.change) : '',
            dir: it.dir > 0 ? 1 : it.dir < 0 ? -1 : 0,
        });
    }
    return {
        items,
        updated: Number.isFinite(j.updated) ? j.updated : 0,
        demo: j.demo === true,
    };
}

// "-1.10%" -> "−1.10%": a real minus reads better in the panel's font.
export function prettyMinus(s) {
    return s.startsWith('-') ? MINUS + s.slice(1) : s;
}

// The tile's subtitle: the first `max` markets' changes, short.
// "Dow +0.42% · S&P 500 −1.10%"
export function subtitle(snap, max = 2) {
    if (!snap || snap.error)
        return 'Open Stocks';
    const parts = snap.items.filter(i => i.change).slice(0, max).map(i => `${i.label} ${i.change}`);
    return parts.length ? parts.join(' · ') : 'No quotes yet';
}

// "just now", "4 min ago", "2 h ago", "Dec 3" -- how old the numbers are.
export function ageText(updated, nowSecs) {
    if (!updated)
        return 'No quotes yet';
    const d = Math.max(0, nowSecs - updated);
    if (d < 90)
        return 'Updated just now';
    if (d < 3600)
        return `Updated ${Math.round(d / 60)} min ago`;
    if (d < 86400)
        return `Updated ${Math.round(d / 3600)} h ago`;
    const t = new Date(updated * 1000);
    const mon = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'][t.getMonth()];
    return `Updated ${mon} ${t.getDate()}`;
}

// The style class for a change: up / down / flat.
export function dirClass(dir) {
    return dir > 0 ? 'stocks-tile-up' : dir < 0 ? 'stocks-tile-down' : 'stocks-tile-flat';
}
