/* P4 像素处理加速器（PPA）：浏览器里没有这块硬件，注册客户端返回 ESP_ERR_NOT_SUPPORTED，
 * 固件按上游自带的回退路径用 CPU 旋转 / 缩放（pet_p4_renderer.c "using CPU fallback"）。 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct ppa_client_t* ppa_client_handle_t;
typedef enum { PPA_OPERATION_SRM = 0, PPA_OPERATION_BLEND, PPA_OPERATION_FILL, PPA_OPERATION_INVALID } ppa_operation_t;
typedef enum { PPA_DATA_BURST_LENGTH_8 = 0, PPA_DATA_BURST_LENGTH_16, PPA_DATA_BURST_LENGTH_32, PPA_DATA_BURST_LENGTH_64, PPA_DATA_BURST_LENGTH_128 } ppa_data_burst_length_t;
typedef enum { PPA_TRANS_MODE_BLOCKING = 0, PPA_TRANS_MODE_NON_BLOCKING } ppa_trans_mode_t;
typedef enum { PPA_SRM_ROTATION_ANGLE_0 = 0, PPA_SRM_ROTATION_ANGLE_90, PPA_SRM_ROTATION_ANGLE_180, PPA_SRM_ROTATION_ANGLE_270 } ppa_srm_rotation_angle_t;
typedef enum { PPA_SRM_COLOR_MODE_ARGB8888 = 0, PPA_SRM_COLOR_MODE_RGB888, PPA_SRM_COLOR_MODE_RGB565, PPA_SRM_COLOR_MODE_YUV420 = 8, PPA_SRM_COLOR_MODE_YUV444 = 9 } ppa_srm_color_mode_t;
typedef enum { PPA_COLOR_RANGE_LIMIT = 0, PPA_COLOR_RANGE_FULL } ppa_color_range_t;
typedef enum { PPA_COLOR_CONV_STD_RGB_YUV_BT601 = 0, PPA_COLOR_CONV_STD_RGB_YUV_BT709 } ppa_color_conv_std_rgb_yuv_t;
typedef struct {
  ppa_operation_t oper_type;
  uint32_t max_pending_trans_num;
  ppa_data_burst_length_t data_burst_length;
} ppa_client_config_t;
typedef struct { void* reserved; } ppa_event_data_t;
typedef bool (*ppa_event_callback_t)(ppa_client_handle_t client, ppa_event_data_t* event_data, void* user_data);
typedef struct { ppa_event_callback_t on_trans_done; } ppa_event_callbacks_t;
typedef struct {
  const void* buffer;
  uint32_t pic_w;
  uint32_t pic_h;
  uint32_t block_w;
  uint32_t block_h;
  uint32_t block_offset_x;
  uint32_t block_offset_y;
  ppa_srm_color_mode_t srm_cm;
  ppa_color_range_t yuv_range;
  ppa_color_conv_std_rgb_yuv_t yuv_std;
} ppa_in_pic_blk_config_t;
typedef struct {
  void* buffer;
  uint32_t buffer_size;
  uint32_t pic_w;
  uint32_t pic_h;
  uint32_t block_offset_x;
  uint32_t block_offset_y;
  ppa_srm_color_mode_t srm_cm;
  ppa_color_range_t yuv_range;
  ppa_color_conv_std_rgb_yuv_t yuv_std;
} ppa_out_pic_blk_config_t;
typedef struct {
  ppa_in_pic_blk_config_t in;
  ppa_out_pic_blk_config_t out;
  ppa_srm_rotation_angle_t rotation_angle;
  float scale_x;
  float scale_y;
  bool mirror_x;
  bool mirror_y;
  bool rgb_swap;
  bool byte_swap;
  int alpha_update_mode;
  uint32_t alpha_fix_val;
  ppa_trans_mode_t mode;
  void* user_data;
} ppa_srm_oper_config_t;
esp_err_t ppa_register_client(const ppa_client_config_t* cfg, ppa_client_handle_t* ret_client);
esp_err_t ppa_unregister_client(ppa_client_handle_t client);
esp_err_t ppa_client_register_event_callbacks(ppa_client_handle_t client, const ppa_event_callbacks_t* cbs);
esp_err_t ppa_do_scale_rotate_mirror(ppa_client_handle_t client, const ppa_srm_oper_config_t* config);
#ifdef __cplusplus
}
#endif
