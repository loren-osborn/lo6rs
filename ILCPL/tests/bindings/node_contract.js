'use strict';
const assert = require('node:assert/strict');
const binding = require(process.argv[2]);
assert.equal(binding.increment(5), 6);
assert.equal(binding.increment('5.'), 6);
assert.throws(() => binding.increment(5.5), TypeError);
assert.throws(() => binding.increment('5.0'), TypeError);
assert.throws(() => binding.increment(), TypeError);
assert.throws(() => binding.increment(undefined), TypeError);
assert.throws(() => binding.increment({}), TypeError);
assert.throws(() => binding.choose(5), /Ambiguous native overload/);
assert.equal(binding.choose(5.25), 2);
assert.equal(binding.choose(5n), 1);
assert.equal(binding.echo(18446744073709551615n), 18446744073709551615n);
assert.equal(binding.echo(-9223372036854775808n), -9223372036854775808n);
assert.throws(() => binding.echo(18446744073709551616n), TypeError);
assert.equal(binding.echo('hello\0world'), 'hello\0world');
assert.equal(binding.echo(null), null);
assert.equal(binding.echo(true), true);
assert(Number.isNaN(binding.echo(NaN)));
assert.equal(binding.echo(Infinity), Infinity);
assert.equal(binding.apply(x => x + 3, 4), 7);
assert.equal(binding.apply(x => binding.increment(x), 4), 5);
assert.throws(() => binding.apply(() => 'invalid', 4), TypeError);
assert.throws(() => binding.apply(() => { throw new Error('script failed'); }, 4), /script failed/);
assert.equal(binding.increment(1), 2);
assert.throws(() => binding.apply(() => undefined, 4), TypeError);
let count = 0;
let original = () => ++count;
const retained = binding.echo(original);
original = () => 999;
assert.equal(retained(), 1);
assert.equal(retained(), 2);
assert.equal(original(), 999);

const counter = new binding.Counter(5);
assert.equal(counter.class, 'Counter');
assert.deepEqual(Object.keys(counter).sort(), ['add', 'choose', 'class', 'readonly', 'value']);
assert.equal(counter.value, 5);
counter.value = 9;
assert.equal(counter.readonly, 9);
assert.throws(() => { counter.readonly = 0; }, TypeError);
assert.throws(() => { counter.class = 'other'; }, TypeError);
assert.throws(() => { counter.value = 'invalid'; }, TypeError);
assert.equal(counter.add(2), 11);
assert.throws(() => counter.choose(5), TypeError);
assert.equal(counter.choose(5n), 1);
assert.equal(counter.choose(5.25), 2);
assert.equal(binding.echo(counter), counter);
const readOnly = binding.asConst(counter);
assert.notEqual(readOnly, counter);
assert.equal(readOnly.value, 11);
assert.throws(() => { readOnly.value = 0; }, TypeError);
assert.throws(() => readOnly.add(1));
assert.equal(binding.echo(readOnly), readOnly);
assert.throws(() => binding.asConst({}), TypeError);
assert.equal(counter.value, 11);
const detached = counter.add;
assert.equal(detached(1), 12);
assert.equal(readOnly.value, 12);
assert.throws(() => new binding.Counter('bad'), TypeError);

// Finalization is engine-scheduled; the native registry collects at the next
// invocation boundary after a proxy or detached bound method releases it.
(async () => {
    const baseline = binding.destructions();
    let temporary = new binding.Counter(20);
    let method = temporary.add;
    temporary = null;
    global.gc();
    await new Promise(resolve => setImmediate(resolve));
    assert.equal(method(1), 21);
    assert.equal(binding.destructions(), baseline);
    method = null;
    for (let i = 0; i < 20 && binding.destructions() === baseline; ++i) {
        global.gc();
        await new Promise(resolve => setImmediate(resolve));
        binding.destructions();
    }
    assert.equal(binding.destructions(), baseline + 1);
    // Keep these other references live while checking the temporary's lifetime.
    assert.equal(counter.value, 12);
    assert.equal(readOnly.value, 12);
    assert.equal(detached(0), 12);
})().catch(error => { console.error(error); process.exitCode = 1; });
