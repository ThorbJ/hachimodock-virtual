// The descriptions on the real HachimoDock Kit model, through the shared three.js viewer code (esp32-virtual-hardware
// runtime/three-nodes, the same hooks a page's viewer implements), in Node without WebGL.
//
// Independent truths: in the Kit model +Y is up and the person sits on the +Z side, so as seen from the front "right" is +X.
// The firmware draws a 640×480 landscape picture and writes it to the portrait panel as native[x*480 + (479-y)] =
// logical[y*640 + x] (upstream pet_p4_renderer.c rotate_landscape_to_panel): the picture's top-left (0, 0) is the panel's
// top-right pixel (column 479, row 0).
import assert from 'node:assert/strict';
import { test } from 'node:test';
import * as THREE from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { MeshoptDecoder } from 'three/addons/libs/meshopt_decoder.module.js';
import { glbJson } from 'esp32-virtual-hardware/device-description';
import { createScreenImage, uvToPanel } from 'esp32-virtual-hardware/runtime';
import { createNodeControls } from 'esp32-virtual-hardware/runtime/three-nodes';
import { readPackage } from 'esp32-virtual-hardware/package';
import { readFileSync } from 'node:fs';
import { kitModel } from '../kit-model.mjs';
import { CONFIGS } from '../device.mjs';
import { packagePath } from './lib/package-device.mjs';

const descriptions = await Promise.all(CONFIGS.map(async (c) => (await readPackage(new Uint8Array(readFileSync(packagePath(c.name))))).description));

/** The Kit model loaded as a page loads it, minus its textures (Node has no image decoder; they play no part here). */
async function loadKit() {
  const bytes = await kitModel();
  const json = glbJson(bytes);
  const jl = new DataView(bytes.buffer, bytes.byteOffset).getUint32(12, true);
  delete json.textures; delete json.images; delete json.samplers;
  for (const m of json.materials ?? []) {
    delete m.pbrMetallicRoughness?.baseColorTexture;
    delete m.emissiveTexture; delete m.normalTexture; delete m.occlusionTexture;
    if (m.pbrMetallicRoughness) delete m.pbrMetallicRoughness.metallicRoughnessTexture;
    if (m.extensions?.KHR_materials_clearcoat) for (const k of Object.keys(m.extensions.KHR_materials_clearcoat)) if (/Texture$/.test(k)) delete m.extensions.KHR_materials_clearcoat[k];
  }
  const jb = new TextEncoder().encode(JSON.stringify(json));
  const pad = (jb.length + 3) & ~3;
  const bin = bytes.subarray(20 + jl);
  const glb = new Uint8Array(20 + pad + bin.length);
  const dv = new DataView(glb.buffer);
  dv.setUint32(0, 0x46546c67, true); dv.setUint32(4, 2, true); dv.setUint32(8, glb.length, true);
  dv.setUint32(12, pad, true); dv.setUint32(16, 0x4e4f534a, true);
  glb.set(jb, 20); glb.fill(0x20, 20 + jb.length, 20 + pad); glb.set(bin, 20 + pad);
  await MeshoptDecoder.ready;
  const gltf = await new GLTFLoader().setMeshoptDecoder(MeshoptDecoder).parseAsync(glb.buffer, '');
  gltf.scene.updateMatrixWorld(true);
  return { model: gltf.scene, nodes: createNodeControls(THREE, gltf.scene, gltf.parser) };
}

for (const d of descriptions) {
  test(`${d.appliesTo.options.join(',') || 'Kit default'}: the picture shows upright on the display face, seen from the front`, async () => {
    const { model, nodes } = await loadKit();
    const { width, height } = d.screen.panel;
    // Mark the picture's top-left: the panel's top-right corner (see the header).
    const pixels = new Uint16Array(width * height);
    for (let y = 0; y < 60; y++) for (let x = width - 60; x < width; x++) pixels[y * width + x] = 0xf800; // red
    const image = createScreenImage(d.screen);
    image.update({ width, height, pixels });
    const target = { node: d.screen.node, face: d.screen.face };
    nodes.setScreenImage(target, image);
    if (d.hide) nodes.setHidden(d.hide, true);
    const face = nodes.faceMesh(target);
    assert.ok(face.material.map?.isDataTexture, 'the picture is on the face mesh');
    model.updateMatrixWorld(true);

    // Points near three corners of the display, found in world space: the face's bounding box, seen along its normal.
    const box = new THREE.Box3().setFromObject(face);
    const centre = box.getCenter(new THREE.Vector3());
    const normal = new THREE.Vector3().fromBufferAttribute(face.geometry.attributes.normal, 0).transformDirection(face.matrixWorld);
    if (normal.z < 0) normal.negate(); // towards the person (+Z)
    const right = new THREE.Vector3(1, 0, 0); // as seen from the front
    const up = new THREE.Vector3().crossVectors(normal, right).normalize(); // up along the tilted glass
    assert.ok(up.y > 0.5, 'up along the glass rises');
    const at = (r, u) => {
      const p = centre.clone().addScaledVector(right, r).addScaledVector(up, u);
      const ray = new THREE.Raycaster(p.clone().addScaledVector(normal, 200), normal.clone().negate());
      const hit = ray.intersectObject(model, true).find((h) => h.object === face);
      assert.ok(hit, `the face is hit at (${r}, ${u})`);
      const tx = Math.min(image.width - 1, Math.floor(hit.uv.x * image.width));
      const ty = Math.min(image.height - 1, Math.floor(hit.uv.y * image.height)); // texture flipY = false: v = 0 is the first row
      return { colour: [...image.data.subarray((ty * image.width + tx) * 4, (ty * image.width + tx) * 4 + 3)], uv: [hit.uv.x, hit.uv.y] };
    };
    // The active area is 56.9 × 42.7 mm: 26 mm right/left and 19 mm up/down of the centre sit just inside its corners.
    const topLeft = at(-26, 19);
    assert.deepEqual(topLeft.colour, [255, 0, 0], 'top-left as seen from the front is red');
    assert.deepEqual(at(26, 19).colour, [0, 0, 0], 'top-right is not');
    assert.deepEqual(at(-26, -19).colour, [0, 0, 0], 'bottom-left is not');
    // A touch there reaches the panel at its top-right corner, like a finger on the real screen.
    const { x: px, y: py } = uvToPanel(d.screen, topLeft.uv);
    assert.ok(px > width - 40 && py < 40, `touch at the top-left → panel (${px}, ${py})`);
  });
}
