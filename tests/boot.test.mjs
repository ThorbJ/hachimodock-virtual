// Power on: observed only through the virtual device interface.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { isAllBlack } from 'esp32-virtual-hardware/interface';
import { BOOT_TIMEOUT_MS, frameHash, openPackage, withDevice } from './lib/package-device.mjs';

const pkg = await openPackage('default');

test('after power on the screen is no longer all black (native 480×640 RGB565 panel)', async () => {
  await withDevice(pkg, async (dev) => {
    const frame = await dev.waitForScreen((f) => !isAllBlack(f), BOOT_TIMEOUT_MS);
    assert.equal(frame.width, 480);
    assert.equal(frame.height, 640);
    assert.equal(frame.format, 'rgb565');
  });
});

test('the upstream firmware reports itself ready in its serial log', async () => {
  await withDevice(pkg, async (dev) => {
    const line = await dev.waitForLog(/Pet Manager ESP-P4 .*runtime ready/, BOOT_TIMEOUT_MS);
    assert.match(line, /runtime ready/);
  });
});

/** Every screen frame up to device time untilMs after power on: device time and content. */
async function framesUntil(dev, untilMs) {
  const frames = [];
  const off = dev.on('screen', (f) => { if (f.t <= untilMs) frames.push(`${f.t}:${frameHash(f)}`); });
  try {
    await dev.runUntil(untilMs, 120_000);
  } finally {
    off();
  }
  return frames;
}

test('the same inputs twice give the same sequence of screen frames (device times and contents)', async () => {
  const UNTIL_MS = 6_000; // boot → first frame → several seconds of the pet animation
  const first = await withDevice(pkg, (dev) => framesUntil(dev, UNTIL_MS));
  const second = await withDevice(pkg, (dev) => framesUntil(dev, UNTIL_MS));
  assert.ok(first.length > 30, `expected a running animation, got ${first.length} frames`);
  assert.ok(new Set(first.map((f) => f.split(':')[1])).size > 10, 'the animation frames should change');
  assert.deepEqual(second, first);
});
