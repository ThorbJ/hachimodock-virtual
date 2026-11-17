/*
 * 屏幕：ST7701S 480×640 MIPI-DSI 面板，在 esp_lcd 面板绘制这一层截取。
 *
 * 上游 BSP（components/esp32_p4_wifi6_touch_lcd_4_3）初始化 DSI 总线和 ST7701S 寄存器序列；这里的 bsp_display_new
 * 直接给出一个"已初始化"的 DPI 面板。esp_lcd_panel_draw_bitmap 把 RGB565 像素写进面板帧缓冲（面板原生方向，
 * 480 列 × 640 行），然后递增接口的屏幕帧序号；刷新完成回调立即触发（固件在每次绘制后等它）。
 * 背光：BSP 的背光开关和 GPIO26 电平都记到接口的 screen_on 字。
 */
#include <stdlib.h>
#include <string.h>

#include "bsp/display.h"
#include "bsp/esp32_p4_wifi6_touch_lcd_4_3.h"
#include "driver/gpio.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "vdev_io.h"

#define PANEL_W BSP_LCD_H_RES
#define PANEL_H BSP_LCD_V_RES

struct esp_lcd_panel_t {
  uint16_t* fb;
  esp_lcd_dpi_panel_general_cb_t on_refresh_done;
  esp_lcd_dpi_panel_general_cb_t on_color_trans_done;
  void* user_ctx;
  bool on;
};

static struct esp_lcd_panel_t s_panel;
static uint16_t s_framebuffer[PANEL_W * PANEL_H];
static int s_brightness = 100;

static void set_screen_on(bool on) { __atomic_store_n(&vdev_io()->screen_on, on ? 1u : 0u, __ATOMIC_RELEASE); }

/* GPIO26 = 背光（上游 pet_p4_lcd.c 也直接拉这个脚） */
void vhw_lcd_on_gpio(int gpio, int level) {
  if (gpio == BSP_LCD_BACKLIGHT) set_screen_on(level != 0);
}

esp_err_t bsp_display_new(const bsp_display_config_t* config, esp_lcd_panel_handle_t* ret_panel, esp_lcd_panel_io_handle_t* ret_io) {
  (void)config;
  if (!s_panel.fb) {
    s_panel.fb = s_framebuffer;
    memset(s_framebuffer, 0, sizeof s_framebuffer);
    vdev_screen_configure(s_framebuffer, PANEL_W, PANEL_H);
  }
  s_panel.on = true;
  if (ret_panel) *ret_panel = &s_panel;
  if (ret_io) *ret_io = NULL;
  return ESP_OK;
}

esp_err_t bsp_display_new_with_handles(const bsp_display_config_t* config, bsp_lcd_handles_t* ret) {
  esp_lcd_panel_handle_t panel;
  esp_err_t err = bsp_display_new(config, &panel, NULL);
  if (ret) {
    memset(ret, 0, sizeof *ret);
    ret->panel = panel;
    ret->control = panel;
  }
  return err;
}

esp_err_t bsp_display_brightness_init(void) { return ESP_OK; }
esp_err_t bsp_display_brightness_set(int percent) {
  s_brightness = percent < 0 ? 0 : percent > 100 ? 100 : percent;
  set_screen_on(s_brightness > 0);
  return ESP_OK;
}
int bsp_display_brightness_get(void) { return s_brightness; }
esp_err_t bsp_display_backlight_on(void) { return bsp_display_brightness_set(100); }
esp_err_t bsp_display_backlight_off(void) { return bsp_display_brightness_set(0); }

esp_err_t esp_lcd_dpi_panel_register_event_callbacks(esp_lcd_panel_handle_t panel, const esp_lcd_dpi_panel_event_callbacks_t* cbs, void* user_ctx) {
  if (!panel || !cbs) return ESP_ERR_INVALID_ARG;
  panel->on_refresh_done = cbs->on_refresh_done;
  panel->on_color_trans_done = cbs->on_color_trans_done;
  panel->user_ctx = user_ctx;
  return ESP_OK;
}

esp_err_t esp_lcd_dpi_panel_set_pattern(esp_lcd_panel_handle_t panel, mipi_dsi_pattern_type_t pattern) {
  if (!panel) return ESP_ERR_INVALID_ARG;
  if (pattern == MIPI_DSI_PATTERN_BAR_VERTICAL) {
    static const uint16_t bars[8] = {0xffff, 0xffe0, 0x07ff, 0x07e0, 0xf81f, 0xf800, 0x001f, 0x0000};
    for (int y = 0; y < PANEL_H; y++)
      for (int x = 0; x < PANEL_W; x++) panel->fb[y * PANEL_W + x] = bars[x * 8 / PANEL_W];
    vdev_screen_touch();
  }
  return ESP_OK;
}

