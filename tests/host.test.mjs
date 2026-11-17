// The computer connection: bytes in and out through the interface's host channel, as the desktop app HachimiDock sends them over
// its local virtual device connection (the same JSON Lines as over the kit's CH343 USB serial port).
//
// Control method for the agent state (the expected value does not come from the implementation): with virtual time, the same
// inputs give the same frames. Two runs get identical inputs up to device time T; only one gets a "working" state at T.
// Before T both must match frame for frame; after T the pictures must differ, which only the state message can cause.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { frameHash, openPackage, withDevice } from './lib/package-device.mjs';
import { agentStateLine, bindLines, createLineReader } from './lib/pet-protocol.mjs';

const BIND_AT_MS = 3_000;
const STATE_AT_MS = 4_000;
const UNTIL_MS = 7_000;

const touchPkg = await openPackage('default');
const noTouchPkg = await openPackage('screen-no-touch');

/** Power on → computer present → bind at 3 s → (optionally) a state at 4 s; frames up to 7 s and what the device sent. */
async function run(pkg, { sendState }) {
  return withDevice(pkg, async (dev) => {
    const frames = [];
    const reader = createLineReader();
    dev.on('screen', (f) => { if (f.t <= UNTIL_MS) frames.push({ t: f.t, h: frameHash(f) }); });
    dev.on('hostTx', (bytes) => reader.push(bytes));
    dev.setHostPresent(true);
    await dev.runUntil(BIND_AT_MS, 60_000);
    for (const line of bindLines({ desktopDeviceId: 'virtual-device-test' })) dev.hostWrite(line);
    await dev.runUntil(STATE_AT_MS, 60_000);
    if (sendState) dev.hostWrite(agentStateLine({ state: 'working', event: 'PreToolUse', title: 'test', content: 'running a task' }));
    await dev.runUntil(UNTIL_MS, 120_000);
    return { frames, reader };
  });
}

test('an agent state sent over the computer byte stream changes the pet (control: the run without it does not)', async () => {
  const control = await run(touchPkg, { sendState: false });
  const working = await run(touchPkg, { sendState: true });

  const hello = working.reader.hellos().at(-1);
  assert.ok(hello, 'the device answered the desktop app with hello');
  assert.equal(hello.payload?.boardDeviceId ?? hello.boardDeviceId, 'p4-02464d534e02');

  const before = (r) => r.frames.filter((f) => f.t < STATE_AT_MS).map((f) => `${f.t}:${f.h}`);
  assert.ok(before(control).length > 10, 'animation frames before the state message');
  assert.deepEqual(before(working), before(control), 'before the state message both runs match frame for frame');

  const after = (r) => new Map(r.frames.filter((f) => f.t >= STATE_AT_MS + 1_000).map((f) => [f.t, f.h]));
  const a = after(control);
  const b = after(working);
  const common = [...a.keys()].filter((t) => b.has(t));
  assert.ok(common.length > 5, `frames at the same device times after the message (got ${common.length})`);
  const differing = common.filter((t) => a.get(t) !== b.get(t));
  assert.ok(differing.length / common.length > 0.8, `after the message the picture differs from the control: ${differing.length}/${common.length}`);
});

test('the device tells the desktop app whether its screen has touch (Kit default: yes; Option without touch: no)', async () => {
  const capabilities = async (pkg) => {
    const { reader } = await run(pkg, { sendState: false });
    const hello = reader.hellos().at(-1);
    const payload = hello?.payload ?? hello;
    return payload?.capabilities;
  };
  const withTouch = await capabilities(touchPkg);
  const withoutTouch = await capabilities(noTouchPkg);
  assert.equal(withTouch?.touch, true, JSON.stringify(withTouch));
  assert.equal(withoutTouch?.touch, false, JSON.stringify(withoutTouch));
});

const rms = (pcm) => Math.sqrt(pcm.reduce((s, v) => s + v * v, 0) / Math.max(1, pcm.length));
function joinSpeaker(events) {
  const parts = events.filter((e) => e.sampleRate === 16000 && e.channels === 1).map((e) => e.samples);
  const out = new Int16Array(parts.reduce((n, p) => n + p.length, 0));
  let o = 0;
  for (const p of parts) { out.set(p, o); o += p.length; }
  return out;
}

test('speaker: the firmware plays its "done" chime when the agent finishes (control: only "working" stays silent)', async () => {
  const chime = (finish) => withDevice(touchPkg, async (dev) => {
    dev.setHostPresent(true);
    await dev.runUntil(BIND_AT_MS, 60_000);
    for (const line of bindLines({ desktopDeviceId: 'virtual-device-test' })) dev.hostWrite(line);
    await dev.runUntil(STATE_AT_MS, 60_000);
    dev.hostWrite(agentStateLine({ state: 'working', event: 'PreToolUse', title: 'test', content: 'running a task' }));
    await dev.runUntil(STATE_AT_MS + 1_000, 60_000);
    const events = [];
    dev.on('speaker', (e) => events.push({ ...e, samples: e.samples.slice() }));
    if (finish) dev.hostWrite(agentStateLine({ state: 'done', event: 'Stop', title: 'test', content: 'finished' }));
    await dev.runUntil(STATE_AT_MS + 3_500, 60_000);
    return events;
  });
  const control = joinSpeaker(await chime(false));
  const done = await chime(true);
  const pcm = joinSpeaker(done);
  assert.ok(rms(control) < 300, `control should be silent (RMS ${rms(control).toFixed(0)})`);
  assert.ok(done.length > 0 && done.every((e) => e.sampleRate === 16000 && e.channels === 1), 'chime as 16 kHz mono');
  assert.ok(rms(pcm) > 300, `the chime should be audible (RMS ${rms(pcm).toFixed(0)})`);
  const playedMs = (pcm.length / 16000) * 1000;
  assert.ok(playedMs > 1000 && playedMs <= 2_500 + 60 + 130, `played in step with the device clock: ${playedMs.toFixed(0)} ms in 2.5 s`);
});
