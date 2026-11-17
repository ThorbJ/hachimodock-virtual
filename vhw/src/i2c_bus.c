/*
 * 共享 I2C 总线（SDA=GPIO7 / SCL=GPIO8）：BSP 扫描和触摸探测会看到的器件。
 *   0x5D  GT911 触摸控制器（套件 2.8 寸触摸屏；上游 hello 示例里 touch.controller = "GT911"）
 *   0x18  ES8311 音频编解码（放音 + 录音；上游 pet_p4_audio.c 先探测它）
 * ES7210（0x40，可选的独立录音 ADC）不在：WIFI6 主板是否带它待核实，固件没有它时用 ES8311 双工。
 * ES8311 的音量寄存器读写落在一张 256 字节的寄存器表上（上游 pet_p4_audio_volume.c 会回读校验）。
 */
#include <stdlib.h>
#include <string.h>

#include "bsp/esp32_p4_wifi6_touch_lcd_4_3.h"
#include "driver/i2c_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_touch_gt911.h"

#define ADDR_GT911 0x5D
#define ADDR_ES8311 0x18

struct vhw_i2c_bus { int port; };
struct vhw_i2c_dev { uint16_t addr; };

static struct vhw_i2c_bus s_bus = {1};
static bool s_bus_ready;
uint8_t vhw_es8311_regs[256]; /* audio_codec.c 写音量 / 静音寄存器 */
#define s_es8311_regs vhw_es8311_regs

/* VHW_TOUCH_PANEL=0: the screen without touch (no touch controller on the bus); the firmware finds none and runs without touch. */
#ifndef VHW_TOUCH_PANEL
#define VHW_TOUCH_PANEL 1
#endif

static bool present(uint16_t addr) { return (VHW_TOUCH_PANEL && addr == ADDR_GT911) || addr == ADDR_ES8311; }

esp_err_t bsp_i2c_init(void) { s_bus_ready = true; return ESP_OK; }
esp_err_t bsp_i2c_deinit(void) { s_bus_ready = false; return ESP_OK; }
i2c_master_bus_handle_t bsp_i2c_get_handle(void) { return s_bus_ready ? &s_bus : NULL; }

esp_err_t i2c_new_master_bus(const i2c_master_bus_config_t* cfg, i2c_master_bus_handle_t* ret) {
  (void)cfg;
  s_bus_ready = true;
  if (ret) *ret = &s_bus;
  return ESP_OK;
}
esp_err_t i2c_del_master_bus(i2c_master_bus_handle_t bus) { (void)bus; return ESP_OK; }

esp_err_t i2c_master_probe(i2c_master_bus_handle_t bus, uint16_t address, int timeout_ms) {
  (void)timeout_ms;
  if (!bus) return ESP_ERR_INVALID_ARG;
  return present(address) ? ESP_OK : ESP_ERR_NOT_FOUND;
}

esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t bus, const i2c_device_config_t* cfg, i2c_master_dev_handle_t* ret) {
  if (!bus || !cfg || !ret) return ESP_ERR_INVALID_ARG;
  struct vhw_i2c_dev* d = calloc(1, sizeof *d);
  if (!d) return ESP_ERR_NO_MEM;
  d->addr = cfg->device_address;
  *ret = d;
  return ESP_OK;
}
esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t dev) { free(dev); return ESP_OK; }

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t dev, const uint8_t* buf, size_t len, int timeout_ms) {
  (void)timeout_ms;
  if (!dev || !present(dev->addr)) return ESP_ERR_NOT_FOUND;
  if (dev->addr == ADDR_ES8311 && len >= 2) s_es8311_regs[buf[0]] = buf[1];
  return ESP_OK;
}
esp_err_t i2c_master_receive(i2c_master_dev_handle_t dev, uint8_t* buf, size_t len, int timeout_ms) {
  (void)timeout_ms;
  if (!dev || !present(dev->addr)) return ESP_ERR_NOT_FOUND;
  memset(buf, 0, len);
  return ESP_OK;
}
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t dev, const uint8_t* w, size_t wl, uint8_t* r, size_t rl, int timeout_ms) {
  (void)timeout_ms;
  if (!dev || !present(dev->addr)) return ESP_ERR_NOT_FOUND;
  if (dev->addr == ADDR_ES8311 && wl >= 1) {
    for (size_t i = 0; i < rl; i++) r[i] = s_es8311_regs[(uint8_t)(w[0] + i)];
  } else {
    memset(r, 0, rl);
  }
  return ESP_OK;
}

