/* esp_lcd_touch（GT911）：触摸点来自接口的触摸通道（vhw/src/touch_gt911.c）。坐标为面板原生 480×640。 */
#pragma once
#include "esp_lcd_panel_io.h"
#include "soc/gpio_num.h"
#ifdef __cplusplus
extern "C" {
#endif
#define CONFIG_ESP_LCD_TOUCH_MAX_POINTS 5
typedef struct esp_lcd_touch_s* esp_lcd_touch_handle_t;
typedef struct {
  uint16_t x_max;
  uint16_t y_max;
  gpio_num_t rst_gpio_num;
  gpio_num_t int_gpio_num;
  struct { unsigned int reset : 1; unsigned int interrupt : 1; } levels;
  struct { unsigned int swap_xy : 1; unsigned int mirror_x : 1; unsigned int mirror_y : 1; } flags;
  void (*process_coordinates)(esp_lcd_touch_handle_t tp, uint16_t* x, uint16_t* y, uint16_t* strength, uint8_t* point_num, uint8_t max_point_num);
  void (*interrupt_callback)(esp_lcd_touch_handle_t tp);
  void* user_data;
  void* driver_data;
} esp_lcd_touch_config_t;
typedef struct {
  uint16_t x;
  uint16_t y;
  uint16_t strength;
  uint8_t track_id;
} esp_lcd_touch_point_data_t;
esp_err_t esp_lcd_touch_read_data(esp_lcd_touch_handle_t tp);
esp_err_t esp_lcd_touch_get_data(esp_lcd_touch_handle_t tp, esp_lcd_touch_point_data_t* data, uint8_t* point_cnt, uint8_t max_point_cnt);
bool esp_lcd_touch_get_coordinates(esp_lcd_touch_handle_t tp, uint16_t* x, uint16_t* y, uint16_t* strength, uint8_t* point_num, uint8_t max_point_num);
esp_err_t esp_lcd_touch_del(esp_lcd_touch_handle_t tp);
#ifdef __cplusplus
}
#endif
