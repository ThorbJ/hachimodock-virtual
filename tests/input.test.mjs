// Buttons, joystick and touch: inputs into the virtual device interface, screen frames out. Expected reactions are upstream's
// default controls (firmware/README.md): SW2 switches pet screen / component centre, SW1 opens the selected component, SW3 goes
// back; joystick down / right = next, up / left = previous.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { BOOT_TIMEOUT_MS, openPackage, withDevice } from './lib/package-device.mjs';
import { cardChange, isComponentCentre, isPetScreen, luma, selectedCard } from './lib/screen.mjs';

const SW1 = 0;
const SW2 = 1;
const SW3 = 2; // interface button numbers of the device description (keycaps SW1..SW3)
const SETTLE_MS = 1500; // device time for a page change and its animation

const after = (dev, ms) => dev.waitForClock(dev.clockMs + ms, 60_000);
async function booted(dev) {
  await dev.waitForLog(/runtime ready/, BOOT_TIMEOUT_MS);
  await after(dev, 3000);
}
async function tap(dev, id) {
  dev.pressButton(id, true);
  await after(dev, 120);
  dev.pressButton(id, false);
  await after(dev, SETTLE_MS);
}
async function push(dev, x, y) {
  dev.setJoystick(x, y);
  await after(dev, 150);
  dev.setJoystick(0, 0);
  await after(dev, SETTLE_MS);
}
async function touchAt(dev, x, y) {
  dev.touch('down', x, y);
  await after(dev, 80);
  dev.touch('up', x, y);
  await after(dev, SETTLE_MS);
}
// Landscape UI point (470, 320) = the fourth card → native panel point (479 − 320, 470) (upstream pet_p4_touch_core.c)
const FOURTH_CARD = [159, 470];

const touchPkg = await openPackage('default');
const noTouchPkg = await openPackage('screen-no-touch');

test('buttons change the picture: SW2 to the component centre, SW1 opens a component, SW3 back to the pet', async () => {
  await withDevice(touchPkg, async (dev) => {
    await booted(dev);
    assert.ok(isPetScreen(dev.screen), `after power on: the pet screen (dark), brightness ${luma(dev.screen).toFixed(0)}`);
    await tap(dev, SW2);
    assert.ok(isComponentCentre(dev.screen), `after SW2: the component centre (light), brightness ${luma(dev.screen).toFixed(0)}`);
    assert.equal(selectedCard(dev.screen), 1);
    await tap(dev, SW1);
    assert.ok(isPetScreen(dev.screen), `after SW1: the first component is open (dark), brightness ${luma(dev.screen).toFixed(0)}`);
    await tap(dev, SW3);
    assert.ok(isComponentCentre(dev.screen), 'after SW3: back in the component centre');
    await tap(dev, SW3);
    assert.ok(isPetScreen(dev.screen), 'after SW3 again: back on the pet screen');
  });
});

test('joystick: in the component centre down / right select the next card, up / left the previous', async () => {
  await withDevice(touchPkg, async (dev) => {
    await booted(dev);
    await tap(dev, SW2);
    assert.equal(selectedCard(dev.screen), 1);
    await push(dev, 0, -1);
    assert.equal(selectedCard(dev.screen), 2, 'down → card 2');
    await push(dev, 1, 0);
    assert.equal(selectedCard(dev.screen), 3, 'right → card 3');
    await push(dev, 0, 1);
    assert.equal(selectedCard(dev.screen), 2, 'up → card 2');
    await push(dev, -1, 0);
    assert.equal(selectedCard(dev.screen), 1, 'left → card 1');
  });
});

test('joystick to the fourth card, SW1 opens it, SW3 comes back with the fourth still selected', async () => {
  await withDevice(touchPkg, async (dev) => {
    await booted(dev);
    await tap(dev, SW2);
    for (let i = 0; i < 3; i++) await push(dev, 1, 0);
    assert.equal(selectedCard(dev.screen), 4);
    const centre = dev.screen;
    await tap(dev, SW1);
    assert.ok(cardChange(centre, dev.screen) > 40, 'SW1 should open the fourth component');
    await tap(dev, SW3);
    assert.ok(isComponentCentre(dev.screen));
    assert.equal(selectedCard(dev.screen), 4);
  });
});

test('touchscreen (Kit default): touching the fourth card opens it', async () => {
  await withDevice(touchPkg, async (dev) => {
    await booted(dev);
    await tap(dev, SW2);
    const centre = dev.screen;
    await touchAt(dev, ...FOURTH_CARD);
    assert.ok(cardChange(centre, dev.screen) > 40, 'touching the card should leave the component centre');
    await tap(dev, SW3);
    assert.ok(isComponentCentre(dev.screen));
    assert.equal(selectedCard(dev.screen), 4);
  });
});

test('screen without touch (Option): the same touch does nothing, buttons still work', async () => {
  assert.ok(!noTouchPkg.description.channels.in.includes('touch'), 'the description declares no touch channel');
  await withDevice(noTouchPkg, async (dev) => {
    await booted(dev);
    await tap(dev, SW2);
    assert.ok(isComponentCentre(dev.screen), 'SW2 still opens the component centre');
    const centre = dev.screen;
    // The interface still carries a touch, but there is no touch controller on the bus to report it.
    await touchAt(dev, ...FOURTH_CARD);
    assert.ok(cardChange(centre, dev.screen) < 10, 'no touch controller: the component centre stays');
    assert.equal(selectedCard(dev.screen), 1);
  });
});
