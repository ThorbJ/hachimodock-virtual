// Tests run the packages exactly as they ship: read a built *.vdpkg.tgz, unpack its firmware into a temporary folder and
// drive it through the virtual device interface (Node, no browser).
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { createHash } from 'node:crypto';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { readPackage } from 'esp32-virtual-hardware/package';
import { createVirtualDevice } from 'esp32-virtual-hardware/interface';
import { loadFirmwareFile } from 'esp32-virtual-hardware/interface/node';

export const PACKAGES = process.env.HACHIMODOCK_PACKAGES ?? fileURLToPath(new URL('../../build/packages/', import.meta.url));
export const BOOT_TIMEOUT_MS = 60_000;

export const packagePath = (name) => path.join(PACKAGES, `hachimodock-${name}.vdpkg.tgz`);

/** { description, files, factory } of a built package (name: a configuration of device.mjs). */
export async function openPackage(name) {
  const { description, files } = await readPackage(new Uint8Array(readFileSync(packagePath(name))));
  const dir = mkdtempSync(path.join(os.tmpdir(), `hachimodock-${name}-`));
  for (const [p, bytes] of files) {
    mkdirSync(path.dirname(path.join(dir, p)), { recursive: true });
    writeFileSync(path.join(dir, p), bytes);
  }
  const factory = await loadFirmwareFile(path.join(dir, description.runtime.module));
  return { description, files, factory };
}

/** Power a device on, run fn(dev), power it off. */
export async function withDevice(pkg, fn) {
  const dev = createVirtualDevice(pkg.description, pkg.factory);
  try {
    await dev.powerOn();
    return await fn(dev);
  } finally {
    await dev.powerOff();
  }
}

export const frameHash = (f) => createHash('sha256').update(new Uint8Array(f.pixels.buffer, f.pixels.byteOffset, f.pixels.byteLength)).digest('hex').slice(0, 16);
