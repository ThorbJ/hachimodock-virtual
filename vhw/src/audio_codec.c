/*
 * 音频编解码（ES8311 双工）：esp_codec_dev_write → 接口喇叭通道，esp_codec_dev_read → 接口麦克风通道。
 * 按真机 I2S 的节拍阻塞（时间用固件的时钟，虚拟时钟下可重复）：放音最多领先 60 ms，录音按采样率逐帧给出。
 * 麦克风没有外界输入时由共用层补低幅噪声（vdev_mic_read）。音量 / 增益只记录。网页运行时把喇叭和麦克风接到电脑的声音设备。
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bsp/esp32_p4_wifi6_touch_lcd_4_3.h"
#include "esp_codec_dev.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "vdev_io.h"

#define PLAYBACK_LEAD_US 60000

/* 上游补丁后的 esp_codec_dev.c 带这个标记（pet_p4_audio_volume.c 引用它确认补丁在位）；本实现按补丁后的语义 */
const unsigned pet_audio_volume_codec_patch_v1 = 1;

struct vhw_codec_dev {
  bool open;
  uint32_t rate, channels;
  int volume;
  bool muted;
  float in_gain;
  int64_t play_until_us; /* 已排进"I2S"的放音播完的时刻 */
  int64_t capture_at_us; /* 下一帧录音就绪的时刻 */
};

static struct vhw_codec_dev s_es8311 = {.volume = 60};

static void sleep_until(int64_t t_us) {
  int64_t now = esp_timer_get_time();
  if (t_us > now) vTaskDelay((TickType_t)((t_us - now + 999) / 1000));
}

esp_codec_dev_handle_t bsp_audio_codec_es8311_duplex_init(void) { return &s_es8311; }
esp_codec_dev_handle_t bsp_audio_codec_speaker_init(void) { return &s_es8311; }
esp_codec_dev_handle_t bsp_audio_codec_microphone_init(void) { return NULL; } /* ES7210 不在总线上 */
esp_err_t bsp_audio_init(const i2s_std_config_t* cfg) { (void)cfg; return ESP_OK; }

int esp_codec_dev_open(esp_codec_dev_handle_t dev, esp_codec_dev_sample_info_t* fs) {
  if (!dev || !fs || !fs->sample_rate || !fs->channel) return ESP_CODEC_DEV_INVALID_ARG;
  dev->open = true;
  dev->rate = fs->sample_rate;
  dev->channels = fs->channel;
  dev->play_until_us = dev->capture_at_us = esp_timer_get_time();
  return ESP_CODEC_DEV_OK;
}

int esp_codec_dev_close(esp_codec_dev_handle_t dev) {
  if (!dev) return ESP_CODEC_DEV_INVALID_ARG;
  dev->open = false;
  return ESP_CODEC_DEV_OK;
}

int esp_codec_dev_write(esp_codec_dev_handle_t dev, void* data, int len) {
  if (!dev || !data || len < 0) return ESP_CODEC_DEV_INVALID_ARG;
  if (!dev->open) return ESP_CODEC_DEV_WRONG_STATE;
  const size_t samples = (size_t)len / 2;
  if (!dev->muted && dev->volume > 0) vdev_speaker_write((const int16_t*)data, samples, dev->rate, dev->channels);
  const int64_t now = esp_timer_get_time();
  if (dev->play_until_us < now) dev->play_until_us = now;
  dev->play_until_us += (int64_t)samples * 1000000 / ((int64_t)dev->rate * dev->channels);
  sleep_until(dev->play_until_us - PLAYBACK_LEAD_US);
  return ESP_CODEC_DEV_OK;
}

int esp_codec_dev_read(esp_codec_dev_handle_t dev, void* data, int len) {
  if (!dev || !data || len < 0) return ESP_CODEC_DEV_INVALID_ARG;
  if (!dev->open) return ESP_CODEC_DEV_WRONG_STATE;
  const size_t samples = (size_t)len / 2;
  const int64_t now = esp_timer_get_time();
  if (dev->capture_at_us < now - 200000) dev->capture_at_us = now; /* 很久没读：从现在重新开始 */
  dev->capture_at_us += (int64_t)samples * 1000000 / ((int64_t)dev->rate * dev->channels);
  sleep_until(dev->capture_at_us);
  vdev_mic_read((int16_t*)data, samples);
  return ESP_CODEC_DEV_OK;
}

