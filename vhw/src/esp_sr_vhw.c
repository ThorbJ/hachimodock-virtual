/*
 * ESP-SR（闭源预编译库）的回声消除 / 降噪 / 语音活动检测 → 接口相同的虚拟实现。
 * 回声消除、降噪：浏览器 getUserMedia 自带（echoCancellation / noiseSuppression），这里原样通过。
 * VAD：开源 WebRTC VAD（libfvad，BSD-3），按创建参数的连续时长做进出迟滞。
 */
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "esp_aec.h"
#include "esp_ns.h"
#include "esp_vad.h"
#include "fvad.h"
#include "vdev_io.h"

#define AEC_CHUNK_MS 16 /* ESP-SR AEC 每块 256 样本 @16 kHz（VOIP 模式） */

aec_handle_t* aec_create_from_config(aec_config_t* cfg) {
  if (!cfg || cfg->sample_rate <= 0) return NULL;
  aec_handle_t* h = calloc(1, sizeof *h);
  if (!h) return NULL;
  h->config = *cfg;
  h->chunk_samples = cfg->sample_rate * AEC_CHUNK_MS / 1000;
  return h;
}
aec_handle_t* aec_create(int rate, int filter_length, int channels, aec_mode_t mode) {
  aec_config_t c = {.mic_num = channels, .ref_num = 1, .out_num = 1, .filter_length = filter_length, .sample_rate = rate, .mode = mode};
  return aec_create_from_config(&c);
}
void aec_destroy(aec_handle_t* h) { free(h); }
int aec_get_chunksize(aec_handle_t* h) { return h ? h->chunk_samples : 0; }
void aec_process(const aec_handle_t* h, int16_t* mic, int16_t* ref, int16_t* out) {
  (void)ref;
  if (h && mic && out) memmove(out, mic, (size_t)h->chunk_samples * sizeof(int16_t));
}

typedef struct { int frame_samples; } ns_state_t;
ns_handle_t ns_create(int frame_ms) {
  ns_state_t* s = calloc(1, sizeof *s);
  if (s) s->frame_samples = 16 * frame_ms;
  return s;
}
ns_handle_t ns_pro_create(int frame_ms, int mode, int rate) {
  (void)mode;
  ns_state_t* s = calloc(1, sizeof *s);
  if (s) s->frame_samples = rate / 1000 * frame_ms;
  return s;
}
void ns_destroy(ns_handle_t h) { free(h); }
void ns_process(ns_handle_t h, int16_t* in, int16_t* out) {
  ns_state_t* s = h;
  if (s && in && out) memmove(out, in, (size_t)s->frame_samples * sizeof(int16_t));
}

/* VAD：开源 WebRTC VAD（libfvad）。libfvad 每次判 10 / 20 / 30 ms；固件用 20 ms 一帧（pet_p4_audio_frontend.c），
 * 其他帧长按 10 ms 小段判、多数有声算有声。再按创建参数的连续时长（说话 min_speech_ms / 静音 min_noise_ms）切换状态。 */
typedef struct {
  Fvad* fvad;
  int fvad_mode;
  int frame_samples, frame_ms, speech_ms, noise_ms;
  int run_ms;
  vad_state_t state;
} vad_state_impl_t;

/* ESP-SR VAD_MODE_0..4（越大越严）→ WebRTC VAD 0..3 */
static int webrtc_mode(vad_mode_t mode) { return mode < 0 ? 0 : mode > 3 ? 3 : (int)mode; }

static bool fvad_setup(vad_state_impl_t* v, int rate) {
  return fvad_set_sample_rate(v->fvad, rate) == 0 && fvad_set_mode(v->fvad, v->fvad_mode) == 0;
}

vad_handle_t vad_create_with_param(vad_mode_t mode, int rate, int frame_ms, int speech_ms, int noise_ms) {
  vad_state_impl_t* v = calloc(1, sizeof *v);
  if (!v) return NULL;
  v->fvad = fvad_new();
  v->fvad_mode = webrtc_mode(mode);
  if (!v->fvad || !fvad_setup(v, rate)) {
    if (v->fvad) fvad_free(v->fvad);
    free(v);
    return NULL;
  }
  v->frame_ms = frame_ms > 0 ? frame_ms : 30;
  v->frame_samples = rate / 1000 * v->frame_ms;
  v->speech_ms = speech_ms;
  v->noise_ms = noise_ms;
  v->state = VAD_SILENCE;
  vdev_logf("[vhw] ESP-SR VAD (virtual): WebRTC (libfvad) mode %d, %d ms frames, speech %d ms / noise %d ms\n",
            v->fvad_mode, v->frame_ms, speech_ms, noise_ms);
  return v;
}
vad_handle_t vad_create(vad_mode_t mode) { return vad_create_with_param(mode, 16000, 30, 128, 1000); }
void vad_destroy(vad_handle_t h) {
  vad_state_impl_t* v = h;
  if (v) fvad_free(v->fvad);
  free(v);
}

static bool frame_voiced(vad_state_impl_t* v, const int16_t* data) {
  if (v->frame_ms == 10 || v->frame_ms == 20 || v->frame_ms == 30) return fvad_process(v->fvad, data, (size_t)v->frame_samples) == 1;
  const int step = v->frame_samples * 10 / v->frame_ms;
  int voiced = 0, judged = 0;
  for (int o = 0; o + step <= v->frame_samples; o += step, judged++)
    if (fvad_process(v->fvad, data + o, (size_t)step) == 1) voiced++;
  return judged > 0 && voiced * 2 > judged;
}

vad_state_t vad_process_with_trigger(vad_handle_t h, int16_t* data) {
  vad_state_impl_t* v = h;
  if (!v || !data) return VAD_SILENCE;
  const bool voiced = frame_voiced(v, data);
  const bool towards_change = v->state == VAD_SILENCE ? voiced : !voiced;
  v->run_ms = towards_change ? v->run_ms + v->frame_ms : 0;
  const int need = v->state == VAD_SILENCE ? v->speech_ms : v->noise_ms;
  if (v->run_ms >= need) {
    v->state = v->state == VAD_SILENCE ? VAD_SPEECH : VAD_SILENCE;
    v->run_ms = 0;
  }
  return v->state;
}
vad_state_t vad_process(vad_handle_t h, int16_t* data, int rate, int frame_ms) {
  (void)rate;
  (void)frame_ms;
  return vad_process_with_trigger(h, data);
}
