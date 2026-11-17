/*
 * 不编译的三个上游文件的同名入口（接口照上游头文件，行为 = 真机上"这块硬件不在 / 没插"时的结果）：
 *   pet_p4_boot_dma.c        直接读写 AHB-DMA 寄存器、注册 ESP_SYSTEM_INIT_FN 开机钩子（诊断用）→ 观测不到
 *   pet_p4_usb_native.c      P4 原生 USB（TinyUSB vendor bulk）设备栈 → 未初始化；套件默认走 CH343 串口（UART0）
 *   pet_p4_usb_descriptors.c TinyUSB 描述符回调 → 随原生 USB 一起不要
 */
#include <string.h>

#include "pet_p4_boot_dma.h"
#include "pet_p4_usb_native.h"

void pet_boot_dma_link_anchor(void) {}

bool pet_boot_dma_observe(pet_boot_dma_snapshot_t* out) {
  if (out) memset(out, 0, sizeof *out);
  return false;
}

bool pet_p4_native_usb_route_current(void* route) {
  (void)route;
  return false;
}

esp_err_t pet_p4_native_usb_init(pet_p4_runtime_state_t* state, SemaphoreHandle_t state_mutex,
                                 pet_p4_native_protocol_enqueue_fn enqueue_protocol, void* enqueue_ctx) {
  (void)state;
  (void)state_mutex;
  (void)enqueue_protocol;
  (void)enqueue_ctx;
  return ESP_ERR_NOT_SUPPORTED;
}

void pet_p4_native_usb_send_json_line(const char* line, void* ctx) {
  (void)line;
  (void)ctx;
}

void pet_p4_native_usb_process(unsigned long long now_ms) { (void)now_ms; }

pet_p4_native_io_snapshot_t pet_p4_native_usb_io_snapshot(void) { return (pet_p4_native_io_snapshot_t){0}; }
