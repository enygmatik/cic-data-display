const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const root = path.join(__dirname, '..'), read = name => fs.readFileSync(path.join(root, name), 'utf8');
const html = read('docs/ui/ui-demo.html'), script = html.split('<script>')[1].split('</script>')[0];
const parts = {}, timers = new Map();
let timer = 0;
const document = {getElementById: id => parts[id] ??= {}};
const context = {document, location: {hash: ''}, setTimeout: (f, ms) => {timers.set(++timer, [f, ms]); return timer}, clearTimeout: id => timers.delete(id)};
context.window = context;
const vm = require('node:vm');
vm.createContext(context);
/* A browser refuses a script that declares one of these names again. */
vm.runInContext("for (const name of ['top', 'window', 'document', 'location']) Object.defineProperty(globalThis, name, {value: globalThis[name], configurable: false})", context);
vm.runInContext(script + '\nthis.sensors = S; this.groups = GROUPS; this.shown = PAGES_SHOWN; this.texts = () => list().map(r => r.t);', context);

const key = (name, times = 1) => {while (times--) document.onkeydown({key: name, preventDefault() {}})};
const push = () => key('Enter'), back = () => key('Escape'), down = n => key('ArrowDown', n), up = n => key('ArrowUp', n);
const press = (name, value) => {
  const attribute = `data-${name}`;
  assert(html.includes(`${attribute}="${value}"`), `no button ${attribute}=${value}`);
  document.onclick({target: {closest: s => s === `[${attribute}]` ? {dataset: {[name]: value}} : null}});
};
/* Lets the waits of this length end: 1000 is the pause after rows moved, 1500 the reader closing. */
const wait = ms => {for (const [id, [f, length]] of timers) if (length === ms) {timers.delete(id); f()}};
const at = title => assert.equal(parts.heading.textContent, title);
const rows = () => Array.from(context.texts());
const shows = text => assert(rows().includes(text), `not in the list: ${text}\n${rows().join('\n')}`);
const hides = text => assert(!rows().includes(text), `still in the list: ${text}`);
const status = pattern => assert.match(parts.status.textContent, pattern);
/* Turns to the row with this text and pushes it. */
const choose = text => {shows(text); up(60); down(rows().indexOf(text)); push()};
const names = () => rows().filter(t => t.includes(': ') && !t.startsWith('!')).map(t => t.split(':')[0]).join(',');
const DASH = 'Monitoring: Engine', PEAKS = 'Session peaks', LIMITS = 'Limits: Coolant', OK = 'Engine data OK';
const HOT = '! Coolant 101 °C, limit 100 °C';

