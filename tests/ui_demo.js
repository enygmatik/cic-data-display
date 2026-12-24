// Operates docs/ui/ui-demo.html with a minimal page, and compares it with the app's source.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const root = path.join(__dirname, '..'), read = name => fs.readFileSync(path.join(root, name), 'utf8');
const html = read('docs/ui/ui-demo.html'), script = html.split('<script>')[1].split('</script>')[0];
const parts = {}, timers = new Map();
const document = {getElementById: id => parts[id] ??= {}};
const context = {document, location: {hash: ''}, setTimeout: f => {timers.set(1, f); return 1}, clearTimeout: id => timers.delete(id)};
context.window = context;
require('node:vm').runInNewContext(script + '\nthis.sensors = S; this.groups = GROUPS; this.dials = DIALS;', context);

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
const DASH = 'Dash: Engine, 1 of 3';

// Navigation
at('Main menu'); push(); at(DASH); left(1); at('Dash: Filter, 3 of 3'); right(1); at(DASH); down(1); up(2); at(DASH); back(); at('Main menu');
back(); at('BMW menu'); push(); at('Main menu');

// A warning over a screen, as a menu row, and once per crossing
push(); press('temp', '101'); at('Alert'); shows('Coolant'); shows('Now 101 °C. Your limit is 100 °C.'); key('ArrowDown'); push(); at(DASH);
press('temp', '101'); at(DASH); press('temp', '92'); press('temp', '101'); at('Alert'); press('temp', '92'); at(DASH);
back(); press('temp', '101'); at('Main menu'); shows('! Coolant 101 °C, limit 100 °C');
up(5); push(); at('Alert'); push(); at('Main menu'); press('temp', '92');
// Any sensor can warn, not only coolant
press('go', 'alerts'); up(40); down(1); push(); at('Alert setup'); push(); up(1); push(); up(5); push();
down(3); push(); down(1); push(); at('Main menu'); shows('! Exhaust 328 °C, limit 305 °C');
up(5); push(); at('Alert'); shows('Exhaust'); push(); at('Main menu');
// Alerts and Settings are BMW lists, and a warning is their first row
press('go', 'alerts'); shows('Coolant: 80 °C to 100 °C, alert'); up(40); shows('Boost: Off'); shows('Exhaust: Off');
down(40); shows('Since regen: Off'); hides('Boost: Off');
press('go', 'warninglist'); at('Alerts'); shows('! Coolant 101 °C, limit 100 °C'); up(40); push(); at('Alert'); push(); at('Main menu');
press('go', 'settings'); press('temp', '101'); at('Settings'); shows('! Coolant 101 °C, limit 100 °C'); shows('Service mode: Off'); back(); at('Main menu');

// Without engine data there are no values and no warnings, and Dash says why
press('go', 'dash'); press('temp', '101'); at('Alert'); press('link', '3'); at(DASH);
shows('No answer. Ignition on?'); shows('--'); hides('101');
assert(!parts.screen.innerHTML.includes('class="marker"')); press('link', '0'); at('Alert'); push(); shows('101'); assert(parts.screen.innerHTML.includes('class="marker"'));

// Reading stops a minute after the menu, and starts again with it
press('go', 'menu'); press('temp', '101'); press('do', 'minute');
status(/stopped, a minute/); hides('! Coolant 101 °C, limit 100 °C');
back(); push(); status(/running/); shows('! Coolant 101 °C, limit 100 °C');

// Service mode: stops the reader, asks first, survives a restart
press('go', 'settings'); shows('Service mode: Off');
push(); shows('Service mode: On. Stopping engine reading...'); settle(); shows('Service mode: On. Engine reading is stopped');
status(/stopped by service mode.*Service mode is on/); back(); at('Main menu');
press('do', 'restart'); at('BMW menu'); push(); status(/Service mode is on/); up(4);
push(); at('Service mode'); shows('Service mode is on. Turn it off?'); back(); at('Main menu'); status(/Service mode is on/);
push(); down(1); push(); at('Main menu'); status(/Service mode is on/);
push(); push(); at('Main menu'); status(/running, for up to a minute\.$/); push(); at(DASH); status(/^Engine reader: running\.$/);
press('do', 'restart'); push(); status(/running, for up to a minute\.$/);
// A choice that could not be saved is lost by the restart
press('do', 'disk'); up(4); down(3); push(); at('Settings'); push(); status(/could not be saved/);
press('do', 'restart'); push(); status(/running, for up to a minute\.$/);

