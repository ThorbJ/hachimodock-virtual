/* esp_lcd 面板 IO：这里只有触摸控制器用的 I2C IO（GT911 / FT6336U / CST826 寄存器读）。 */
#pragma once
#include "esp_lcd_types.h"
#include "driver/i2c_master.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef void* esp_lcd_i2c_bus_handle_t;
typedef struct {
  uint32_t dev_addr;
  void* on_color_trans_done;
  void* user_ctx;
  size_t control_phase_bytes;
  unsigned int dc_bit_offset;
  int lcd_cmd_bits;
  int lcd_param_bits;
  uint32_t scl_speed_hz;
  struct { unsigned int dc_low_on_data : 1; unsigned int disable_control_phase : 1; } flags;
} esp_lcd_panel_io_i2c_config_t;
esp_err_t esp_lcd_new_panel_io_i2c_v2(i2c_master_bus_handle_t bus, const esp_lcd_panel_io_i2c_config_t* cfg, esp_lcd_panel_io_handle_t* ret_io);
#define esp_lcd_new_panel_io_i2c(bus, cfg, ret) esp_lcd_new_panel_io_i2c_v2((i2c_master_bus_handle_t)(bus), (cfg), (ret))
esp_err_t esp_lcd_panel_io_rx_param(esp_lcd_panel_io_handle_t io, int lcd_cmd, void* param, size_t param_size);
esp_err_t esp_lcd_panel_io_tx_param(esp_lcd_panel_io_handle_t io, int lcd_cmd, const void* param, size_t param_size);
esp_err_t esp_lcd_panel_io_del(esp_lcd_panel_io_handle_t io);
#ifdef __cplusplus
}
#endif