/* ES8311 驱动（esp_codec_dev 1.2.0 + 上游 patch_audio_master_volume.py 的改动）：音量曲线 0..100 → -50..0 dB，
 * 减去功放硬件增益（BSP：PA 5.0 V / DAC 3.3 V）后写 DAC 音量寄存器 0x32；静音 = 寄存器 0x31 的 0x60 位。
 * 上游 pet_p4_audio_volume.c 会经 I2C 回读这两个寄存器核对。 */
extern uint8_t vhw_es8311_regs[256];
static float hw_gain_db(void) {
  esp_codec_dev_hw_gain_t g = {.pa_voltage = 5.0f, .codec_dac_voltage = 3.3f};
  return esp_codec_dev_col_calc_hw_gain(&g);
}
int esp_codec_dev_set_out_vol(esp_codec_dev_handle_t dev, int volume) {
  if (!dev) return ESP_CODEC_DEV_INVALID_ARG;
  if (volume < 0) volume = 0;
  if (volume > 100) volume = 100;
  const esp_codec_dev_vol_range_t range = {.min_vol = {.vol = 0, .db_value = -95.5f}, .max_vol = {.vol = 255, .db_value = 32.0f}};
  const float db = volume ? -50.0f + 0.5f * (float)volume : -96.0f;
  vhw_es8311_regs[0x32] = (uint8_t)esp_codec_dev_vol_calc_reg(&range, db - hw_gain_db());
  dev->volume = volume;
  return ESP_CODEC_DEV_OK;
}
int esp_codec_dev_get_out_vol(esp_codec_dev_handle_t dev, int* volume) { if (!dev || !volume) return ESP_CODEC_DEV_INVALID_ARG; *volume = dev->volume; return ESP_CODEC_DEV_OK; }
int esp_codec_dev_set_out_mute(esp_codec_dev_handle_t dev, bool mute) {
  if (!dev) return ESP_CODEC_DEV_INVALID_ARG;
  vhw_es8311_regs[0x31] = (uint8_t)((vhw_es8311_regs[0x31] & 0x9f) | (mute ? 0x60 : 0));
  dev->muted = mute;
  return ESP_CODEC_DEV_OK;
}
int esp_codec_dev_get_out_mute(esp_codec_dev_handle_t dev, bool* muted) { if (!dev || !muted) return ESP_CODEC_DEV_INVALID_ARG; *muted = dev->muted; return ESP_CODEC_DEV_OK; }
int esp_codec_dev_set_in_gain(esp_codec_dev_handle_t dev, float db) { if (!dev) return ESP_CODEC_DEV_INVALID_ARG; dev->in_gain = db; return ESP_CODEC_DEV_OK; }
int esp_codec_dev_set_in_mute(esp_codec_dev_handle_t dev, bool mute) { (void)mute; return dev ? ESP_CODEC_DEV_OK : ESP_CODEC_DEV_INVALID_ARG; }
void esp_codec_dev_delete(esp_codec_dev_handle_t dev) { (void)dev; }

/* 以下两个是 esp_codec_dev 1.2.0 的纯计算函数（音量 dB → 寄存器值），按其公开实现的公式。 */
float esp_codec_dev_col_calc_hw_gain(esp_codec_dev_hw_gain_t* g) {
  if (!g || g->codec_dac_voltage <= 0) return 0;
  float pa_gain = g->pa_gain;
  if (g->pa_voltage > 0) pa_gain += 20.0f * log10f(g->pa_voltage / g->codec_dac_voltage);
  return pa_gain;
}

int esp_codec_dev_vol_calc_reg(const esp_codec_dev_vol_range_t* r, float db) {
  if (!r) return 0;
  if (db >= r->max_vol.db_value) return r->max_vol.vol;
  if (db <= r->min_vol.db_value) return r->min_vol.vol;
  float ratio = (db - r->min_vol.db_value) / (r->max_vol.db_value - r->min_vol.db_value);
  return (int)(ratio * (float)(r->max_vol.vol - r->min_vol.vol) + (float)r->min_vol.vol);
}
