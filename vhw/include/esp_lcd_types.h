/* esp_lcd 公共类型。面板 / IO 句柄在虚拟硬件里是 vhw/src/lcd_panel.c 的结构。 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct esp_lcd_panel_t* esp_lcd_panel_handle_t;
typedef struct esp_lcd_panel_io_t* esp_lcd_panel_io_handle_t;
typedef struct esp_lcd_dsi_bus_t* esp_lcd_dsi_bus_handle_t;
typedef enum { LCD_RGB_ELEMENT_ORDER_RGB = 0, LCD_RGB_ELEMENT_ORDER_BGR = 1 } lcd_rgb_element_order_t;
typedef lcd_rgb_element_order_t lcd_color_rgb_endian_t;
typedef enum { LCD_RGB_DATA_ENDIAN_BIG = 0, LCD_RGB_DATA_ENDIAN_LITTLE } lcd_rgb_data_endian_t;
typedef enum { LCD_COLOR_SPACE_RGB = 0, LCD_COLOR_SPACE_BGR } lcd_color_space_t;
#define ESP_LCD_COLOR_SPACE_RGB LCD_COLOR_SPACE_RGB
#define ESP_LCD_COLOR_SPACE_BGR LCD_COLOR_SPACE_BGR
typedef enum {
  LCD_COLOR_PIXEL_FORMAT_RGB565 = 16,
  LCD_COLOR_PIXEL_FORMAT_RGB666 = 18,
  LCD_COLOR_PIXEL_FORMAT_RGB888 = 24,
} lcd_color_rgb_pixel_format_t;
typedef enum { LCD_COLOR_FMT_RGB565 = 1, LCD_COLOR_FMT_RGB666, LCD_COLOR_FMT_RGB888 } lcd_color_format_t;
typedef struct { uint32_t clock_speed_hz; } esp_lcd_video_timing_t;
#ifdef __cplusplus
}
#endif
