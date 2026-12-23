// Operates docs/ui/ui-demo.html with a minimal page, and compares it with the app's source.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const root = path.join(__dirname, '..'), read = name => fs.readFileSync(path.join(root, name), 'utf8');
const html = read('docs/ui/ui-demo.html'), script = html.split('<script>')[1].split('</script>')[0];
const parts = {}, timers = new Map();
const document = {getElementById: id => parts[id] ??= {}};
const context = {document, location: {hash: ''}, setTimeout: f => {timers.set(1, f); return 1}, clearTimeout: id => timers.delete(id)};
context.window = context;
require('node:vm').runInNewContext(script + '\nthis.sensors = S;', context);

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
at('Main menu'); push(); at(DASH); left(1); at('Dash: Diagnostics, 3 of 3'); right(1); at(DASH); down(1); up(2); at(DASH); back(); at('Main menu');
back(); at('BMW menu'); push(); at('Main menu');

// A warning over a screen, as a menu row, and once per crossing
push(); press('temp', '101'); at('Alert'); shows('Coolant'); shows('Now 101 °C. Your limit is 100 °C.'); key('ArrowDown'); push(); at(DASH);
press('temp', '101'); at(DASH); press('temp', '92'); press('temp', '101'); at('Alert'); press('temp', '92'); at(DASH);
back(); press('temp', '101'); at('Main menu'); shows('! Coolant 101 °C, limit 100 °C');
up(5); push(); at('Alert'); push(); at('Main menu'); press('temp', '92');
// Any sensor can warn, not only coolant
press('go', 'alerts'); up(40); push(); at('Alert setup'); push(); up(1); push(); up(5); push();
down(3); push(); down(1); push(); at('Main menu'); shows('! Exhaust 328 °C, limit 305 °C');
up(5); push(); at('Alert'); shows('Exhaust'); push(); at('Main menu');
// Alerts and Settings are BMW lists: a longer list continues behind its last row, and a warning is their first row
press('go', 'alerts'); shows('Coolant: 80 °C to 100 °C, alert'); up(40); shows('Exhaust: Off');
down(40); shows('More sensors'); hides('Exhaust: Off'); push(); shows('First sensors'); down(40); push(); shows('Exhaust: Off'); hides('First sensors');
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

// A place takes another sensor: the list opens on what is there, and the frame stays on the place
const SENSORS = 'Sensors for this place', cells = () => parts.screen.innerHTML.match(/aria-label="[^":]+: /g).map(t => t.slice(12, -2)).join(',');
const title = text => assert(parts.screen.innerHTML.includes(`>${text}</text>`) && parts.heading.textContent === SENSORS, `no list titled ${text}`);
// A warning waits behind the list
press('go', 'picker'); title('Intake'); press('temp', '101'); at(SENSORS); back(); at('Alert'); push(); at(DASH); press('temp', '92');
assert.equal(cells(), 'Exhaust,Boost,Coolant,Intake,Battery,Gearbox,Engine,Oil');
push(); title('Intake'); shows('Engine'); shows('Exhaust'); hides('Oil');
down(6); shows('Oil'); shows('Performance'); hides('Exhaust'); push(); at(DASH);
assert.equal(cells(), 'Exhaust,Boost,Coolant,Oil,Battery,Gearbox,Engine,Oil');
push(); title('Oil'); down(1); back(); at(DASH); assert.equal(cells(), 'Exhaust,Boost,Coolant,Oil,Battery,Gearbox,Engine,Oil');
// The list goes round past its headings, and an emptied place stays a place
push(); up(8); shows('Empty'); shows('Reset this page'); up(1); push(); at(DASH);
assert.equal(cells(), 'Exhaust,Boost,Coolant,Battery,Gearbox,Engine,Oil');
push(); title('Empty'); back();
// The dial has its own short list and scales to its sensor
up(2); push(); title('Boost'); shows('Rail'); hides('Coolant'); hides('Empty'); hides('Performance');
down(1); push(); at(DASH); shows('RPM x1000'); shows('8'); assert.equal(cells(), 'Exhaust,Engine,Coolant,Battery,Gearbox,Engine,Oil');
// Tilt changes the page on both screens, turning does not, and Session peaks follows the dashboards
right(1); at('Dash: Performance, 2 of 3'); push(); title('Torque'); up(1); push(); assert(cells().startsWith('Oil,Power,'));
back(); down(1); push(); at('Session peaks: Engine, 1 of 3'); assert.equal(cells(), 'Exhaust,Engine,Coolant,Battery,Gearbox,Engine,Oil');
down(1); up(2); at('Session peaks: Engine, 1 of 3'); right(1); at('Session peaks: Performance, 2 of 3'); assert(cells().startsWith('Oil,Power,'));
push(); at('Peaks options'); back(); left(2); at('Session peaks: Diagnostics, 3 of 3'); back();
// The arrangement survives a restart, Reset this page restores one page, and a read-only disk is reported
press('do', 'restart'); push(); push(); assert.equal(cells(), 'Exhaust,Engine,Coolant,Battery,Gearbox,Engine,Oil');
push(); up(1); push(); assert.equal(cells(), 'Exhaust,Boost,Coolant,Intake,Battery,Gearbox,Engine,Oil');
right(1); assert(cells().startsWith('Oil,Power,'));
press('do', 'disk'); push(); up(6); push(); assert(cells().startsWith('Intake,Power,')); back(); status(/Dashboards could not be saved/);
press('do', 'restart'); press('do', 'disk'); push(); push(); right(1); assert(cells().startsWith('Oil,Power,'));

// Same sensors as the app
const pattern = /^S\(\w+, "([^"]*)", -?\d+, (\d), "([^"]*)", (\d), (-?\d+), (-?\d+),/gm;
const catalog = [...read('src/signals.def').matchAll(pattern)].map(m => [m[1], +m[2], m[3], ...m.slice(4, 7).map(Number)]);
assert(catalog.length > 30);
assert.deepEqual(Array.from(context.sensors, s => [s.name, s.page, s.unit, s.decimals, s.min, s.max].join('|')), catalog.map(c => c.join('|')));

// Same texts as the app. These few belong to states the demo does not have.
const absent = ['No supported sensors', 'Display failed. See the CFW log', 'This screen needs a newer CFW'];
const app = read('src/app.c'), label = app.match(/static void status\([\s\S]*?\n}/)[0] + app.match(/static void present\([\s\S]*?\n}/)[0];
const texts = [read('src/ui.c'), read('src/draw.c'), label].join('\n').replace(/^#.*$/gm, '').match(/"(?:[^"\\\n]|\\.)*"/g)
  .map(t => t.slice(1, -1)).filter(t => /^[A-Z][a-z]/.test(t));
assert(texts.length > 25);
for (const text of new Set(texts)) assert.notEqual(script.includes(text), absent.includes(text), `demo and app differ: "${text}"`);
console.log('UI demo behavior, sensors and texts passed');
