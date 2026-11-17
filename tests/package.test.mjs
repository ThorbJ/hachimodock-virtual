// The packages build.mjs makes: one per configuration in device.mjs, each accepted by the device description checks of
// esp32-virtual-hardware (the same checks the shop runs on upload) and pointing only at nodes of the Kit's current Kit model.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { readPackage } from 'esp32-virtual-hardware/package';
import { checkNodesInModel, checkPackageFiles, PACKAGE_MAX_BYTES, validateDeviceDescription } from 'esp32-virtual-hardware/device-description';
import { CONFIGS, KIT } from '../device.mjs';
import { packagePath } from './lib/package-device.mjs';

const kitModel = JSON.parse(readFileSync(new URL('./fixtures/kit-model-nodes.json', import.meta.url), 'utf8'));
const lock = JSON.parse(readFileSync(new URL('../upstream.lock.json', import.meta.url), 'utf8'));

for (const config of CONFIGS) {
  test(`package ${config.name}: valid description, files as listed, nodes in the Kit model`, async () => {
    const bytes = new Uint8Array(readFileSync(packagePath(config.name)));
    assert.ok(bytes.length <= PACKAGE_MAX_BYTES, `${bytes.length} bytes`);
    const { description, files } = await readPackage(bytes);

    assert.deepEqual(validateDeviceDescription(description).issues, []);
    assert.deepEqual(await checkPackageFiles(description, files), []);
    assert.deepEqual(checkNodesInModel(description, kitModel.nodes), []);

    assert.deepEqual(description.appliesTo, { kit: KIT, options: config.options });
    assert.equal(description.firmware.upstream.commit, lock.sources.HachimoDock.commit);
    assert.equal(description.firmware.version, '0.7.103-p4-r181');
    assert.equal(description.firmware.license.unofficial, true);
    assert.deepEqual(description.hostLink, { port: 23340, path: '/virtual-device', protocol: 'JSON Lines' });

    // Public files: no trace of the machine that built them
    for (const [p, b] of files) {
      const text = Buffer.from(b).toString('latin1');
      // (emscripten's own virtual /home/web_user is fine)
      assert.doesNotMatch(text, /\/(Users|private\/tmp|var\/folders)\/|\/home\/(?!web_user)/, `${p} contains a local path`);
    }
  });
}

test('the packages differ only where the hardware does: touch input on the touchscreen only', async () => {
  const descriptions = await Promise.all(CONFIGS.map(async (c) => (await readPackage(new Uint8Array(readFileSync(packagePath(c.name))))).description));
  const kinds = descriptions.map((d) => d.inputs.map((i) => i.kind).sort().join(','));
  assert.deepEqual(kinds, ['button,button,button,joystick,touch', 'button,button,button,joystick']);
});
