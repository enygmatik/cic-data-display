// Checks docs/ui/cic-native-components.html against the framework's component list, with a minimal page.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const root = path.join(__dirname, '..'), read = name => fs.readFileSync(path.join(root, name), 'utf8');
const html = read('docs/ui/cic-native-components.html'), script = html.split('<script>')[1].split('</script>')[0];
const parts = {}, document = {getElementById: id => parts[id] ??= {}};
const context = {document};
context.window = context;
require('node:vm').runInNewContext(script + '\nthis.catalog = C;', context);
const catalog = Array.from(context.catalog), key = r => `${r.type}/${r.variant}`;
const find = k => catalog.find(r => key(r) === k) ?? assert.fail(`not in the catalog: ${k}`);

// The framework's list: docs/research/componentes.csv at commit 61c1e81. Screens and controls carry their
// layout number. Menu entries have none, so they carry the number of their BMW list.
const expected = `hmiState/base 5001, popupHmiState/base 5001, terminalUI/base 5023, toolbarHmiState/base 5020,
label/base 2005, label/Richtext 2028, label/Html 2031, label/Info 2019, image/base 2027, separator/base 2011,
chart/base 3069, list/base 3047, list/Richtext 3070, list/HeaderAndDetail 3068, list/Calendar 3068,
button/base 2005, button/Info 2019, button/Richtext 2028, button/spellWord 2010,
gauge/base 4033, gauge/Balance 4033, gauge/Progress 4034, gauge/Time 4046, gauge/Date 4046, gauge/BigNumber 4046,
checkbox/base 2008, radiobutton/base 2009, input/base 5005, inputresultlist/base 5001,
toolbarButton/base 2018, toolbarGauge/base 4043, toolbarGauge/slidableContent 4044, locationInput/base 5001,
pluginApp/Default 21006, pluginApp/Settings 21006, pluginApp/ServiceMenu 21530, pluginApp/DebugApplication 21519,
pluginApp/Multimedia 27003, pluginApp/Navigation 16004, pluginApp/Radio 15004, pluginApp/Phone 19005,
pluginApp/OnlineServices 24011, pluginApp/TerminalUI 24014, pluginApp/VehicleInformation 23004,
pluginApp/Addressbook 18011`.split(',').map(e => e.trim().split(' '));
assert.equal(expected.length, 45);
const seen = new Set();
for (const r of catalog) {assert(!seen.has(key(r)), `twice in the catalog: ${key(r)}`); seen.add(key(r))}
for (const [k, number] of expected) assert.equal(find(k).number, +number, `wrong number for ${k}`);
assert.equal(catalog.length, 45, 'the catalog has an entry the framework does not list');
assert.equal(catalog.filter(r => r.kind === 'menu').length, 12);
assert.equal(catalog.filter(r => r.kind === 'screen' || r.kind === 'control').length, 33);

// Every entry says what it is for and how far it is supported
const calls = new Set(read('tests/host/cicfw/module.h').match(/\w+/g));
for (const r of catalog) {
  assert(r.purpose, `no purpose: ${key(r)}`);
  assert(['app', 'lab', 'firmware'].includes(r.status), `no support label: ${key(r)}`);
  if (r.status !== 'app') {assert(!r.use, `only usable entries name a call: ${key(r)}`); continue}
  assert(r.use.how && r.use.since && r.use.limits && r.use.doc, `usable, but how is not said: ${key(r)}`);
  assert(r.kind === 'menu' || r.use.calls.length, `usable, but no call is named: ${key(r)}`);
  for (const call of r.use.calls) assert(calls.has(call), `${key(r)} names ${call}, which the app's headers do not have`);
}
const status = (k, s) => assert.equal(find(k).status, s, `wrong support label: ${k}`);
for (const k of ['image/base', 'gauge/Progress']) status(k, 'lab');
for (const k of ['chart/base', 'input/base', 'locationInput/base', 'gauge/Date', 'pluginApp/ServiceMenu']) status(k, 'firmware');
for (const k of ['hmiState/base', 'popupHmiState/base', 'checkbox/base', 'pluginApp/Phone']) status(k, 'app');
assert.equal(catalog.filter(r => r.kind === 'menu' && r.status === 'app').length, 8);
assert.deepEqual(catalog.filter(r => r.here).map(key).sort(),
  ['button/base', 'hmiState/base', 'label/base', 'list/base', 'pluginApp/VehicleInformation', 'popupHmiState/base', 'terminalUI/base']);

