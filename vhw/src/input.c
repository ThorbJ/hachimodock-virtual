/*
 * 输入：3 个按键 + 摇杆按下（GPIO，低电平 = 按下）、摇杆两轴（ADC1），触摸点（GT911）。
 * 全部来自虚拟设备接口：按键电平 = 接口 buttons 位、摇杆 = joy_x / joy_y（-1000..1000）、触摸 = 输入环里的触摸事件。
 * 静止状态：按键松开、摇杆居中约 2048（固件开机校准能通过）。
 *
 * 引脚取自上游 firmware/main/pet_p4_input.c:49-58（SW1=GPIO50、SW2=GPIO49、SW3=GPIO5、摇杆按下=GPIO4、
 * 旧编码器 A/B=GPIO2/3、摇杆 X=GPIO21 / Y=GPIO20），按键编号与 device.mjs 的设备说明一致。
 */
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "soc/adc_channel.h"
#include "vdev_io.h"

#define JOY_CENTRE 2048
#define JOY_SPAN 1900 /* 满偏 ±1900（0..4095 内留余量） */

static const int k_button_gpio[] = {50, 49, 5, 4}; /* 接口按键编号 0..3 */

void vhw_lcd_on_gpio(int gpio, int level);

void vhw_gpio_on_output(int gpio, int level) { vhw_lcd_on_gpio(gpio, level); }

int vhw_gpio_input_level(int gpio, int last_output_level) {
  const uint32_t mask = __atomic_load_n(&vdev_io()->buttons, __ATOMIC_ACQUIRE);
  for (unsigned i = 0; i < sizeof k_button_gpio / sizeof k_button_gpio[0]; i++)
    if (k_button_gpio[i] == gpio) return (mask & (1u << i)) ? 0 : 1; /* 上拉，按下接地 */
  if (gpio == 2 || gpio == 3) return 1;                               /* 旧编码器 A/B：空闲高电平 */
  return last_output_level;
}

/* ---------- ADC：摇杆 ---------- */

struct vhw_adc_unit { int unit; };
static struct vhw_adc_unit s_adc1 = {0};

esp_err_t adc_oneshot_new_unit(const adc_oneshot_unit_init_cfg_t* cfg, adc_oneshot_unit_handle_t* ret) {
  if (!cfg || !ret) return ESP_ERR_INVALID_ARG;
  if (cfg->unit_id != ADC_UNIT_1) return ESP_ERR_NOT_SUPPORTED;
  *ret = &s_adc1;
  return ESP_OK;
}
esp_err_t adc_oneshot_config_channel(adc_oneshot_unit_handle_t h, adc_channel_t ch, const adc_oneshot_chan_cfg_t* cfg) {
  (void)ch;
  return h && cfg ? ESP_OK : ESP_ERR_INVALID_ARG;
}
esp_err_t adc_oneshot_del_unit(adc_oneshot_unit_handle_t h) { (void)h; return ESP_OK; }

esp_err_t adc_oneshot_read(adc_oneshot_unit_handle_t h, adc_channel_t ch, int* out) {
  if (!h || !out) return ESP_ERR_INVALID_ARG;
  vdev_io_t* io = vdev_io();
  int32_t v;
  if (ch == ADC1_GPIO21_CHANNEL) v = __atomic_load_n(&io->joy_x, __ATOMIC_ACQUIRE);
  else if (ch == ADC1_GPIO20_CHANNEL) v = __atomic_load_n(&io->joy_y, __ATOMIC_ACQUIRE);
  else { *out = 0; return ESP_OK; }
  if (v > 1000) v = 1000;
  if (v < -1000) v = -1000;
  *out = JOY_CENTRE + v * JOY_SPAN / 1000;
  return ESP_OK;
}

/* ---------- 触摸：输入环里的触摸事件 → 当前触点（面板原生坐标 480×640） ---------- */

static pthread_mutex_t s_touch_lock = PTHREAD_MUTEX_INITIALIZER;
static int s_touch_down, s_touch_x, s_touch_y;

void vhw_input_poll(void) {
  vdev_input_event_t ev;
  pthread_mutex_lock(&s_touch_lock);
  while (vdev_ring_readable(VDEV_RING_INPUT) >= sizeof ev) {
    vdev_ring_read(VDEV_RING_INPUT, &ev, sizeof ev);
    if (ev.type != VDEV_INPUT_TOUCH) continue; /* 按键 / 摇杆走电平字 */
    s_touch_x = ev.a;
    s_touch_y = ev.b;
    s_touch_down = ev.c != VDEV_TOUCH_UP;
  }
  pthread_mutex_unlock(&s_touch_lock);
}

/** 当前触点；返回是否按下。 */
bool vhw_touch_current(int* x, int* y) {
  vhw_input_poll();
  pthread_mutex_lock(&s_touch_lock);
  bool down = s_touch_down;
  *x = s_touch_x;
  *y = s_touch_y;
  pthread_mutex_unlock(&s_touch_lock);
  return down;
}
