#!/usr/bin/env node
// Record the node names of the Kit's current Kit model, so the tests can check every node a device description names
// without keeping the model (the shop's data) in this repository. Run again when the shop publishes a new Kit model.
//
//   node tools/kit-model-nodes.mjs <kit.glb> <published URL>   → tests/fixtures/kit-model-nodes.json
import { createHash } from 'node:crypto';
import { readFileSync, writeFileSync } from 'node:fs';
import { glbNodeNames } from 'esp32-virtual-hardware/device-description';
import { KIT } from '../device.mjs';

const [file, url] = process.argv.slice(2);
if (!file || !url) throw new Error('usage: node tools/kit-model-nodes.mjs <kit.glb> <published URL>');
const bytes = new Uint8Array(readFileSync(file));
const nodes = [...new Set(glbNodeNames(bytes))].filter(Boolean).sort();
const out = new URL('../tests/fixtures/kit-model-nodes.json', import.meta.url);
writeFileSync(out, `${JSON.stringify({
  kit: KIT,
  model: url,
  size: bytes.length,
  sha256: createHash('sha256').update(bytes).digest('hex'),
  nodes,
}, null, 1)}\n`);
console.log(`${nodes.length} node names → tests/fixtures/kit-model-nodes.json`);
