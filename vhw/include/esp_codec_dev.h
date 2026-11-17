/* esp_codec_dev（ES8311 放音 / ES8311·ES7210 录音）→ 接口的喇叭 / 麦克风通道（vhw/src/audio_codec.c）。
 * 喇叭帧送到 speaker 通道；麦克风帧来自 mic 通道，无外界输入时返回低幅噪声。 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct vhw_codec_dev* esp_codec_dev_handle_t;
typedef enum { ESP_CODEC_DEV_TYPE_NONE = 0, ESP_CODEC_DEV_TYPE_IN = 1, ESP_CODEC_DEV_TYPE_OUT = 2, ESP_CODEC_DEV_TYPE_IN_OUT = 3 } esp_codec_dev_type_t;
typedef struct {
  uint8_t bits_per_sample;
  uint8_t channel;
  uint16_t channel_mask;
  uint32_t sample_rate;
  int mclk_multiple;
} esp_codec_dev_sample_info_t;
typedef struct { float pa_voltage; float codec_dac_voltage; float pa_gain; } esp_codec_dev_hw_gain_t;
typedef struct { int vol; float db_value; } esp_codec_dev_vol_map_t;
typedef struct { esp_codec_dev_vol_map_t min_vol; esp_codec_dev_vol_map_t max_vol; } esp_codec_dev_vol_range_t;
#define ESP_CODEC_DEV_OK 0
#define ESP_CODEC_DEV_DRV_ERR (-1)
#define ESP_CODEC_DEV_INVALID_ARG (-2)
#define ESP_CODEC_DEV_NOT_SUPPORT (-3)
#define ESP_CODEC_DEV_NOT_FOUND (-4)
#define ESP_CODEC_DEV_WRONG_STATE (-5)
#define ESP_CODEC_DEV_WRITE_FAIL (-6)
#define ESP_CODEC_DEV_READ_FAIL (-7)
int esp_codec_dev_open(esp_codec_dev_handle_t dev, esp_codec_dev_sample_info_t* fs);
int esp_codec_dev_close(esp_codec_dev_handle_t dev);
int esp_codec_dev_read(esp_codec_dev_handle_t dev, void* data, int len);
int esp_codec_dev_write(esp_codec_dev_handle_t dev, void* data, int len);
int esp_codec_dev_set_out_vol(esp_codec_dev_handle_t dev, int volume);
int esp_codec_dev_get_out_vol(esp_codec_dev_handle_t dev, int* volume);
int esp_codec_dev_set_out_mute(esp_codec_dev_handle_t dev, bool mute);
int esp_codec_dev_get_out_mute(esp_codec_dev_handle_t dev, bool* muted);
int esp_codec_dev_set_in_gain(esp_codec_dev_handle_t dev, float db_value);
int esp_codec_dev_set_in_mute(esp_codec_dev_handle_t dev, bool mute);
void esp_codec_dev_delete(esp_codec_dev_handle_t dev);
float esp_codec_dev_col_calc_hw_gain(esp_codec_dev_hw_gain_t* hw_gain);
int esp_codec_dev_vol_calc_reg(const esp_codec_dev_vol_range_t* vol_range, float db);
#ifdef __cplusplus
}
#endif
