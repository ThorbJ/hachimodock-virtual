#!/usr/bin/env python3
"""生成哈基米机的出厂资料，给浏览器版固件当"闪存里本来就有的内容"。

真机出厂时，上游 firmware/tools/build_factory_image.py 会把内置外观（西高地 H.264 动画）、29 个内置组件和
系统文件写进 SPIFFS 分区和 appearance0 原始分区。这里按同样的顺序调用它的三个函数（不改上游脚本）：

  1. build_default_appearance_tree  → SPIFFS 文件树（外观清单、音频、槽位标记）
  2. build_builtin_component_tree   → 同一棵树里加入内置组件（p4w*/p4b*/p4s* 和目录 p4-miniapps-0.json）
  3. build_raw_appearance_image     → appearance0 分区映像（8.5 MiB，H.264 原始流 + 头）

跳过的步骤只有"打成 SPIFFS 二进制映像 / 合并成整片闪存"——浏览器版直接把文件树预加载到 /spiffs。

用法：python3 -I make_factory_assets.py --firmware <上游 firmware 目录> --out <输出目录>
输出：<out>/spiffs/（文件树）、<out>/appearance0.bin、<out>/summary.json
"""
from __future__ import annotations

import argparse
import json
import shutil
import sys
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--firmware", required=True)
    parser.add_argument("--out", required=True)
    args = parser.parse_args()

    project_dir = Path(args.firmware).resolve()
    out = Path(args.out).resolve()
    work = out / "work"
    if work.exists():
        shutil.rmtree(work)
    work.mkdir(parents=True)

    sys.path.insert(0, str(project_dir / "tools"))
    import build_factory_image as factory  # 上游脚本，原样

    config = factory.load_factory_config(project_dir, None)
    appearance = factory.build_default_appearance_tree(project_dir, work, config)
    components = factory.build_builtin_component_tree(project_dir, config, appearance["tree"])
    raw_image, raw_offset, raw_size = factory.build_raw_appearance_image(project_dir, work, appearance)

    spiffs = out / "spiffs"
    if spiffs.exists():
        shutil.rmtree(spiffs)
    shutil.move(str(appearance["tree"]), str(spiffs))
    shutil.move(str(raw_image), str(out / "appearance0.bin"))
    shutil.rmtree(work)

    summary = {
        "appearance": {k: v for k, v in appearance.items() if k not in ("tree", "rawFiles", "logicalFiles")},
        "components": components,
        "appearance0": {"offset": hex(raw_offset), "size": raw_size},
        "spiffsFiles": len(list(spiffs.iterdir())),
    }
    (out / "summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"    外观 {appearance['families']} 段动画，组件 {components['count']} 个，SPIFFS 文件 {summary['spiffsFiles']} 个")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