// The page with icons, a picture and two columns, on a CFW with our change.
const left = () => key('ArrowLeft'), right = () => key('ArrowRight'), drawn = name => parts.screen.innerHTML.includes(`assets/${name}.png`);
const cells = text => rows().filter(t => t.includes(text)).map(t => t.split('\t'));
at('Main menu'); push(); at('Monitoring: Engine'); assert.deepEqual(cells('Engine data'), [['Engine data', 'OK']]); assert.equal(rows().length, 8);
assert.deepEqual(cells('Boost'), [['Boost', '0.84 bar']]); hides('Next page: Air and fuel');
for (const name of ['engine-normal', 'icon-engine', 'icon-air', 'icon-filter']) assert(drawn(name) && fs.existsSync(path.join(root, `assets/${name}.png`)), name);
left(); down(1); push(); at('Monitoring: Air and fuel'); assert.deepEqual(cells('Manifold'), [['Manifold', '1840 hPa']]); shows('Engine data\tOK');
press('temp', '101'); shows('! Coolant HIGH\t101 °C'); assert(drawn('icon-engine-red') && drawn('engine-red') && drawn('icon-air') && !drawn('icon-air-red'));
right(); push(); shows('Engine data\tOK'); assert(drawn('engine-red')); press('temp', '92'); assert(drawn('engine-normal') && drawn('icon-engine'));
left(); down(5); push(); at('Monitoring: Filter'); assert.equal(rows().length, 7); press('link', '3'); shows('Ignition on?\tNo answer'); press('link', '0');
back(); at('Main menu'); push(); at('Monitoring: Engine'); left(); right(); down(1); push(); at('Monitoring: Engine');
press('go', 'peaks'); assert.equal(rows().length, 8); assert(drawn('gauge') && !drawn('icon-engine') && !drawn('engine-normal')); assert.deepEqual(cells('Exhaust'), [['Exhaust', '612 °C']]);
press('temp', '101'); shows('! Coolant HIGH\t101 °C'); shows('Coolant\t101 °C'); wait(1000); assert(drawn('gauge')); press('temp', '92'); wait(1000);
left(); choose('Reset peaks'); at('Session peaks'); shows('Exhaust\t328 °C');
press('go', 'alerts'); assert.equal(rows().length, 17);
press('go', 'dash'); press('engine', 'turbo'); assert(drawn('icon-air') && !drawn('icon-filter')); press('engine', 'diesel');
const columns = [...html.match(/const CELLS=(.*);/)[1].matchAll(/\['([^']*)','([^']*)'\]/g)].map(m => m[1] + '\\t' + m[2]);
const links = read('src/core/ui.c').match(/links\[\] = \{([\s\S]*?)\};/)[1];
assert.deepEqual([...links.matchAll(/"([^"]*)"/g)].map(m => m[1]), columns);

// Everything below is the app on a released CFW, where every screen is a list.
press('cfw', 'released'); press('go', 'menu');
at('Main menu'); assert.deepEqual(rows(), ['Monitoring', 'Session peaks', 'Alerts', 'Settings']);
push(); at(DASH); shows(OK); assert.equal(rows().length, 8); down(1); push(); at(DASH); up(2); push(); at(DASH); back(); at('Main menu');
back(); at('BMW menu'); push(); at('Main menu');
assert(parts.screen.innerHTML.includes('>Monitoring</text>'));

// A warning takes the first row of Monitoring. Push confirms it and nothing moves, so there is no pause.
push(); press('temp', '101'); at(DASH); shows(HOT); shows('Coolant: 101 °C HIGH'); hides(OK); assert.equal(rows().length, 8);
down(1); push(); shows(HOT); up(1); push(); at(DASH); shows(OK); shows('Coolant: 101 °C HIGH');
press('temp', '101'); shows(OK); press('temp', '92'); shows('Coolant: 92 °C'); press('temp', '101'); shows(HOT);
press('temp', '72'); shows(OK); shows('Coolant: 72 °C LOW'); press('temp', '92'); back();

// On every other list it adds a row. A push counts again after a second, and then confirms it.
for (const [go, title] of [['menu', 'Main menu'], ['peaks', PEAKS], ['alerts', 'Alerts'], ['sensor', LIMITS], ['values', 'Values: Coolant maximum'], ['settings', 'Settings']]) {
  press('go', go); at(title); const before = rows();
  press('temp', '101'); at(title); assert.equal(rows()[0], HOT); assert.equal(rows().length, before.length + 1);
  up(60); push(); assert.equal(rows()[0], HOT); assert.match(parts.note.textContent, /did not count/);
  wait(1000); push(); at(title); hides(HOT); assert.equal(rows().length, before.length);
  press('temp', '92'); press('temp', '101'); press('temp', '92'); hides(HOT); push(); at(title); assert.match(parts.note.textContent, /did not count/);
  wait(1000);
}
press('go', 'warninglist'); at('Alerts'); shows(HOT); up(1); push(); hides(HOT); at('Alerts'); push(); at(LIMITS);

// Peaks have a row to reset them.
press('go', 'peaks'); shows('Coolant: 97 °C'); shows('Exhaust: 612 °C'); press('temp', '101'); wait(1000); shows('Coolant: 101 °C'); press('temp', '92'); wait(1000);
shows('Coolant: 101 °C'); choose('Reset peaks'); at(PEAKS); shows('Coolant: 92 °C'); shows('Exhaust: 328 °C'); assert.equal(rows().at(-1), 'Reset peaks');

// Two levels of lists set a limit, and a choice counts at once.
press('go', 'alerts'); assert.equal(names(), 'Coolant,Oil,Intake,Exhaust,Boost,Rail'); choose('Coolant: 80 °C to 100 °C'); at(LIMITS);
assert.deepEqual(rows(), ['Maximum: 100 °C', 'Minimum: 80 °C', 'Back to Alerts']);
choose('Maximum: 100 °C'); at('Values: Coolant maximum'); shows('100 °C'); choose('110 °C'); at(LIMITS); shows('Maximum: 110 °C');
choose('Maximum: 110 °C'); while (rows().includes('Lower values')) choose('Lower values');
assert.deepEqual(rows().slice(0, 2), ['Off', '81 °C']);
while (rows().includes('Higher values')) choose('Higher values');
assert.equal(rows().at(-2), '150 °C'); choose('Back to Alerts'); at('Alerts'); shows('Coolant: 80 °C to 110 °C');
choose('Coolant: 80 °C to 110 °C'); choose('Minimum: 80 °C'); while (rows().includes('Higher values')) choose('Higher values');
assert.equal(rows().at(-2), '109 °C'); choose('Off'); shows('Minimum: Off');
choose('Maximum: 110 °C'); choose('Off'); assert.deepEqual(rows(), ['Maximum: Off', 'Minimum: Off', 'Back to Alerts']);

// The values are those of the app. out/screens prints its lists with the same test values.
const app_lists = require('node:child_process').execFileSync(path.join(root, 'out/screens'), {encoding: 'utf8'});
const app_list = heading => app_lists.split(heading + ':\n')[1].split(/\n(?! )/)[0].split('\n').map(t => t.trim());
assert.deepEqual(rows(), app_list('Coolant, no limits'));
choose('Maximum: Off'); assert.deepEqual(rows(), app_list('Coolant maximum, around the reading'));
choose('100 °C'); assert.deepEqual(rows(), app_list('Coolant, maximum chosen'));
choose('Minimum: Off'); choose('80 °C'); assert.deepEqual(rows(), app_list('Coolant, all set'));
choose('Back to Alerts'); assert.deepEqual(rows(), app_list('Alerts, limits set')); back(); at('Main menu');

press('go', 'settings'); press('temp', '101'); at('Settings'); shows(HOT); shows('Service mode: Off'); back(); at('Main menu');
press('go', 'dash'); press('temp', '101'); press('link', '3'); at(DASH);
shows('No answer. Ignition on?'); shows('Coolant: --'); hides(HOT);
press('link', '0'); shows(HOT); push(); shows(OK);

press('go', 'menu'); press('temp', '101'); press('do', 'minute');
status(/stopped, a minute/); hides(HOT);
back(); push(); status(/running/); shows(HOT);

press('go', 'settings'); shows('Service mode: Off');
push(); shows('Service mode: On. Stopping engine reading...'); wait(1500); shows('Service mode: On. Engine reading is stopped');
status(/stopped by service mode.*Service mode is on/); back(); at('Main menu');
press('do', 'restart'); at('BMW menu'); push(); status(/Service mode is on/); up(4);
push(); at('Service mode'); shows('Service mode is on. Turn it off?'); back(); at('Main menu'); status(/Service mode is on/);
push(); down(1); push(); at('Main menu'); status(/Service mode is on/);
push(); push(); at('Main menu'); status(/running, for up to a minute\.$/); up(4); push(); at(DASH); status(/^Engine reader: running\.$/);
press('do', 'restart'); push(); status(/running, for up to a minute\.$/);
press('do', 'disk'); choose('Settings'); at('Settings'); push(); status(/could not be saved/);
press('do', 'restart'); push(); status(/running, for up to a minute\.$/); press('do', 'disk');

// Each engine has its own sensors.
const open = (go, list) => {press('go', go); assert.equal(names(), list)};
open('dash', 'Coolant,Oil,Intake,Exhaust,Boost,Lambda 1,Rail'); open('peaks', 'Coolant,Oil,Intake,Exhaust,Boost,Lambda 1,Rail');
press('go', 'dash'); press('engine', 'turbo'); at(DASH); shows('Exhaust: --'); open('dash', 'Coolant,Oil,Intake,Exhaust,Boost,Lambda 1,Ignition');
press('engine', 'aspirated'); open('dash', 'Coolant,Oil,Ignition,Airflow,Manifold,Lambda 1,Fuel supply');
open('peaks', 'Coolant,Oil,Ignition,Airflow,Manifold,Lambda 1,Fuel supply'); open('alerts', 'Coolant,Oil,Ignition,Manifold,Lambda 1');

// Limits stay after a restart, unless they could not be saved or a different engine dropped them.
const WARNING = '! Exhaust 328 °C, limit 305 °C';
const exhaust = () => {
  press('engine', 'diesel'); press('go', 'alerts'); choose('Exhaust: Off'); choose('Maximum: Off');
  choose('305 °C'); shows(WARNING); shows('Maximum: 305 °C');
};
exhaust(); press('engine', 'turbo'); at('Alerts'); hides(WARNING); assert(!names().includes('Exhaust'));
press('engine', 'diesel'); shows('Exhaust: Off'); wait(1000);
exhaust(); press('do', 'restart'); at('BMW menu'); push(); at('Main menu'); shows(WARNING); up(5); push(); at('Main menu'); hides(WARNING);
press('do', 'disk'); choose('Alerts'); choose('Exhaust: max 305 °C'); choose('Maximum: 305 °C'); choose('Off'); status(/Alerts could not be saved/);
press('do', 'restart'); push(); at('Main menu'); shows(WARNING); assert.doesNotMatch(parts.status.textContent, /could not be saved/);
press('do', 'disk'); press('engine', 'turbo'); press('do', 'restart'); press('engine', 'diesel'); push(); at('Main menu'); hides(WARNING);
choose('Alerts'); shows('Exhaust: Off'); shows('Coolant: 80 °C to 100 °C');

const pattern = /^S\((\w+), "([^"]*)", -?\d+, "([^"]*)", (\d), (-?\d+), (-?\d+),/gm;
const catalog = [...read('src/core/signals.def').matchAll(pattern)].map(m => [m[2], m[3], ...m.slice(4, 7).map(Number)]);
assert(catalog.length > 20);
assert.deepEqual(Array.from(context.sensors, s => [s.name, s.unit, s.decimals, s.min, s.max].join('|')), catalog.map(c => c.join('|')));

const symbols = Object.fromEntries([...read('src/core/signals.def').matchAll(pattern)].map(m => [m[1], m[2]]));
const groups = {};
for (const [, engine, title, limit, sensors] of read('src/core/groups.def').matchAll(/^G\((\w+), "([^"]*)", (\d), ([^)]*)\)/gm))
  (groups[engine.toLowerCase()] ??= []).push([title, +limit, sensors.split(', ').map(symbol => symbols[symbol] ?? assert.fail(symbol))]);
assert.deepEqual(JSON.parse(JSON.stringify(context.groups)), groups);
assert.deepEqual(Object.keys(groups), ['diesel', 'turbo', 'aspirated']);
assert.equal(context.shown, +read('src/core/ui.h').match(/#define PAGES_SHOWN (\d+)/)[1]);

const absent = ['No supported sensors', 'More sensors', 'First sensors', 'This screen needs a newer CFW'];
const app = read('src/adapters/cfw/module.c'), label = app.match(/static void status\([\s\S]*?\n}/)[0] + app.match(/static void present\([\s\S]*?\n}/)[0];
const texts = [read('src/core/ui.c').replace(links, ''), label].join('\n').replace(/^#.*$/gm, '').match(/"(?:[^"\\\n]|\\.)*"/g)
  .map(t => t.slice(1, -1)).filter(t => /^[A-Z][a-z]/.test(t));
assert(texts.length > 25);
for (const text of new Set(texts)) assert.notEqual(script.includes(text), absent.includes(text), `demo and app differ: "${text}"`);
console.log('UI demo behavior, sensors, groups and texts passed');
