const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const root = path.join(__dirname, '..'), read = name => fs.readFileSync(path.join(root, name), 'utf8');
const html = read('docs/ui/ui-demo.html'), script = html.split('<script>')[1].split('</script>')[0];
const parts = {}, timers = new Map();
const document = {getElementById: id => parts[id] ??= {}};
const context = {document, location: {hash: ''}, setTimeout: f => {timers.set(1, f); return 1}, clearTimeout: id => timers.delete(id)};
context.window = context;
require('node:vm').runInNewContext(script + '\nthis.sensors = S; this.groups = GROUPS; this.pages = PAGES_SHOWN;', context);

const key = (name, times = 1) => {while (times--) document.onkeydown({key: name, preventDefault() {}})};
const push = () => key('Enter'), back = () => key('Escape'), down = n => key('ArrowDown', n), up = n => key('ArrowUp', n);
const left = n => key('ArrowLeft', n), right = n => key('ArrowRight', n);
const press = (name, value) => {
  const attribute = `data-${name}`;
  assert(html.includes(`${attribute}="${value}"`), `no button ${attribute}=${value}`);
  document.onclick({target: {closest: s => s === `[${attribute}]` ? {dataset: {[name]: value}} : null}});
};
const settle = () => {for (const f of timers.values()) f(); timers.clear()};
const at = title => assert.equal(parts.heading.textContent, title);
const shows = text => assert(parts.screen.innerHTML.includes(`>${text}</text>`), `not on screen: ${text}`);
const hides = text => assert(!parts.screen.innerHTML.includes(`>${text}</text>`), `still on screen: ${text}`);
const status = pattern => assert.match(parts.status.textContent, pattern);
const DASH = 'Dashboards: Engine', PEAKS = 'Session peaks: Engine, 1 of 1', OK = 'Engine data OK';
const count = () => parts.screen.innerHTML.split('data-row=').length - 1;

at('Main menu'); push(); at(DASH); shows(OK); assert.equal(count(), 8); left(1); right(1); at(DASH); down(1); push(); at(DASH); up(2); push(); at(DASH); back(); at('Main menu');
back(); at('BMW menu'); push(); at('Main menu');

// A warning takes the first row of Dashboards. Push confirms it and nothing moves.
push(); press('temp', '101'); at(DASH); shows('! Coolant 101 °C, limit 100 °C'); shows('Coolant: 101 °C HIGH'); hides(OK); assert.equal(count(), 8);
down(1); push(); shows('! Coolant 101 °C, limit 100 °C'); up(1); push(); at(DASH); shows(OK); shows('Coolant: 101 °C HIGH');
press('temp', '101'); shows(OK); press('temp', '92'); shows('Coolant: 92 °C'); press('temp', '101'); shows('! Coolant 101 °C, limit 100 °C');
press('temp', '72'); shows(OK); shows('Coolant: 72 °C LOW'); press('temp', '92');
back(); down(1); push(); at(PEAKS); press('temp', '101'); at('Alert'); shows('Now 101 °C. Your limit is 100 °C.'); push(); at(PEAKS); press('temp', '92');
back(); press('temp', '101'); at('Main menu'); shows('! Coolant 101 °C, limit 100 °C');
up(5); push(); at('Alert'); push(); at('Main menu'); press('temp', '92');
press('go', 'alerts'); up(40); down(1); push(); at('Alert setup'); push(); up(1); push(); up(5); push();
down(3); push(); down(1); push(); at('Main menu'); shows('! Exhaust 328 °C, limit 305 °C');
up(5); push(); at('Alert'); shows('Exhaust'); push(); at('Main menu');
press('go', 'alerts'); shows('Coolant: 80 °C to 100 °C, alert'); up(40); shows('Boost: Off'); shows('Exhaust: Off');
assert.equal(count(), 6); shows('Oil: Off'); hides('Soot: Off');
press('go', 'warninglist'); at('Alerts'); shows('! Coolant 101 °C, limit 100 °C'); up(40); push(); at('Alert'); push(); at('Main menu');
press('go', 'settings'); press('temp', '101'); at('Settings'); shows('! Coolant 101 °C, limit 100 °C'); shows('Service mode: Off'); back(); at('Main menu');

press('go', 'dash'); press('temp', '101'); press('link', '3'); at(DASH);
shows('No answer. Ignition on?'); shows('Coolant: --'); hides('! Coolant 101 °C, limit 100 °C');
press('link', '0'); shows('! Coolant 101 °C, limit 100 °C'); push(); shows(OK);

press('go', 'menu'); press('temp', '101'); press('do', 'minute');
status(/stopped, a minute/); hides('! Coolant 101 °C, limit 100 °C');
back(); push(); status(/running/); shows('! Coolant 101 °C, limit 100 °C');

press('go', 'settings'); shows('Service mode: Off');
push(); shows('Service mode: On. Stopping engine reading...'); settle(); shows('Service mode: On. Engine reading is stopped');
status(/stopped by service mode.*Service mode is on/); back(); at('Main menu');
press('do', 'restart'); at('BMW menu'); push(); status(/Service mode is on/); up(4);
push(); at('Service mode'); shows('Service mode is on. Turn it off?'); back(); at('Main menu'); status(/Service mode is on/);
push(); down(1); push(); at('Main menu'); status(/Service mode is on/);
push(); push(); at('Main menu'); status(/running, for up to a minute\.$/); push(); at(DASH); status(/^Engine reader: running\.$/);
press('do', 'restart'); push(); status(/running, for up to a minute\.$/);
press('do', 'disk'); up(4); down(3); push(); at('Settings'); push(); status(/could not be saved/);
press('do', 'restart'); push(); status(/running, for up to a minute\.$/);

