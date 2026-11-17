/* esp_h264 1.3.6 解码接口（闭源预编译库）→ 开源 h264bsd 实现（vhw/src/h264_dec.c），保持原来的同步调用方式：
 * 每次 esp_h264_dec_process 吃掉一个 NAL 单元（input.consume），解完一帧时 output 给出 I420 画面。 */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
  ESP_H264_ERR_OK = 0,
  ESP_H264_ERR_FAIL = -1,
  ESP_H264_ERR_ARG = -2,
  ESP_H264_ERR_MEM = -3,
  ESP_H264_ERR_UNSUPPORTED = -4,
  ESP_H264_ERR_TIMEOUT = -5,
  ESP_H264_ERR_OVERFLOW = -6,
} esp_h264_err_t;
typedef enum {
  ESP_H264_RAW_FMT_YUV422 = 0,
  ESP_H264_RAW_FMT_I420 = 1,
  ESP_H264_RAW_FMT_O_UYY_E_VYY = 2,
} esp_h264_raw_format_t;
typedef enum { ESP_H264_FRAME_TYPE_INVALID = -1, ESP_H264_FRAME_TYPE_IDR = 0, ESP_H264_FRAME_TYPE_I = 1, ESP_H264_FRAME_TYPE_P = 2 } esp_h264_frame_type_t;
typedef struct { uint8_t* buffer; uint32_t len; } esp_h264_pkt_t;
typedef struct {
  esp_h264_pkt_t raw_data;
  uint32_t dts;
  uint32_t pts;
  uint32_t consume;
} esp_h264_dec_in_frame_t;
typedef struct {
  esp_h264_frame_type_t frame_type;
  uint32_t dts;
  uint32_t pts;
  uint8_t* outbuf;
  uint32_t out_size;
} esp_h264_dec_out_frame_t;
typedef struct { uint16_t width; uint16_t height; } esp_h264_resolution_t;
typedef struct { esp_h264_resolution_t res; uint8_t fps; } esp_h264_dec_param_t;
typedef struct esp_h264_dec_t* esp_h264_dec_handle_t;
esp_h264_err_t esp_h264_dec_open(esp_h264_dec_handle_t dec);
esp_h264_err_t esp_h264_dec_process(esp_h264_dec_handle_t dec, esp_h264_dec_in_frame_t* in_frame, esp_h264_dec_out_frame_t* out_frame);
esp_h264_err_t esp_h264_dec_close(esp_h264_dec_handle_t dec);
esp_h264_err_t esp_h264_dec_del(esp_h264_dec_handle_t dec);
#ifdef __cplusplus
}
#endif
