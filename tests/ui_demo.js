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
const names = () => rows().filter(t => t.includes(': ')).map(t => t.split(':')[0]).join(',');
const DASH = 'Live Data: Engine', PEAKS = 'Session peaks', VALUES = 'Values: Coolant maximum', OK = 'Engine data OK';
const HOT = 'Coolant 101 °C, limit 100 °C';
/* BMW's line, which only its main menu has. */
const warns = text => {const drawn = parts.screen.innerHTML; assert.equal(drawn.includes(`>${text}</text>`), true, text)};
const quiet = () => assert.doesNotMatch(parts.screen.innerHTML, /, limit /);

// The page with icons, a picture and two columns, on a CFW with our change.
const left = () => key('ArrowLeft'), right = () => key('ArrowRight'), drawn = name => parts.screen.innerHTML.includes(`assets/${name}.png`);
const cells = text => rows().filter(t => t.includes(text)).map(t => t.split('\t'));
at('Main menu'); push(); at('Live Data: Engine'); assert.deepEqual(cells('Engine data'), [['Engine data', 'OK']]); assert.equal(rows().length, 8);
assert.deepEqual(cells('Boost'), [['Boost', '0.84 bar']]); hides('Next page: Air and fuel');
for (const name of ['engine-normal', 'icon-engine', 'icon-air', 'icon-filter']) assert(drawn(name) && fs.existsSync(path.join(root, `assets/${name}.png`)), name);
left(); down(1); push(); at('Live Data: Air and fuel'); assert.deepEqual(cells('Manifold'), [['Manifold', '1840 hPa']]); shows('Engine data\tOK');
press('temp', '101'); shows('Engine data\tOK'); quiet(); assert(drawn('icon-engine-red') && drawn('engine-red') && drawn('icon-air') && !drawn('icon-air-red'));
left(); up(5); push(); at('Live Data: Engine'); shows('!- Coolant (HIGH)\t101 °C'); press('temp', '92'); assert(drawn('engine-normal') && drawn('icon-engine'));
left(); down(5); push(); at('Live Data: Filter'); assert.equal(rows().length, 7); press('link', '3'); shows('Ignition on?\tNo answer'); press('link', '0');
back(); at('Main menu'); push(); at('Live Data: Engine'); left(); right(); down(1); push(); at('Live Data: Engine');
press('go', 'peaks'); assert.equal(rows().length, 8); assert(drawn('gauge') && !drawn('icon-engine') && !drawn('engine-normal')); assert.deepEqual(cells('Exhaust'), [['Exhaust', '612 °C']]);
press('temp', '101'); shows('Coolant\t101 °C'); assert.equal(rows().length, 8); assert(drawn('gauge')); press('temp', '92');
left(); choose('Reset peaks'); at('Session peaks'); shows('Exhaust\t328 °C');
press('go', 'alerts'); assert.equal(rows().length, 17);
press('go', 'dash'); press('engine', 'turbo'); assert(drawn('icon-air') && !drawn('icon-filter')); press('engine', 'diesel');
const columns = [...html.match(/const CELLS=(.*);/)[1].matchAll(/\['([^']*)','([^']*)'\]/g)].map(m => m[1] + '\\t' + m[2]);
const links = read('src/core/ui.c').match(/links\[\] = \{([\s\S]*?)\};/)[1];
assert.deepEqual([...links.matchAll(/"([^"]*)"/g)].map(m => m[1]), columns);

// Everything below is the app on a released CFW, where every screen is a list.
press('cfw', 'released'); press('go', 'menu');
at('Main menu'); assert.deepEqual(rows(), ['Live Data', 'Session peaks', 'Alerts', 'Settings']);
push(); at(DASH); shows(OK); assert.equal(rows().length, 8); down(1); push(); at(DASH); up(2); push(); at(DASH); back(); at('Main menu');
back(); at('BMW menu'); back(); at('BMW main menu'); down(1); push(); at('BMW menu'); down(1); push(); at('Main menu');
assert(parts.screen.innerHTML.includes('>Live Data</text>'));

for (const [go, title] of [['menu', 'Main menu'], ['peaks', PEAKS], ['alerts', 'Alerts'], ['values', VALUES], ['settings', 'Settings'], ['dash', DASH]]) {
  press('go', go); at(title); const before = rows().length;
  press('temp', '101'); at(title); assert.equal(rows().length, before); quiet();
}
shows(OK); shows('!- Coolant (HIGH): 101 °C'); push(); shows('!- Coolant (HIGH): 101 °C');
back(); quiet(); back(); quiet(); back(); at('BMW main menu'); warns(HOT);
push(); at('BMW navigation'); quiet(); back(); warns(HOT);
press('temp', '92'); quiet(); press('temp', '101'); warns(HOT);
press('go', 'warning'); at('BMW main menu'); warns(HOT); press('go', 'hot'); at(DASH); shows('!- Coolant (HIGH): 101 °C');

// Peaks have a row to reset them.
press('go', 'peaks'); shows('Coolant: 97 °C'); shows('Exhaust: 612 °C'); press('temp', '101'); shows('Coolant: 101 °C'); press('temp', '92');
shows('Coolant: 101 °C'); choose('Reset peaks'); at(PEAKS); shows('Coolant: 92 °C'); shows('Exhaust: 328 °C'); assert.equal(rows().at(-1), 'Reset peaks');

press('go', 'alerts'); assert.equal(names(), 'Coolant,Oil,Intake,Exhaust,Boost,Rail'); choose('Coolant: max 100 °C'); at(VALUES);
shows('100 °C'); choose('110 °C'); at('Alerts'); shows('Coolant: max 110 °C'); choose('Coolant: max 110 °C');
while (rows().includes('Lower values')) choose('Lower values');
assert.deepEqual(rows().slice(0, 2), ['Off', '-50 °C']);
while (rows().includes('Higher values')) choose('Higher values');
assert.equal(rows().at(-2), '150 °C'); choose('Back to Alerts'); at('Alerts'); choose('Coolant: max 110 °C'); choose('Off'); at('Alerts');

// The values are those of the app. out/screens prints its lists with the same test values.
const app_lists = require('node:child_process').execFileSync(path.join(root, 'out/screens'), {encoding: 'utf8'});
const app_list = heading => app_lists.split(heading + ':\n')[1].split(/\n(?! )/)[0].split('\n').map(t => t.trim());
assert.deepEqual(rows(), app_list('Alerts, no limits'));
choose('Coolant: Off'); assert.deepEqual(rows(), app_list('Coolant maximum, around the reading'));
choose('100 °C'); assert.deepEqual(rows(), app_list('Alerts, a maximum set'));
press('temp', '101'); back(); back(); back(); warns(app_list("BMW's line, above the maximum")[0]);

const minute = () => press('do', 'minute'), ignition = () => press('do', 'ignition');
minute(); minute(); status(/running, because an alert is set/); warns(HOT); press('do', 'restart'); at('BMW main menu'); warns(HOT);
ignition(); quiet(); status(/running/); minute(); status(/looks once a minute/); minute(); status(/looks once a minute/);
ignition(); quiet(); minute(); status(/running, because/); warns(HOT);
press('go', 'dash'); ignition(); shows('No answer. Ignition on?'); shows('Coolant: --'); minute(); shows('No answer. Ignition on?'); status(/looks/);
ignition(); push(); status(/running/); shows(OK);
press('go', 'alerts'); choose('Coolant: max 100 °C'); choose('Off'); minute(); status(/running/);
back(); status(/for up to a minute/); minute(); status(/stopped\./); minute(); status(/stopped\./); push(); shows(OK);
ignition(); minute(); shows('Stopped. Reopen app'); ignition(); minute(); shows('Stopped. Reopen app'); push(); shows(OK);
press('do', 'restart'); status(/stopped\./); minute(); status(/stopped\./);

press('go', 'warning'); warns(HOT); press('go', 'settings'); press('temp', '101'); push(); wait(1500); back(); back(); back(); at('BMW main menu'); quiet();

press('go', 'settings'); shows('Service mode: Off');
push(); shows('Service mode: On. Stopping engine reading...'); wait(1500); shows('Service mode: On. Engine reading is stopped');
status(/stopped by service mode.*Service mode is on/); back(); at('Main menu');
const reopen = () => {at('BMW main menu'); down(1); push(); down(1); push(); at('Main menu')};
press('do', 'restart'); minute(); status(/stopped by service mode/); reopen(); status(/Service mode is on/); up(4);
push(); at('Service mode'); shows('Service mode is on. Turn it off?'); back(); at('Main menu'); status(/Service mode is on/);
push(); down(1); push(); at('Main menu'); status(/Service mode is on/);
push(); push(); at('Main menu'); status(/running, because an alert is set\.$/); up(4); push(); at(DASH);
press('do', 'restart'); reopen();
press('do', 'disk'); choose('Settings'); at('Settings'); push(); status(/could not be saved/);
press('do', 'restart'); status(/running, because an alert is set\.$/); press('do', 'disk');

// Each engine has its own sensors.
const open = (go, list) => {press('go', go); assert.equal(names(), list)};
open('dash', 'Coolant,Oil,Intake,Exhaust,Boost,Lambda 1,Rail'); open('peaks', 'Coolant,Oil,Intake,Exhaust,Boost,Lambda 1,Rail');
press('go', 'dash'); press('engine', 'turbo'); at(DASH); shows('Exhaust: --'); open('dash', 'Coolant,Oil,Intake,Exhaust,Boost,Lambda 1,Ignition');
press('engine', 'aspirated'); open('dash', 'Coolant,Oil,Ignition,Airflow,Manifold,Lambda 1,Fuel supply');
open('peaks', 'Coolant,Oil,Ignition,Airflow,Manifold,Lambda 1,Fuel supply'); open('alerts', 'Coolant,Oil,Ignition,Manifold,Lambda 1');

const WARNING = 'Exhaust 328 °C, limit 305 °C';
const main = () => {while (parts.heading.textContent !== 'BMW main menu') back()};
const exhaust = () => {
  press('engine', 'diesel'); press('go', 'alerts'); choose('Exhaust: Off');
  choose('305 °C'); shows('Exhaust: max 305 °C'); main(); warns(WARNING);
};
exhaust(); press('engine', 'turbo'); quiet();
press('engine', 'diesel'); quiet(); reopen(); choose('Alerts'); shows('Exhaust: Off');
press('engine', 'aspirated'); at('Alerts'); assert(!names().includes('Exhaust')); up(60); push(); at('Alerts'); assert.match(parts.note.textContent, /did not count/);
wait(1000); push(); at(VALUES); press('engine', 'diesel'); wait(1000);
exhaust(); press('do', 'restart'); warns(WARNING);
press('temp', '101'); warns(WARNING); press('temp', '92'); reopen();
press('do', 'disk'); choose('Alerts'); choose('Exhaust: max 305 °C'); choose('Off'); status(/Alerts could not be saved/); main(); quiet();
press('do', 'restart'); warns(WARNING); assert.doesNotMatch(parts.status.textContent, /could not be saved/);
press('do', 'disk'); press('engine', 'turbo'); press('do', 'restart'); press('engine', 'diesel'); quiet(); reopen();
choose('Alerts'); shows('Exhaust: Off'); shows('Coolant: max 100 °C');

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
assert(texts.length > 20);
for (const text of new Set(texts)) assert.notEqual(script.includes(text), absent.includes(text), `demo and app differ: "${text}"`);
console.log('UI demo behavior, sensors, groups and texts passed');
