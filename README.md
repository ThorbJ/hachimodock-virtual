# hachimodock-virtual

HachimoDock ([ai-maker-lab/HachimoDock](https://github.com/ai-maker-lab/HachimoDock)) running its real firmware in the browser, on its 3D model, built on [esp32-virtual-hardware](https://github.com/ThorbJ/esp32-virtual-hardware).

中文：哈基米机（HachimoDock）的真固件在浏览器里运行。上游固件按固定提交原样编译，本仓库只放哈基米机专用的虚拟硬件、出厂资料生成和编译脚本。

**Unofficial.** This is not an official HachimoDock release and is not endorsed by its author. **非官方版本**：不是 HachimoDock 官方发布，也不代表作者认可。

## How it works

- The upstream firmware is compiled to WebAssembly as it is, from the commit pinned in [`upstream.lock.json`](upstream.lock.json); `build.mjs` fetches it into `.upstream/` (git-ignored). No upstream source is copied into or patched in this repository.
- Only the lowest layer, the code that drives the ESP32-P4's peripherals, is replaced: the shared virtual hardware of esp32-virtual-hardware ([v0.2.0](https://github.com/ThorbJ/esp32-virtual-hardware/tree/v0.2.0), pinned in `package.json`) and this device's layer in [`vhw/`](vhw/). Every replaced upstream file is listed below with its reason.
- The brain stays where it is with the real HachimoDock: the desktop app HachimiDock on your computer, reading your own coding agent. The virtual HachimoDock connects to it like a real one, over the app's local virtual device connection `ws://127.0.0.1:23340/virtual-device`, with the same JSON Lines as over the kit's USB serial port. Until the upstream app has that connection, use [ThorbJ/HachimoDock](https://github.com/ThorbJ/HachimoDock), a fork that adds it beside USB.

## Firmware version

| | |
|---|---|
| Upstream commit | [`65b49bf99f97a1af913b546eb511c1750ef0fdc8`](https://github.com/ai-maker-lab/HachimoDock/tree/65b49bf99f97a1af913b546eb511c1750ef0fdc8) |
| Firmware version | `0.7.103-p4-r181` (`PROJECT_VER` of `firmware/CMakeLists.txt`; build id `0.7.103-p4-r181+65b49bf99f97`) |
| Build | PlatformIO env `esp32_p4_evboard` (ESP32-P4 chip revision v1, ESP-IDF 5.5.1) |

The firmware tree at this commit is the same as the R181 build commit `6407092` and has not changed in the public repository since (checked up to `2642555`, 2026-11-17).

**This is not the newest HachimoDock firmware.** A HachimoDock is flashed by its owner: a new device with the official full flashing kit of the [latest release](https://github.com/ai-maker-lab/HachimoDock/releases/latest), later ones through the desktop app's 「固件升级」 (it writes the OTA images bundled in the installer). On 2026-11-17 that is release v0.1.232 with firmware **R273** (`0.7.103-p4-r273-wifi6`, WiFi6 board, ESP32-P4 v1) or **R272** (WiFi6 v3, Pico). Those are published as binaries only: the release notes say the source archives are the public baseline, the flashing kit's `package-manifest.json` says `"publicSourceIncluded": false`, and no public branch, tag or fork holds their source. This repository builds from source, so it builds **R181, the newest firmware whose source is public**. When upstream publishes a newer firmware source, the pin moves to it.

What the official firmware has since R181 (from the release notes of v0.1.217, v0.1.230 and v0.1.232), and this build does not:

- a system settings page on the device (volume, city, Wi-Fi pairing; long press SW3 or from the component centre);
- Wi-Fi: pairing with the computer on the local network, agent state, task bubbles and the done chime over Wi-Fi, switching the followed agent over Wi-Fi (a virtual device has no Wi-Fi either way);
- custom Bluetooth shortcut keys (WiFi6 v3 only);
- WebAssembly components (a WASM runtime, larger modules, offline component audio);
- a different set of built-in components: R273 has 27 (adds `inkline-gomoku`, `xiangqi`, `wasm-piano`, `wasm-2046`), R181 has 29 (with `hachimi-home`, `hachimi-garden`, `hachimi-weather`, `daily-almanac`, `upcoming-todos`, `hachimi-break`, which R273 no longer builds in; its 「想法与待办」 keeps notes and todos together);
- smaller fixes: USB audio recovery, USB transfer, reconnecting after an upgrade, the native 640×480 input mapping.

## Packages

`node build.mjs` makes one virtual device package (`*.vdpkg.tgz`, device description format 2 of esp32-virtual-hardware) for the Kit's default configuration and one per hardware-changing Option. Each package's `device.json` names its Kit and Options as the Project library thorb-projects names them (the Kit's slug; an Option as `<line slug>:<Thorb number>`) and nodes of the Kit's current Kit model.

| Package | Kit | Options | Hardware |
|---|---|---|---|
| `hachimodock-default` | `hachimodock-esp32p4-v2` | none (Kit default) | ESP32-P4-WIFI6-M board, 2.8-inch 480×640 MIPI-DSI touchscreen (GT911) |
| `hachimodock-screen-no-touch` | `hachimodock-esp32p4-v2` | `screen:T58458` | the same screen without touch: no touch controller on the I2C bus |

Both run the same firmware; only the virtual I2C bus differs (`vhw/src/i2c_bus.c`, `VHW_TOUCH_PANEL`). The firmware then finds no touch controller and tells the desktop app it has no touch, and the package declares no touch input.

On the Kit model, both put the picture on the face mesh of the node named `display` (under the screen part `screen`; `face.path [0]`, primitive 0), whose texture coordinates span the active area; the default configuration takes touches there too. A name survives Kit model rebuilds, an index path does not. The Kit model the node names refer to is pinned by sha256 in [`kit-model.json`](kit-model.json) (the Kit model the shop publishes for this Kit).

## Replaced upstream files

Upstream HachimoDock files that are not compiled, and why. Everything else of `firmware/main` (98 of the 101 sources in `main/CMakeLists.txt`) is compiled unchanged.

| Upstream file | Why | Replaced by |
|---|---|---|
| `firmware/main/pet_p4_boot_dma.c` | Reads and writes the AHB-DMA registers directly and registers a start-up hook (`ESP_SYSTEM_INIT_FN`) for diagnostics. | `vhw/src/excluded_units.c`: the same entry points, "nothing observed". |
| `firmware/main/pet_p4_usb_native.c` | The ESP32-P4's native USB device stack (TinyUSB vendor bulk) on the chip's USB PHY. | `vhw/src/excluded_units.c`: native USB reports "not supported", as with no native USB cable. The kit talks to the computer through the CH343 USB serial port (UART0), which works. |
| `firmware/main/pet_p4_usb_descriptors.c` | TinyUSB descriptor callbacks of that native USB stack. | Not needed without it. |
| `firmware/components/esp32_p4_wifi6_touch_lcd_4_3/esp32_p4_wifi6_touch_lcd_4_3.c` | The board support package: drives the MIPI-DSI bus, I2C, I2S, the backlight and the codecs. | `vhw/src/lcd_panel.c` (display, backlight), `vhw/src/i2c_bus.c` (I2C, touch), `vhw/src/audio_codec.c` (audio). Its header is used unchanged. |
| `firmware/components/esp_lcd_st7701/*.c` | The ST7701S panel driver: sends the panel's register sequence over MIPI-DSI. | `vhw/src/lcd_panel.c`: the screen is captured at the `esp_lcd` panel layer. |
| `firmware/components/esp_lvgl_adapter/` | Not used by this build (`BSP_CONFIG_NO_GRAPHIC_LIB`, as in upstream's env). | Nothing. |

At compile time, without changing any file:

- `firmware/main/pet_p4_miniapp.c`: some `goto`s jump over `PET_WIDGET_TRACE_SCOPE` timing variables that carry `__attribute__((cleanup))`. GCC accepts this, clang (Emscripten) refuses it. For this file only, `vhw/include/vhw_miniapp_trace_scope.h` is force-included and redefines that one macro without the cleanup; only the end record of that diagnostic timing is lost.
- `platformio.ini` `board_build.embed_files` are embedded with the same `_binary_*` symbols the ESP-IDF build makes; the version and build-id defines are computed as in upstream `firmware/CMakeLists.txt`.
- The factory content of the flash (SPIFFS tree and the built-in appearance partition) is generated by upstream's own `firmware/tools/build_factory_image.py` functions (`tools/make_factory_assets.py`) and preloaded into the module.

Libraries that are closed or in the chip's ROM, replaced by open-source code with the same interface:

| Upstream uses | Here | Why |
|---|---|---|
| `espressif/esp_h264` software decoder (prebuilt library) | [h264bsd](https://github.com/oneam/h264bsd) behind the same calls (`vhw/src/h264_dec.c`) | Only a prebuilt binary for the chip exists. |
| `espressif/esp-sr` (AEC, NS, VAD; prebuilt library) | `vhw/src/esp_sr_vhw.c`: echo cancellation and noise suppression are left to the browser's microphone; VAD by [libfvad](https://github.com/dpirch/libfvad) (WebRTC VAD) | Only a prebuilt binary for the chip exists. |
| miniz (`tinfl_*`) in the chip ROM | [miniz](https://github.com/richgel999/miniz) 3.0.2 source | No chip ROM in a browser. |
| ESP-IDF drivers (`esp_lcd`, I2C, UART, ADC, `esp_codec_dev`, partitions, SPIFFS, OTA) | `vhw/` and esp32-virtual-hardware | They drive the chip's peripherals. The virtual `esp_codec_dev` behaves as upstream's volume patch of it makes it behave. |

## Approximations

- **Screen**: the firmware's picture fills the display face of the Kit model (the screen part's active area, 4:3). The native panel is 480×640 portrait; the firmware draws landscape and writes it turned, and the display face's texture coordinates (`u` up the screen, `v` to the right) turn it back, so the package passes the native panel as it is (`rotateCW 0`).
- **Touch controller**: GT911 (the firmware also detects FT6336U and CST826; which one a given batch of the screen carries is not checked). ES7210 is not on the bus; the firmware then records through the ES8311.
- **Joystick**: pushing towards the screen is up and +X is right, as in upstream's comments; the solder orientation of a real stick's X/Y potentiometers is not checked. Buttons SW1/SW2/SW3 are the keycaps from left to right, as on the PCB silkscreen.
- **Time**: a virtual clock (the same inputs give the same frames). FreeRTOS priorities and core pinning have no effect; random numbers have a fixed seed.
- **Storage**: SPIFFS holds the factory content and returns to it at every power on; NVS is in memory (reloading the page is a power cycle and forgets settings); OTA is not available.
- **Chip**: the build reports ESP32-P4 revision v1.

## Build and test

Needs Node 22+, git, [Emscripten](https://emscripten.org) (`emcc`, tested 7.0.0) and python3.

```sh
npm install
node build.mjs --dev        # fetch the pinned upstream sources, build, pack into build/packages/ (--out=<dir>)
npm test                    # Node tests on the built packages, no browser (about 2 minutes)
```

Without `--dev` the build refuses uncommitted changes, because each package records the commit of this repository it was built from (`firmware.virtualDevice.commit`). Commit first, then build the packages you upload. Built firmware is not committed.

The tests drive each package's firmware through the virtual device interface only: the screen is not all black after power on; the same inputs give the same frames; buttons, joystick and touch change the picture as upstream's controls describe; the screen without touch ignores touches; an agent state sent over the computer byte stream changes the pet; the "done" chime plays; every package passes the device description checks of esp32-virtual-hardware against the pinned Kit model; and, through the shared three.js viewer code on that Kit model, the picture shows upright on the display face seen from the front and a touch at its top-left reaches the panel where the firmware draws its top-left. The tests download the Kit model once into `.cache/` (or use `HACHIMODOCK_KIT_GLB=<file>`); when the shop publishes a new one, update `kit-model.json`.

## License

The code in this repository is MIT ([LICENSE](LICENSE)).

The HachimoDock firmware it builds, and every build of it, stay under the HachimoDock Project License, which is not an open-source license. [LICENSE.HachimoDock](LICENSE.HachimoDock) is a copy of upstream's `LICENSE` at the pinned commit (the build checks that they are the same) and is shipped in every package as `licenses/LICENSE.HachimoDock`. The third-party libraries keep their own licenses (BSD-3-Clause, MIT, Apache-2.0; see `upstream.lock.json`).
