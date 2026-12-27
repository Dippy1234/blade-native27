// JavaScript speed of an ARM app: ELECTRON_RUN_AS_NODE=1 App js_speed.js
const t = (n, f) => { const a = process.hrtime.bigint(); f(); console.log(n.padEnd(34) + (Number(process.hrtime.bigint() - a) / 1e6).toFixed(0).padStart(7) + ' ms'); };
t('numbers in a loop', () => { let x = 0; for (let i = 0; i < 3e7; i++) x = (x * 31 + i) | 0; globalThis.a = x; });
t('objects and calls', () => { class P { constructor(a, b) { this.a = a; this.b = b; } sum() { return this.a + this.b; } } let s = 0; for (let i = 0; i < 3e6; i++) s += new P(i, 1).sum(); globalThis.b = s; });
t('text and maps', () => { const m = new Map(); for (let i = 0; i < 200000; i++) { const k = 'k' + (i % 5000); m.set(k, (m.get(k) || 0) + 1); } globalThis.c = m.size; });
t('JSON', () => { const o = []; for (let i = 0; i < 20000; i++) o.push({ id: i, name: 'name ' + i, tags: ['a', 'b'] }); for (let i = 0; i < 5; i++) globalThis.d = JSON.parse(JSON.stringify(o)).length; });
t('sorting', () => { const a = []; let x = 1; for (let i = 0; i < 200000; i++) a.push(x = (x * 1103515245 + 12345) & 0x7fffffff); a.sort((p, q) => p - q); globalThis.e = a[0]; });
t('text search', () => { const s = 'lorem ipsum dolor sit amet '.repeat(20000); let n = 0; for (let i = 0; i < 5; i++) n += (s.match(/d[a-z]+r/g) || []).length; globalThis.f = n; });
t('400 new functions, each run once', () => { let s = 0; for (let i = 0; i < 400; i++) s += new Function('x', 'let y=x+' + i + '; for(let k=0;k<300;k++){ y=(y*3+k)|0; if(y&1) y^=k; } return y;')(i); globalThis.g = s; });
