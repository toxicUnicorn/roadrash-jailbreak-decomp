// Renames symbols: adds them to symbol_addrs*.txt and replaces the old names in src/, include/, rodata/, nonmatching/.
// Usage: node tools/rename.js names.txt
// names.txt line format: `NewName = 0xADDR; // type:func|data` (as in symbol_addrs.txt).
// The old name is derived from the address: func_XXXXXXXX or D_XXXXXXXX. Run `make split` afterwards.
// Перейменовує символи: додає їх у symbol_addrs*.txt і замінює старі імена в src/, include/, rodata/, nonmatching/.
// Використання: node tools/rename.js names.txt
// Формат рядка names.txt: `NewName = 0xADDR; // type:func|data` (як у symbol_addrs.txt).
// Стару назву визначаємо за адресою: func_XXXXXXXX або D_XXXXXXXX. Після цього треба запустити `make split`.
const fs = require('fs');
const path = require('path');

const list = fs.readFileSync(process.argv[2], 'utf8').split('\n')
  .map((l) => l.match(/^\s*(\w+)\s*=\s*0x([0-9A-Fa-f]{8});(?:\s*\/\/\s*type:(\w+))?/)).filter(Boolean)
  .map((m) => ({ name: m[1], addr: m[2].toUpperCase(), type: m[3] || 'data' }));

const addr = (a) => parseInt(a, 16);
const symFile = (a) => {
  // the EXE lies below 0x8005B5E8; the overlays are above it, and their symbol names are added by hand (see
  // tools/rename_ovl.py), not by this script
  // EXE лежить нижче від 0x8005B5E8; вище — оверлеї, назви їхніх символів додаємо вручну (див.
  // tools/rename_ovl.py), а не цим скриптом
  return addr(a) < 0x8005B5E8 || addr(a) >= 0x800CD670 ? 'symbol_addrs.txt' : null;
};

const symText = fs.readFileSync('symbol_addrs.txt', 'utf8');
const lines = symText.split('\n');
for (const s of list) {
  const file = symFile(s.addr);
  if (!file) { console.log(`skipped ${s.name}: address is in the overlay area`); continue; }
  const idx = lines.findIndex((l) => l.includes(`= 0x${s.addr};`));
  const entry = s.type === 'func' ? `${s.name} = 0x${s.addr}; // type:func` : `${s.name} = 0x${s.addr};`;
  if (idx >= 0) lines[idx] = entry; else lines.push(entry);
}
const header = lines.filter((l) => l.startsWith('//'));
const body = lines.filter((l) => l && !l.startsWith('//'))
  .sort((a, b) => addr(a.match(/0x([0-9A-F]{8})/)[1]) - addr(b.match(/0x([0-9A-F]{8})/)[1]));
fs.writeFileSync('symbol_addrs.txt', [...header, ...body].join('\n') + '\n');

const files = [];
const walk = (d) => {
  if (!fs.existsSync(d)) return;
  for (const f of fs.readdirSync(d)) {
    const p = path.join(d, f);
    if (fs.statSync(p).isDirectory()) walk(p);
    else if (/\.(c|h|s)$/.test(f)) files.push(p);
  }
};
['src', 'include', 'rodata', 'nonmatching'].forEach(walk);

let changed = 0;
for (const f of files) {
  let t = fs.readFileSync(f, 'utf8');
  const orig = t;
  for (const s of list) {
    for (const old of [`func_${s.addr}`, `D_${s.addr}`]) {
      t = t.replace(new RegExp(`\\b${old}\\b`, 'g'), s.name);
    }
  }
  if (t !== orig) { fs.writeFileSync(f, t); changed++; }
}
console.log(`renamed ${list.length} symbols, files changed: ${changed}`);
