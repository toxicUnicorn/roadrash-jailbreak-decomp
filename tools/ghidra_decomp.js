// Fetches Ghidra pseudocode (via the GhidraMCP HTTP server) for a list of addresses and writes it to a file.
// Usage: node tools/ghidra_decomp.js out.txt 80014000 80014044 ...
// Отримує псевдокод Ghidra (через HTTP-сервер GhidraMCP) для списку адрес і пише його у файл.
// Використання: node tools/ghidra_decomp.js out.txt 80014000 80014044 ...
const fs = require('fs');
const [out, ...addrs] = process.argv.slice(2);
(async () => {
  let text = '';
  for (const a of addrs) {
    const r = await fetch(`http://127.0.0.1:8080/decompile_function?address=0x${a}`).catch(() => null);
    let body = r ? await r.text() : 'ERR';
    try { const j = JSON.parse(body); body = (j.data && (j.data.code || j.data.decompiled)) || j.code || body; } catch {}
    text += `// ===== ${a} =====\n${String(body).replace(/\r/g, '')}\n`;
  }
  fs.writeFileSync(out, text);
  console.log(`wrote ${addrs.length} functions to ${out}`);
})();