/* ---------- 触摸控制器的面板 IO（I2C） ---------- */

struct esp_lcd_panel_io_t { uint32_t addr; };

esp_err_t esp_lcd_new_panel_io_i2c_v2(i2c_master_bus_handle_t bus, const esp_lcd_panel_io_i2c_config_t* cfg, esp_lcd_panel_io_handle_t* ret) {
  if (!bus || !cfg || !ret) return ESP_ERR_INVALID_ARG;
  if (!present((uint16_t)cfg->dev_addr)) return ESP_ERR_NOT_FOUND;
  struct esp_lcd_panel_io_t* io = calloc(1, sizeof *io);
  if (!io) return ESP_ERR_NO_MEM;
  io->addr = cfg->dev_addr;
  *ret = io;
  return ESP_OK;
}
esp_err_t esp_lcd_panel_io_rx_param(esp_lcd_panel_io_handle_t io, int cmd, void* param, size_t size) {
  (void)cmd;
  if (!io) return ESP_ERR_INVALID_ARG;
  memset(param, 0, size);
  return ESP_OK;
}
esp_err_t esp_lcd_panel_io_tx_param(esp_lcd_panel_io_handle_t io, int cmd, const void* param, size_t size) {
  (void)cmd; (void)param; (void)size;
  return io ? ESP_OK : ESP_ERR_INVALID_ARG;
}
esp_err_t esp_lcd_panel_io_del(esp_lcd_panel_io_handle_t io) { free(io); return ESP_OK; }

/* ---------- GT911：触点来自接口（input.c） ---------- */

bool vhw_touch_current(int* x, int* y);

struct esp_lcd_touch_s {
  esp_lcd_touch_config_t cfg;
  bool down;
  uint16_t x, y;
};

esp_err_t esp_lcd_touch_new_i2c_gt911(esp_lcd_panel_io_handle_t io, const esp_lcd_touch_config_t* config, esp_lcd_touch_handle_t* out) {
  if (!io || !config || !out) return ESP_ERR_INVALID_ARG;
  struct esp_lcd_touch_s* tp = calloc(1, sizeof *tp);
  if (!tp) return ESP_ERR_NO_MEM;
  tp->cfg = *config;
  *out = tp;
  return ESP_OK;
}

esp_err_t esp_lcd_touch_read_data(esp_lcd_touch_handle_t tp) {
  if (!tp) return ESP_ERR_INVALID_ARG;
  int x = 0, y = 0;
  tp->down = vhw_touch_current(&x, &y);
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x >= tp->cfg.x_max) x = tp->cfg.x_max - 1;
  if (y >= tp->cfg.y_max) y = tp->cfg.y_max - 1;
  tp->x = (uint16_t)x;
  tp->y = (uint16_t)y;
  return ESP_OK;
}

esp_err_t esp_lcd_touch_get_data(esp_lcd_touch_handle_t tp, esp_lcd_touch_point_data_t* data, uint8_t* cnt, uint8_t max) {
  if (!tp || !data || !cnt) return ESP_ERR_INVALID_ARG;
  *cnt = 0;
  if (tp->down && max > 0) {
    data[0] = (esp_lcd_touch_point_data_t){.x = tp->x, .y = tp->y, .strength = 100, .track_id = 0};
    *cnt = 1;
  }
  return ESP_OK;
}

bool esp_lcd_touch_get_coordinates(esp_lcd_touch_handle_t tp, uint16_t* x, uint16_t* y, uint16_t* s, uint8_t* n, uint8_t max) {
  esp_lcd_touch_point_data_t p;
  uint8_t cnt = 0;
  if (esp_lcd_touch_get_data(tp, &p, &cnt, 1) != ESP_OK || !cnt || !max) { if (n) *n = 0; return false; }
  *x = p.x; *y = p.y; if (s) *s = p.strength; *n = 1;
  return true;
}

esp_err_t esp_lcd_touch_del(esp_lcd_touch_handle_t tp) { free(tp); return ESP_OK; }