esp_err_t esp_lcd_dpi_panel_get_frame_buffer(esp_lcd_panel_handle_t panel, uint32_t fb_num, void** fb0, ...) {
  if (!panel || fb_num != 1 || !fb0) return ESP_ERR_INVALID_ARG;
  *fb0 = panel->fb;
  return ESP_OK;
}

esp_err_t esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t panel, int x0, int y0, int x1, int y1, const void* data) {
  if (!panel || !data || x0 < 0 || y0 < 0 || x1 > PANEL_W || y1 > PANEL_H || x1 <= x0 || y1 <= y0) return ESP_ERR_INVALID_ARG;
  const uint16_t* src = data;
  const int w = x1 - x0;
  vdev_screen_wait_consumed(1000); /* 上一帧被接口取走后再改像素：不丢帧、不撕裂 */
  for (int y = y0; y < y1; y++) memcpy(&panel->fb[y * PANEL_W + x0], src + (size_t)(y - y0) * w, (size_t)w * 2);
  vdev_screen_touch();
  if (panel->on_color_trans_done) panel->on_color_trans_done(panel, NULL, panel->user_ctx);
  if (panel->on_refresh_done) panel->on_refresh_done(panel, NULL, panel->user_ctx);
  return ESP_OK;
}

esp_err_t esp_lcd_panel_reset(esp_lcd_panel_handle_t p) { return p ? ESP_OK : ESP_ERR_INVALID_ARG; }
esp_err_t esp_lcd_panel_init(esp_lcd_panel_handle_t p) { return p ? ESP_OK : ESP_ERR_INVALID_ARG; }
esp_err_t esp_lcd_panel_del(esp_lcd_panel_handle_t p) { (void)p; return ESP_OK; }
esp_err_t esp_lcd_panel_mirror(esp_lcd_panel_handle_t p, bool mx, bool my) { (void)p; (void)mx; (void)my; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_lcd_panel_swap_xy(esp_lcd_panel_handle_t p, bool s) { (void)p; (void)s; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_lcd_panel_set_gap(esp_lcd_panel_handle_t p, int x, int y) { (void)p; (void)x; (void)y; return ESP_OK; }
esp_err_t esp_lcd_panel_invert_color(esp_lcd_panel_handle_t p, bool i) { (void)p; (void)i; return ESP_OK; }
esp_err_t esp_lcd_panel_disp_on_off(esp_lcd_panel_handle_t p, bool on) { if (p) p->on = on; return ESP_OK; }
esp_err_t esp_lcd_panel_disp_sleep(esp_lcd_panel_handle_t p, bool s) { (void)p; (void)s; return ESP_OK; }

/* PPA / 硬件 JPEG：没有这两块硬件 → 上游自带的 CPU 旋转与 TJPGD 回退路径 */
#include "driver/jpeg_decode.h"
#include "driver/ppa.h"
esp_err_t ppa_register_client(const ppa_client_config_t* cfg, ppa_client_handle_t* ret) { (void)cfg; if (ret) *ret = NULL; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t ppa_unregister_client(ppa_client_handle_t c) { (void)c; return ESP_OK; }
esp_err_t ppa_client_register_event_callbacks(ppa_client_handle_t c, const ppa_event_callbacks_t* cbs) { (void)c; (void)cbs; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t ppa_do_scale_rotate_mirror(ppa_client_handle_t c, const ppa_srm_oper_config_t* cfg) { (void)c; (void)cfg; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t jpeg_new_decoder_engine(const jpeg_decode_engine_cfg_t* cfg, jpeg_decoder_handle_t* ret) { (void)cfg; if (ret) *ret = NULL; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t jpeg_del_decoder_engine(jpeg_decoder_handle_t h) { (void)h; return ESP_OK; }
esp_err_t jpeg_decoder_get_info(const uint8_t* b, uint32_t n, jpeg_decode_picture_info_t* i) { (void)b; (void)n; (void)i; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t jpeg_decoder_process(jpeg_decoder_handle_t h, const jpeg_decode_cfg_t* c, const uint8_t* s, uint32_t n, uint8_t* o, uint32_t on, uint32_t* os) {
  (void)h; (void)c; (void)s; (void)n; (void)o; (void)on; (void)os;
  return ESP_ERR_NOT_SUPPORTED;
}
void* jpeg_alloc_decoder_mem(size_t size, const jpeg_decode_memory_alloc_cfg_t* cfg, size_t* allocated) {
  (void)cfg;
  void* p = NULL;
  size = (size + 63) & ~(size_t)63;
  if (posix_memalign(&p, 64, size) != 0) return NULL;
  if (allocated) *allocated = size;
  return p;
}
