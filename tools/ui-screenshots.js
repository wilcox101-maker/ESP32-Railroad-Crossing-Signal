// Render the firmware's web UI (src/web_page.h) with mocked API responses and screenshot it
// with headless Edge (Windows). Usage:
//   node tools/ui-screenshots.js <projectDir> <outDir> ["Site name"]
// The site name defaults to "Railroad Crossing", the public default in config.h.
const fs = require('fs'), path = require('path'), { execFileSync } = require('child_process');
const [proj, out, site = 'Railroad Crossing'] = process.argv.slice(2);
const EDGE = 'C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe';
const wp = fs.readFileSync(path.join(proj, 'src/web_page.h'), 'utf8');
// Rebuild the C++ string: raw-literal pieces joined by the SITE_NAME macro.
const html = [...wp.matchAll(/R"HTML\(([\s\S]*?)\)HTML"/g)].map(m => m[1]).join(site);
const bells = [...fs.readFileSync(path.join(proj, 'src/bells.h'), 'utf8').matchAll(/^\s*\{"([^"]+)",\s*[\d.]+f/gm)].map(m => ({ name: m[1], rate: 120 }));
const mainSrc = fs.readFileSync(path.join(proj, 'src/main.cpp'), 'utf8');
const presetBlock = mainSrc.split('static const Preset PRESETS[] = {')[1].split('};')[0];
const presets = [...presetBlock.matchAll(/^\s*\{"([^"]+)"/gm)].map(m => m[1]);
const fx = fs.readFileSync(path.join(proj, 'src/train_fx.h'), 'utf8');
const calls = [...fx.matchAll(/^\s*\{"([^"]+)",\s*\{/gm)].map(m => m[1]);

const base = { mode: 0, src: 'none', elapsed_ms: 0, ringing: false, fpm: 45, bri: 180, style: 1, pat: 0,
  col: '#FF0A00', bell: 1, btype: 0, vol: 60, brate: 150, tune: 100, bstop: 0, auto: 0, tclr: 5, amber: 3,
  led_ma: 24, plim: false, idle: 0, sync: 0, preset: 1, demo: 0, train: false, ap: 'Crossing-DE8C', apip: '192.168.4.1', staip: '' };
const scenes = [
  ['ui-1_idle_full', 2250, {}],
  ['ui-2_active_alternating', 520, { mode: 1, src: 'train', train: true, elapsed_ms: 200, ringing: true, led_ma: 192 }],
  ['ui-3_wigwag_sweep', 520, { mode: 1, src: 'button', pat: 4, preset: 0, elapsed_ms: 400, ringing: true, led_ma: 96 }],
  ['ui-4_uk_amber', 520, { mode: 1, src: 'button', pat: 5, preset: 9, col: '#FF0000', fpm: 50, style: 0, btype: 4, brate: 200, elapsed_ms: 1000, ringing: true, led_ma: 420 }],
  ['ui-5_presets_russia_idle_white', 720, { preset: 10, col: '#FF0000', fpm: 45, style: 1, idle: 1, btype: 5, brate: 840, led_ma: 60 }],
];
fs.mkdirSync(out, { recursive: true });
for (const [name, h, over] of scenes) {
  const st = { ...base, ...over };
  const mock = `<style>html,body{width:420px;overflow:hidden}</style><script>
performance.now=()=>0;
const __R={'/api/state':${JSON.stringify(st)},'/api/bells':${JSON.stringify(bells)},'/api/presets':${JSON.stringify(presets)},'/api/horncalls':${JSON.stringify(calls)}};
window.fetch=(u)=>Promise.resolve({json:()=>Promise.resolve(__R[u]||__R['/api/state'])});
</script>`;
  const file = path.join(out, name + '.html');
  fs.writeFileSync(file, html.replace('<head>', '<head>' + mock));
  const png = path.join(out, name + '.png');
  execFileSync(EDGE, ['--headless=new', '--disable-gpu', '--hide-scrollbars', `--window-size=420,${h}`,
    '--force-device-scale-factor=2', '--virtual-time-budget=2000', `--screenshot=${png}`, 'file:///' + file.replace(/\\/g, '/')]);
  console.log(png);
}
