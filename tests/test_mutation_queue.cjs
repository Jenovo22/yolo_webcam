'use strict';
const assert = require('node:assert/strict');
const MutationQueue = require('../static/mutation_queue.js');

async function main() {
  const queue = new MutationQueue();
  const order = [];
  let releaseFirst;
  const firstGate = new Promise(resolve => { releaseFirst = resolve; });
  const first = queue.enqueue('save first', async id => {
    order.push(id);
    await firstGate;
    return 'first';
  });
  const second = queue.enqueue('save second', async id => {
    order.push(id);
    return 'second';
  });
  const third = queue.enqueue('save third', async id => {
    order.push(id);
    return 'third';
  });
  await new Promise(resolve => setImmediate(resolve));
  assert.deepEqual(order, [first.id], 'later saves stay queued while the first operation is active');
  assert.equal(queue.snapshot().pending, 2);
  releaseFirst();
  assert.deepEqual(await Promise.all([first.promise, second.promise, third.promise]), ['first', 'second', 'third']);
  assert.deepEqual(order, [first.id, second.id, third.id], 'every submitted save runs once, in FIFO order');
  assert.ok(queue.snapshot().history.every(item => item.state === 'completed'));

  const recovery = new MutationQueue();
  const failed = recovery.enqueue('invalid save', async () => { throw new Error('validation failed'); });
  const afterFailure = recovery.enqueue('valid save', async () => 'saved');
  await assert.rejects(failed.promise, /validation failed/);
  assert.equal(await afterFailure.promise, 'saved', 'one failed operation does not block later queued saves');
  assert.deepEqual(recovery.snapshot().history.map(item => item.state), ['failed', 'completed']);
  process.stdout.write('ConfigMutationQueue: FIFO, once-only execution, visible completion/failure and recovery OK\n');
}

main().catch(error => { process.stderr.write(String(error) + '\n'); process.exitCode = 1; });
