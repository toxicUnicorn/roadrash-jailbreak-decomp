// Moves top-level typedef structs from a C file into include/game.h, and adds prototypes and extern
// declarations to include/main.h (no duplicates by name).
// Usage: node tools/collect_decls.js [src/main.c]
// Переносить верхньорівневі typedef-структури з C-файлу в include/game.h,
// а прототипи й extern-оголошення додає в include/main.h (без дублікатів за іменем).
// Використання: node tools/collect_decls.js [src/main.c]
const fs = require('fs');
const src = process.argv[2] || 'src/main.c';
const HDR = 'include/main.h';

const declName = (l) => {
  const m = l.match(/^(?:extern [^;]*?(\w+)(?:\[\w*\])?;|[\w* ]+?(\w+)\(.*\);)$/);
  return m ? (m[1] || m[2]) : null;
};

const lines = fs.readFileSync(src, 'utf8').split('\n');
const typedefs = [], decls = [], out = [];
for (let i = 0; i < lines.length;) {
  const l = lines[i];
  if (/^typedef struct/.test(l)) {
    const block = [];
    while (out.length && /^\/\//.test(out[out.length - 1])) block.unshift(out.pop());
    while (!/^\} \w+;/.test(lines[i])) block.push(lines[i++]);
    block.push(lines[i++]);
    typedefs.push(block.join('\n'));
    if (lines[i] === '') i++;
    continue;
  }
  if (/^(extern |void |s32 |u32 |int )/.test(l) && /;\s*$/.test(l) && !/\{/.test(l)) {
    decls.push(l);
    i++;
    continue;
  }
  out.push(l);
  i++;
}

let text = out.join('\n').replace(/\n{3,}/g, '\n\n');
if (!text.includes('#include "main.h"')) {
  text = text.replace('#include "game.h"\n', '#include "game.h"\n#include "main.h"\n');
}
fs.writeFileSync(src, text);

if (typedefs.length) {
  let game = fs.readFileSync('include/game.h', 'utf8');
  game = game.replace(/\n#endif \/\* GAME_H \*\/\n$/, '\n' + typedefs.map((t) => '\n' + t).join('\n') + '\n\n#endif /* GAME_H */\n');
  fs.writeFileSync('include/game.h', game);
}

let hdr = fs.existsSync(HDR) ? fs.readFileSync(HDR, 'utf8')
  : '#ifndef MAIN_H\n#define MAIN_H\n\n#include "game.h"\n\n// Main EXE global variables\n\n// Main EXE and PsyQ functions\n\n#endif /* MAIN_H */\n';
const have = new Set(hdr.split('\n').map(declName).filter(Boolean));
const ext = [], fn = [];
for (const d of decls) {
  const n = declName(d);
  if (!n || have.has(n)) continue;
  have.add(n);
  (d.startsWith('extern') ? ext : fn).push(d);
}
// the anchor is the English comment line plus its optional Ukrainian twin right below it
// якір — англійський рядок коментаря разом із необов'язковим українським двійником під ним
hdr = hdr.replace(/\/\/ Main EXE global variables\n(\/\/[^\n]*\n)?/, (m) => m + ext.map((x) => x + '\n').join(''));
hdr = hdr.replace(/\/\/ Main EXE and PsyQ functions\n(\/\/[^\n]*\n)?/, (m) => m + fn.map((x) => x + '\n').join(''));
fs.writeFileSync(HDR, hdr);
console.log(`typedefs ${typedefs.length}, new extern ${ext.length}, new functions ${fn.length}`);
