/* ESP-SR 语音活动检测（闭源库）→ 虚拟实现：能量门限 + 与原库相同的"连续说话 / 静音毫秒数"触发参数。 */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef void* vad_handle_t;
typedef enum { VAD_MODE_0 = 0, VAD_MODE_1, VAD_MODE_2, VAD_MODE_3, VAD_MODE_4 } vad_mode_t;
typedef enum { VAD_SILENCE = 0, VAD_SPEECH = 1 } vad_state_t;
vad_handle_t vad_create(vad_mode_t mode);
vad_handle_t vad_create_with_param(vad_mode_t mode, int sample_rate, int frame_ms, int min_speech_ms, int min_noise_ms);
void vad_destroy(vad_handle_t handle);
vad_state_t vad_process(vad_handle_t handle, int16_t* data, int sample_rate, int frame_ms);
vad_state_t vad_process_with_trigger(vad_handle_t handle, int16_t* data);
#ifdef __cplusplus
}
#endif