const cells = () => parts.screen.innerHTML.match(/aria-label="[^":]+: /g).map(t => t.slice(12, -2)).join(',');
const listed = () => [...parts.screen.innerHTML.matchAll(/>([^<>:!]+): [^<]*<\/text>/g)].map(m => m[1]).join(',');
press('go', 'dash'); at(DASH); assert.equal(listed(), 'Boost,Exhaust,Coolant,Intake,Lambda 1,Rail,Oil');
back(); down(1); push(); at(PEAKS); assert.equal(cells(), 'Boost,Exhaust,Coolant,Intake,Lambda 1,Rail,Oil');
down(1); up(2); right(1); at(PEAKS); push(); at('Peaks options'); back(); at(PEAKS); back();
press('go', 'dash'); press('engine', 'turbo'); at(DASH); shows('Exhaust: --');
assert.equal(listed(), 'Boost,Exhaust,Coolant,Intake,Lambda 1,Ignition,Oil');
press('engine', 'aspirated'); at(DASH); assert.equal(listed(), 'Ignition,Airflow,Coolant,Manifold,Lambda 1,Fuel supply,Oil');
back(); down(1); push(); at(PEAKS); assert.equal(cells(), 'Ignition,Airflow,Coolant,Manifold,Lambda 1,Fuel supply,Oil');
press('go', 'alerts'); up(40); assert.equal(listed(), 'Ignition,Coolant,Manifold,Lambda 1,Oil');
press('engine', 'diesel'); press('go', 'alerts'); up(40); down(1); push(); at('Alert setup'); push(); up(1); push(); up(5); push();
down(3); push(); down(1); push(); at('Main menu'); shows('! Exhaust 328 °C, limit 305 °C');
press('engine', 'turbo'); at('Main menu'); hides('! Exhaust 328 °C, limit 305 °C');
press('engine', 'diesel'); push(); at('Alerts'); up(40); shows('Exhaust: Off');
press('engine', 'turbo'); press('do', 'disk'); press('go', 'dash'); down(1); push(); back(); status(/running, for up to a minute\.$/);
press('do', 'restart'); press('do', 'disk'); push(); push(); at(DASH);
assert.equal(listed(), 'Boost,Exhaust,Coolant,Intake,Lambda 1,Ignition,Oil'); press('engine', 'diesel');

// Limits stay after a restart, unless they could not be saved or a different engine dropped them.
const WARNING = '! Exhaust 328 °C, limit 305 °C';
press('go', 'alerts'); up(40); down(1); push(); at('Alert setup'); push(); up(1); push(); up(5); push();
down(3); push(); down(1); push(); at('Main menu'); shows(WARNING);
press('do', 'restart'); at('BMW menu'); push(); at('Main menu'); shows(WARNING);
up(5); push(); at('Alert'); push(); at('Main menu'); hides(WARNING);
press('do', 'disk'); up(5); down(2); push(); at('Alerts'); up(40); down(1); push(); at('Alert setup');
down(1); push(); down(2); push(); at('Main menu'); status(/Alerts could not be saved/);
up(5); down(2); push(); at('Alerts'); up(40); shows('Exhaust: Off');
press('do', 'restart'); push(); at('Main menu'); shows(WARNING); assert.doesNotMatch(parts.status.textContent, /could not be saved/);
press('do', 'disk'); press('engine', 'turbo'); press('do', 'restart'); press('engine', 'diesel'); push(); at('Main menu'); hides(WARNING);
up(5); down(2); push(); at('Alerts'); up(40); shows('Exhaust: Off'); shows('Coolant: 80 °C to 100 °C, alert');

const pattern = /^S\((\w+), "([^"]*)", -?\d+, "([^"]*)", (\d), (-?\d+), (-?\d+),/gm;
const catalog = [...read('src/core/signals.def').matchAll(pattern)].map(m => [m[2], m[3], ...m.slice(4, 7).map(Number)]);
assert(catalog.length > 20);
assert.deepEqual(Array.from(context.sensors, s => [s.name, s.unit, s.decimals, s.min, s.max].join('|')), catalog.map(c => c.join('|')));

const names = Object.fromEntries([...read('src/core/signals.def').matchAll(pattern)].map(m => [m[1], m[2]]));
const groups = {};
for (const [, engine, title, limit, sensors] of read('src/core/groups.def').matchAll(/^G\((\w+), "([^"]*)", (\d), ([^)]*)\)/gm))
  (groups[engine.toLowerCase()] ??= []).push([title, +limit, sensors.split(', ').map(symbol => names[symbol] ?? assert.fail(symbol))]);
assert.deepEqual(JSON.parse(JSON.stringify(context.groups)), groups);
assert.deepEqual(Object.keys(groups), ['diesel', 'turbo', 'aspirated']);
assert.equal(context.pages, +read('src/core/ui.h').match(/#define PAGES_SHOWN (\d+)/)[1]);

const absent = ['No supported sensors', 'More sensors', 'First sensors', 'Display failed. See the CFW log', 'This screen needs a newer CFW'];
const app = read('src/adapters/cfw/module.c'), label = app.match(/static void status\([\s\S]*?\n}/)[0] + app.match(/static void present\([\s\S]*?\n}/)[0];
const texts = [read('src/core/ui.c'), read('src/drawing/draw.c'), label].join('\n').replace(/^#.*$/gm, '').match(/"(?:[^"\\\n]|\\.)*"/g)
  .map(t => t.slice(1, -1)).filter(t => /^[A-Z][a-z]/.test(t));
assert(texts.length > 25);
for (const text of new Set(texts)) assert.notEqual(script.includes(text), absent.includes(text), `demo and app differ: "${text}"`);
console.log('UI demo behavior, sensors, groups and texts passed');
