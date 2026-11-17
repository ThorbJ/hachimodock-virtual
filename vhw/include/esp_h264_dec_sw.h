/* esp_h264 软件解码器的创建入口（同 esp_h264 1.3.6 公开头文件）。 */
#pragma once
#include "esp_h264_dec.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { esp_h264_raw_format_t pic_type; } esp_h264_dec_cfg_sw_t;
esp_h264_err_t esp_h264_dec_sw_new(const esp_h264_dec_cfg_sw_t* cfg, esp_h264_dec_handle_t* out_dec);
#ifdef __cplusplus
}
#endif
