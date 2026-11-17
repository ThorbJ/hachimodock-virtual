/* MIPI-DSI DPI 面板：刷新完成回调（每次绘制后立即触发）、测试图案。 */
#pragma once
#include "esp_lcd_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
  MIPI_DSI_PATTERN_NONE = 0,
  MIPI_DSI_PATTERN_BAR_VERTICAL,
  MIPI_DSI_PATTERN_BAR_HORIZONTAL,
  MIPI_DSI_PATTERN_BER_VERTICAL,
} mipi_dsi_pattern_type_t;
typedef struct { void* reserved; } esp_lcd_dpi_panel_event_data_t;
typedef bool (*esp_lcd_dpi_panel_general_cb_t)(esp_lcd_panel_handle_t panel, esp_lcd_dpi_panel_event_data_t* edata, void* user_ctx);
typedef struct {
  esp_lcd_dpi_panel_general_cb_t on_color_trans_done;
  esp_lcd_dpi_panel_general_cb_t on_refresh_done;
} esp_lcd_dpi_panel_event_callbacks_t;
esp_err_t esp_lcd_dpi_panel_register_event_callbacks(esp_lcd_panel_handle_t panel, const esp_lcd_dpi_panel_event_callbacks_t* cbs, void* user_ctx);
esp_err_t esp_lcd_dpi_panel_set_pattern(esp_lcd_panel_handle_t panel, mipi_dsi_pattern_type_t pattern);
esp_err_t esp_lcd_dpi_panel_get_frame_buffer(esp_lcd_panel_handle_t panel, uint32_t fb_num, void** fb0, ...);
#ifdef __cplusplus
}
#endif
