/* ESP-SR 回声消除（闭源库）→ 接口相同的虚拟实现（vhw/src/esp_sr_vhw.c）：回声消除交给浏览器麦克风自带的处理，这里原样通过。
 * 类型与原型对照上游 firmware/tests/stubs/audio_frontend/esp_aec.h 和 ESP-SR 2.5.3 的公开头文件。 */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum { AEC_MODE_SR_LOW_COST = 0, AEC_MODE_SR_HIGH_PERF, AEC_MODE_VOIP_LOW_COST = 3, AEC_MODE_VOIP_HIGH_PERF, AEC_MODE_FD_LOW_COST, AEC_MODE_FD_HIGH_PERF } aec_mode_t;
typedef enum { AEC_NLP_LEVEL_DEFAULT = 0, AEC_NLP_LEVEL_AGGR, AEC_NLP_LEVEL_VERYAGGR } aec_nlp_level_t;
typedef struct {
  int mic_num, ref_num, out_num, filter_length, sample_rate;
  unsigned caps;
  aec_mode_t mode;
  aec_nlp_level_t nlp_level;
} aec_config_t;
typedef struct {
  aec_config_t config;
  int chunk_samples;
} aec_handle_t;
aec_handle_t* aec_create_from_config(aec_config_t* config);
aec_handle_t* aec_create(int sample_rate, int filter_length, int channel_num, aec_mode_t mode);
void aec_destroy(aec_handle_t* handle);
int aec_get_chunksize(aec_handle_t* handle);
void aec_process(const aec_handle_t* handle, int16_t* mic, int16_t* reference, int16_t* output);
#ifdef __cplusplus
}
#endif
