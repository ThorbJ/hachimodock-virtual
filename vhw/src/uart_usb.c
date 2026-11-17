/*
 * 串口：UART0（套件 Type-C → CH343 → 电脑）= 接口的电脑端字节流（hostRx / hostTx）。
 * 写出的字节原样进 hostTx（电脑端不在线时丢弃，同真机没插 USB）；其中不是 JSON 的整行（ESP 日志）另抄到日志通道。
 * USB-Serial/JTAG 这一路没有电脑端：读超时返回 0，写入丢弃。
 */
#include <pthread.h>
#include <string.h>

#include "driver/uart.h"
#include "driver/usb_serial_jtag.h"
#include "freertos/task.h"
#include "vdev_io.h"

static bool s_uart_installed[UART_NUM_MAX];
static bool s_usj_installed;

esp_err_t uart_param_config(uart_port_t port, const uart_config_t* cfg) { return port < UART_NUM_MAX && cfg ? ESP_OK : ESP_ERR_INVALID_ARG; }
esp_err_t uart_set_pin(uart_port_t port, int tx, int rx, int rts, int cts) { (void)tx; (void)rx; (void)rts; (void)cts; return port < UART_NUM_MAX ? ESP_OK : ESP_ERR_INVALID_ARG; }
esp_err_t uart_driver_install(uart_port_t port, int rx, int tx, int qs, QueueHandle_t* q, int flags) {
  (void)rx; (void)tx; (void)qs; (void)flags;
  if (port >= UART_NUM_MAX) return ESP_ERR_INVALID_ARG;
  if (s_uart_installed[port]) return ESP_ERR_INVALID_STATE;
  if (q) *q = NULL;
  s_uart_installed[port] = true;
  return ESP_OK;
}
esp_err_t uart_driver_delete(uart_port_t port) { if (port < UART_NUM_MAX) s_uart_installed[port] = false; return ESP_OK; }
bool uart_is_driver_installed(uart_port_t port) { return port < UART_NUM_MAX && s_uart_installed[port]; }
esp_err_t uart_set_baudrate(uart_port_t port, uint32_t baud) { (void)baud; return port < UART_NUM_MAX ? ESP_OK : ESP_ERR_INVALID_ARG; }
esp_err_t uart_flush_input(uart_port_t port) {
  if (port != UART_NUM_0) return ESP_OK;
  uint8_t sink[256];
  while (vdev_ring_read(VDEV_RING_HOST_RX, sink, sizeof sink) > 0) {}
  return ESP_OK;
}
esp_err_t uart_get_buffered_data_len(uart_port_t port, size_t* size) {
  if (!size) return ESP_ERR_INVALID_ARG;
  *size = port == UART_NUM_0 ? vdev_ring_readable(VDEV_RING_HOST_RX) : 0;
  return ESP_OK;
}

int uart_read_bytes(uart_port_t port, void* buf, uint32_t len, TickType_t wait) {
  if (port >= UART_NUM_MAX || !s_uart_installed[port] || !buf) return -1;
  if (port != UART_NUM_0) { if (wait) vTaskDelay(wait); return 0; }
  size_t n = vdev_ring_read(VDEV_RING_HOST_RX, buf, len);
  if (n == 0 && wait) {
    vTaskDelay(wait == portMAX_DELAY ? 20 : wait);
    n = vdev_ring_read(VDEV_RING_HOST_RX, buf, len);
  }
  return (int)n;
}

/* 日志抄送：把串口输出切成行，非 JSON 行进日志通道 */
static pthread_mutex_t s_line_lock = PTHREAD_MUTEX_INITIALIZER;
static char s_line[1024];
static size_t s_line_len;
static bool s_line_json;

static void tee_log(const uint8_t* p, size_t n) {
  pthread_mutex_lock(&s_line_lock);
  for (size_t i = 0; i < n; i++) {
    const char c = (char)p[i];
    if (s_line_len == 0) s_line_json = c == '{';
    if (!s_line_json && s_line_len < sizeof s_line - 1) s_line[s_line_len] = c;
    s_line_len++;
    if (c == '\n') {
      if (!s_line_json) {
        size_t len = s_line_len < sizeof s_line - 1 ? s_line_len : sizeof s_line - 1;
        if (len == sizeof s_line - 1) s_line[len - 1] = '\n';
        vdev_log_write(s_line, len);
      }
      s_line_len = 0;
    }
  }
  pthread_mutex_unlock(&s_line_lock);
}

int uart_write_bytes(uart_port_t port, const void* src, size_t size) {
  if (port >= UART_NUM_MAX || !s_uart_installed[port] || !src) return -1;
  if (port == UART_NUM_0) {
    tee_log(src, size);
    vdev_host_write(src, size, 100);
  }
  return (int)size;
}

esp_err_t uart_wait_tx_done(uart_port_t port, TickType_t wait) { (void)wait; return port < UART_NUM_MAX ? ESP_OK : ESP_ERR_INVALID_ARG; }

esp_err_t usb_serial_jtag_driver_install(usb_serial_jtag_driver_config_t* cfg) { (void)cfg; s_usj_installed = true; return ESP_OK; }
esp_err_t usb_serial_jtag_driver_uninstall(void) { s_usj_installed = false; return ESP_OK; }
bool usb_serial_jtag_is_driver_installed(void) { return s_usj_installed; }
bool usb_serial_jtag_is_connected(void) { return false; }
int usb_serial_jtag_read_bytes(void* buf, uint32_t len, TickType_t wait) {
  (void)buf; (void)len;
  if (wait) vTaskDelay(wait == portMAX_DELAY ? 20 : wait);
  return 0;
}
int usb_serial_jtag_write_bytes(const void* src, size_t size, TickType_t wait) { (void)src; (void)wait; return (int)size; }
esp_err_t usb_serial_jtag_wait_tx_done(TickType_t wait) { (void)wait; return ESP_OK; }
