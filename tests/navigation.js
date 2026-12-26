// Exercise the generated preview page with a minimal DOM fixture.
const fs = require('node:fs'), assert = require('node:assert/strict');
const controls = {};
const document = {
  getElementById(id) {return controls[id] ??= {}},
  addEventListener(_, fn) {this.key = fn}
};
const script = fs.readFileSync(process.argv[2], 'utf8').split('<script>')[1].split('</script>')[0];
require('node:vm').runInNewContext(script, {document});
const {screen, caption, prev, next} = controls, first = screen.src;
assert.match(caption.textContent, /^1\/\d+ · Session peaks: Engine$/);
assert.match(first, /^data:image\/png;base64,/);
next.onclick();
assert.match(caption.textContent, /Options/);
assert.notEqual(screen.src, first);
document.key({key: 'ArrowLeft', preventDefault() {}});
assert.equal(screen.src, first);
prev.onclick();
assert.notEqual(screen.src, first);
document.key({key: 'ArrowRight', preventDefault() {}});
assert.equal(screen.alt, 'Session peaks: Engine');
console.log('Preview navigation passed');
