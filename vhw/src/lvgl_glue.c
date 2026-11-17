/*
 * LVGL 9.4.0 字体模块用到的两个绘图缓冲小函数（原在 src/draw/lv_draw_buf.c，那个文件要拖进整个 LVGL 运行时 lv_global）。
 * 固件不跑 LVGL 界面（BSP_CONFIG_NO_GRAPHIC_LIB=1），只取字形信息；这里按 lv_draw_buf.c 默认处理器的行为给出：
 * 行跨度 = 按像素位数取整到字节，再按 LV_DRAW_BUF_STRIDE_ALIGN 对齐；没有 GPU 缓存，刷新缓存为空操作。
 */
#include "lvgl.h"

uint32_t lv_draw_buf_width_to_stride(uint32_t w, lv_color_format_t cf) {
  const uint32_t bpp = lv_color_format_get_bpp(cf);
  const uint32_t stride = (w * bpp + 7) >> 3;
  return LV_ROUND_UP(stride, LV_DRAW_BUF_STRIDE_ALIGN);
}

void lv_draw_buf_flush_cache(const lv_draw_buf_t* draw_buf, const lv_area_t* area) {
  (void)draw_buf;
  (void)area;
}
