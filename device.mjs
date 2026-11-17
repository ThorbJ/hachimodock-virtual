// HachimoDock's virtual device: the configurations we build and the device description (设备说明, format 2 of
// esp32-virtual-hardware) each package carries. build.mjs packs with it; the tests read the descriptions from the packages.
//
// One package per Kit default configuration plus one per hardware-changing Option (the shop's identifiers: Kit id, BOM line
// Option id). Node names are those of the Kit's current Kit model (GLB).

export const KIT = 'kit_hachimodock_esp32p4_v2';

/**
 * name: package name (hachimodock-<name>.vdpkg.tgz); options: hardware-changing Options ([] = the Kit default);
 * touch: the screen has a touch controller (GT911); defines: device layer compile switches for this configuration.
 */
export const CONFIGS = Object.freeze([
  {
    name: 'default',
    options: [],
    touch: true,
    defines: ['VHW_TOUCH_PANEL=1'],
    note: 'Kit default: ESP32-P4-WIFI6-M board, 2.8-inch 480×640 MIPI-DSI touchscreen (WLK2802MIPI-15P, GT911).',
  },
  {
    name: 'screen-no-touch',
    options: ['bom_hachimodock_esp32p4_v2_screen'],
    touch: false,
    defines: ['VHW_TOUCH_PANEL=0'],
    note: 'Option: the 2.8-inch 480×640 MIPI-DSI screen without touch (no touch controller on the I2C bus).',
  },
]);

export const UPSTREAM_REPO = 'https://github.com/ai-maker-lab/HachimoDock';
export const VIRTUAL_DEVICE_REPO = 'https://github.com/ThorbJ/hachimodock-virtual';
export const MODULE = 'firmware/hachimodock.mjs';
export const LICENSE_FILES = ['licenses/LICENSE.HachimoDock', 'licenses/LICENSE'];

// Runtime: about 13 FreeRTOS tasks plus the pool emscripten needs; memory for the 32 MB PSRAM and the decoder buffers.
export const RUNTIME = Object.freeze({ memoryMB: 768, threads: 32, virtualTime: true });
// Fixed virtual MAC (locally administered): the firmware derives its boardDeviceId from it (p4-02464d534e02).
export const VIRTUAL_MAC = '02:46:4d:53:4e:02';

// Interface buttons → upstream GPIOs (firmware/main/pet_p4_input.c, active low): SW1 50, SW2 49, SW3 5, joystick press 4.
// Each button is clicked on its keycap; the keycaps of the Kit model sit over switch-1/2/3 (x = −28.6 / −9.6 / 9.4 mm).
const KEYCAPS = ['cad-solid-2', 'cad-solid-3', 'cad-solid-4'];
const KEY_TRAVEL = { offsetMm: [0, -2.5, 0] };

// Screen: the touch-glass face of the Kit model's screen line. Its texture spans the 74.9 × 51.7 mm opening; the active area
// (56.896 × 42.672 mm, 4:3 landscape) is centred, where the official welcome animation sits in the same model (approximate).
const GLASS = { w: 74.9, h: 51.69997 };
const ACTIVE = { w: 56.896, h: 42.672 };
const round = (v) => Math.round(v * 1e6) / 1e6;

/** The device description of one configuration. */
export function describe({ config, firmwareVersion, upstreamCommit, virtualDeviceCommit, files = [] }) {
  const inputs = [
    ...KEYCAPS.map((node, button) => ({ kind: 'button', node, button, press: KEY_TRAVEL })),
    // The stick: pushing towards the screen (model −Z) is up, +X is right; a click near the centre presses it (GPIO4).
    { kind: 'joystick', node: 'stickcap', right: [1, 0, 0], up: [0, 0, -1], radiusMm: 7, button: 3, press: { offsetMm: [0, -1, 0] } },
    ...(config.touch ? [{ kind: 'touch', node: 'touch-glass' }] : []),
  ];
  return {
    formatVersion: 2,
    device: { id: 'hachimodock' },
    appliesTo: { kit: KIT, options: [...config.options] },
    firmware: {
      version: firmwareVersion,
      upstream: { repo: UPSTREAM_REPO, commit: upstreamCommit },
      virtualDevice: { repo: VIRTUAL_DEVICE_REPO, commit: virtualDeviceCommit },
      license: {
        spdx: 'HachimoDock Project License',
        unofficial: true,
        note: {
          zh: '非官方版本：由 Thorb 按上游固定提交原样编译，只把芯片外设换成虚拟硬件，不是 HachimoDock 官方发布，也不代表作者认可。固件受 HachimoDock 项目许可证约束（非开源许可）。',
          en: 'Unofficial build: Thorb compiles the upstream firmware as it is, from a pinned commit, with virtual hardware in place of the chip peripherals. It is not an official HachimoDock release and is not endorsed by its author. The firmware stays under the HachimoDock Project License (not an open-source licence).',
        },
        files: [...LICENSE_FILES],
      },
    },
    runtime: { interfaceVersion: 3, module: MODULE, ...RUNTIME },
    files,
    channels: {
      in: ['button', 'joystick', ...(config.touch ? ['touch'] : []), 'mic', 'hostRx', 'hostPresent'],
      out: ['screen', 'speaker', 'hostTx', 'log'],
    },
    screen: {
      // The glass is one mesh with two primitives: 0 = the unlit display face (with texture coordinates), 1 = the clear-coated edge.
      node: 'touch-glass',
      face: { primitive: 0 },
      // ST7701S native scan: 480 columns × 640 rows (portrait). The firmware draws a 640×480 landscape canvas and writes it
      // rotated (native[x*480 + (479-y)] = logical[y*640 + x]), so the native picture turned 270° clockwise is what people see.
      panel: { width: 480, height: 640, format: 'rgb565' },
      rotateCW: 270,
      // The face's texture coordinates run bottom-up (v = 0 at the bottom edge of the glass, unlike glTF's top-down), so the
      // upright picture is mirrored vertically to show upright (tests/kit-model.test.mjs).
      flipY: true,
      area: {
        x: round((1 - ACTIVE.w / GLASS.w) / 2),
        y: round((1 - ACTIVE.h / GLASS.h) / 2),
        width: round(ACTIVE.w / GLASS.w),
        height: round(ACTIVE.h / GLASS.h),
      },
      background: '#080f13',
    },
    inputs,
    // The Kit model carries the official welcome animation as 225 planes over the display face (for the shop's Kit page);
    // the running firmware draws the screen instead.
    hide: ['official-screen-frame-*'],
    // The desktop app HachimiDock's local virtual device connection (same JSON Lines as over the CH343 USB serial port).
    hostLink: { port: 23340, path: '/virtual-device', protocol: 'JSON Lines' },
    mic: { sampleRate: 16000 },
  };
}