// The sensors are fixed for the engine: nothing on a dashboard can be chosen
const cells = () => parts.screen.innerHTML.match(/aria-label="[^":]+: /g).map(t => t.slice(12, -2)).join(',');
const listed = () => [...parts.screen.innerHTML.matchAll(/>([^<>:!]+): [^<]*<\/text>/g)].map(m => m[1]).join(',');
press('go', 'dash'); at(DASH); assert.equal(cells(), 'Boost,Exhaust,Coolant,Intake,Lambda 1,Rail,Oil');
down(2); up(1); push(); at(DASH); assert.equal(cells(), 'Boost,Exhaust,Coolant,Intake,Lambda 1,Rail,Oil');
right(1); at('Dash: Air and fuel, 2 of 3'); assert.equal(cells(), 'Manifold,Target MAP,Target rail,Airflow,Injection');
right(1); at('Dash: Filter, 3 of 3'); assert.equal(cells(), 'DPF inlet,DPF delta,Soot,Ash,Regeneration,Since regen');
// Session peaks and Alerts have the same sensors
back(); down(1); push(); at('Session peaks: Engine, 1 of 3'); assert.equal(cells(), 'Boost,Exhaust,Coolant,Intake,Lambda 1,Rail,Oil');
down(1); up(2); at('Session peaks: Engine, 1 of 3'); right(1); at('Session peaks: Air and fuel, 2 of 3');
push(); at('Peaks options'); back(); left(2); at('Session peaks: Filter, 3 of 3'); back();
// A petrol engine with a turbocharger: two pages, and the page that the engine left is not kept
press('go', 'dash'); right(2); press('engine', 'turbo'); at('Dash: Engine, 1 of 2');
assert.equal(cells(), 'Boost,Exhaust,Coolant,Intake,Lambda 1,Ignition,Oil');
// A sensor that the engine lacks keeps its place on the Engine page, without a value, and has no row in Alerts
assert(parts.screen.innerHTML.includes('aria-label="Exhaust: --"'));
right(1); at('Dash: Air and fuel, 2 of 2'); assert.equal(cells(), 'Manifold,Airflow'); right(1); at('Dash: Engine, 1 of 2');
// Without one: ignition on the dial, from -20 to 60 degrees
press('engine', 'aspirated'); at('Dash: Engine, 1 of 2'); assert.equal(cells(), 'Ignition,Airflow,Coolant,Manifold,Lambda 1,Fuel supply,Oil');
shows('-20'); shows('60'); hides('1.5'); right(1); assert.equal(cells(), 'Lambda 2');
back(); down(1); push(); at('Session peaks: Engine, 1 of 2'); assert.equal(cells(), 'Ignition,Airflow,Coolant,Manifold,Lambda 1,Fuel supply,Oil');
press('go', 'alerts'); up(40); assert.equal(listed(), 'Ignition,Coolant,Manifold,Lambda 1,Oil,Lambda 2');
// A limit on a sensor that the next engine does not show is gone, and nothing warns for it
press('engine', 'diesel'); press('go', 'alerts'); up(40); down(1); push(); at('Alert setup'); push(); up(1); push(); up(5); push();
down(3); push(); down(1); push(); at('Main menu'); shows('! Exhaust 328 °C, limit 305 °C');
press('engine', 'turbo'); at('Main menu'); hides('! Exhaust 328 °C, limit 305 °C');
press('engine', 'diesel'); push(); at('Alerts'); up(40); shows('Exhaust: Off');
// A restart keeps nothing of the dashboards, because there is nothing to keep
press('engine', 'turbo'); press('do', 'disk'); press('go', 'dash'); down(1); push(); back(); status(/running, for up to a minute\.$/);
press('do', 'restart'); press('do', 'disk'); push(); push(); at('Dash: Engine, 1 of 2');
assert.equal(cells(), 'Boost,Exhaust,Coolant,Intake,Lambda 1,Ignition,Oil'); press('engine', 'diesel');

