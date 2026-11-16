# hachimodock-virtual

HachimoDock ([ai-maker-lab/HachimoDock](https://github.com/ai-maker-lab/HachimoDock)) running its real firmware in the browser, on its 3D model, built on [esp32-virtual-hardware](https://github.com/ThorbJ/esp32-virtual-hardware).

中文：哈基米机（HachimoDock）的真固件在浏览器里运行。上游固件按固定提交原样编译，本仓库只放哈基米机专用的虚拟硬件和编译脚本。非官方版本。

## How it works

- The upstream firmware is built as it is, from a pinned commit (`65b49bf99f97a1af913b546eb511c1750ef0fdc8`, firmware 0.7.103-p4-r181, ESP32-P4); it is fetched by the build, not copied here.
- Device layer: ST7701S 480×640 MIPI-DSI screen (captured at the `esp_lcd` panel), GT911 touch, ES8311 / ES7210 audio codecs, three buttons and the joystick, H.264 animations through an open-source decoder, a stand-in for ESP-SR.
- The brain stays where it is with the real HachimoDock: the upstream desktop app HachimiDock on your computer, reading your own coding agent. The virtual HachimoDock connects to it like a real one. Until the upstream app accepts a virtual device connection, use [ThorbJ/HachimoDock](https://github.com/ThorbJ/HachimoDock), a fork that adds a local WebSocket transport beside USB.

## License

The code in this repository is MIT. The HachimoDock firmware it builds, and every build of it, stay under the [HachimoDock Project License](https://github.com/ai-maker-lab/HachimoDock/blob/main/LICENSE), which is not an open-source license. This is not an official HachimoDock release.