// The page as rendered
const cards = () => parts.cards.innerHTML.split('<article').slice(1);
const tableRows = () => parts.menu.innerHTML.split('<tr data-entry').slice(1);
const press = (name, value) => {
  const attribute = `data-${name}`;
  assert(html.includes(`${attribute}="${value}"`), `no button ${attribute}=${value}`);
  document.onclick({target: {closest: s => s === `[${attribute}]` ? {dataset: {[name]: value}} : null}});
};
const shown = (n, c, t) => {
  assert.equal(cards().length, c); assert.equal(tableRows().length, t); assert.equal(parts.count.textContent, `${n} of 45`);
};
shown(45, 33, 12);
assert(parts.source.innerHTML.includes('61c1e81') && parts.source.innerHTML.includes('docs/research/cic-components.md'));
assert(parts.source.innerHTML.includes('0.9.5') && parts.source.innerHTML.includes('0.9.2'));

// Previews: each one says what it was drawn from
const REDRAWN = 'Redrawn from the framework', SKETCH = 'Sketch, not drawn from a picture';
const card = k => cards().find(c => c.includes(`data-entry="${k}"`)) ?? assert.fail(`no card: ${k}`);
for (const r of catalog.filter(r => r.kind !== 'menu')) {
  const c = card(key(r));
  assert(c.includes('<svg') && c.includes(REDRAWN) !== c.includes(SKETCH), `preview without one fidelity mark: ${key(r)}`);
}
for (const k of ['toolbarHmiState/base', 'toolbarButton/base', 'image/base', 'gauge/Progress', 'label/base', 'list/base'])
  assert(card(k).includes(REDRAWN), `should be marked as redrawn: ${k}`);
for (const k of ['chart/base', 'input/base', 'hmiState/base', 'popupHmiState/base'])
  assert(card(k).includes(SKETCH), `should be marked as a sketch: ${k}`);
assert(parts.menu.innerHTML.includes('<svg') && parts.menu.innerHTML.includes(SKETCH));
assert.equal(cards().filter(c => c.includes('Used by this app')).length, 6);
assert.equal(tableRows().filter(c => c.includes('Used by this app')).length, 1);

// Filters hide cards and table rows alike
const labelled = (list, text) => list.every(c => c.includes(text));
press('status', 'firmware');
assert(labelled(cards(), 'Firmware only') && labelled(tableRows(), 'Firmware only'));
shown(catalog.filter(r => r.status === 'firmware').length, cards().length, 4);
press('kind', 'menu'); shown(4, 0, 4);
press('status', 'lab'); shown(0, 0, 0); assert(!parts.menu.innerHTML.includes('<svg'));
press('kind', 'control'); shown(2, 2, 0);
press('status', 'all'); press('kind', 'screen'); shown(4, 4, 0);
press('kind', 'menu'); shown(12, 0, 12);
press('kind', 'all'); shown(45, 33, 12);

// One file, readable from disk with the network off, and no picture copied in
for (const banned of ['<img', '<link', 'src=', 'url(http', '@import', 'data:image', 'fetch('])
  assert(!html.includes(banned), `the page must not contain ${banned}`);
for (const address of html.match(/https?:\/\/[^'"`\s]*/g))
  assert(address.startsWith('https://github.com/josemalm32/cic-plugin-framework/'), `unexpected address: ${address}`);
console.log('Native components catalog, previews and filters passed');