// Same sensors as the app
const pattern = /^S\((\w+), "([^"]*)", -?\d+, "([^"]*)", (\d), (-?\d+), (-?\d+),/gm;
const catalog = [...read('src/signals.def').matchAll(pattern)].map(m => [m[2], m[3], ...m.slice(4, 7).map(Number)]);
assert(catalog.length > 30);
assert.deepEqual(Array.from(context.sensors, s => [s.name, s.unit, s.decimals, s.min, s.max].join('|')), catalog.map(c => c.join('|')));

// Same groups as the app, and the same dials
const names = Object.fromEntries([...read('src/signals.def').matchAll(pattern)].map(m => [m[1], m[2]]));
const groups = {};
for (const [, engine, title, limit, sensors] of read('src/groups.def').matchAll(/^G\((\w+), "([^"]*)", (\d), ([^)]*)\)/gm))
  (groups[engine.toLowerCase()] ??= []).push([title, +limit, sensors.split(', ').map(symbol => names[symbol] ?? assert.fail(symbol))]);
assert.deepEqual(JSON.parse(JSON.stringify(context.groups)), groups);
assert.deepEqual(Object.keys(groups), ['diesel', 'turbo', 'aspirated']);
const scales = Object.fromEntries([...read('src/dials.def').matchAll(/^D\((\w+), (-?\d+), (-?\d+)\)/gm)].map(m => [names[m[1]], {min: +m[2], max: +m[3]}]));
assert.deepEqual(JSON.parse(JSON.stringify(context.dials)), scales);
assert.deepEqual(Object.keys(scales), ['Boost', 'Ignition']);
// The face comes from the two ends of a scale, by the rule of the app's dial.
const face = () => [...parts.screen.innerHTML.matchAll(/font-size="20" y="6\.7">([^<]*)</g)].map(m => m[1]).join(' ');
const ticks = () => parts.screen.innerHTML.split('d="M78 0H93"').length - 1;
const pointer = () => +parts.screen.innerHTML.match(/<g transform="rotate\(([-\d.]+)\)" class="marker">/)[1];
const reading = name => context.sensors.find(s => s.name === name).value;
press('go', 'dash'); assert.equal(face(), '0 1 2 3'); assert.equal(ticks(), 8);
assert(Math.abs(pointer() - (150 + 240 * reading('Boost') / 3.5)) < 1e-6 && reading('Boost') > 0);
press('engine', 'aspirated'); press('go', 'dash'); assert.equal(face(), '-20 0 20 40 60'); assert.equal(ticks(), 9);
assert(Math.abs(pointer() - (150 + 240 * (reading('Ignition') + 20) / 80)) < 1e-6);
press('engine', 'diesel');

// Same texts as the app. These few belong to states the demo does not have.
const absent = ['No supported sensors', 'More sensors', 'First sensors', 'Display failed. See the CFW log', 'This screen needs a newer CFW'];
const app = read('src/app.c'), label = app.match(/static void status\([\s\S]*?\n}/)[0] + app.match(/static void present\([\s\S]*?\n}/)[0];
const texts = [read('src/ui.c'), read('src/draw.c'), label].join('\n').replace(/^#.*$/gm, '').match(/"(?:[^"\\\n]|\\.)*"/g)
  .map(t => t.slice(1, -1)).filter(t => /^[A-Z][a-z]/.test(t));
assert(texts.length > 25);
for (const text of new Set(texts)) assert.notEqual(script.includes(text), absent.includes(text), `demo and app differ: "${text}"`);
console.log('UI demo behavior, sensors, groups and texts passed');
