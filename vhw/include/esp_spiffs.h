/* SPIFFS → emscripten 内存文件系统：/spiffs 目录在编译时预加载了上游出厂工具生成的 SPIFFS 文件树（扁平文件名）。
 * 固件照常用 fopen / opendir / stat / rename / unlink；容量按上游分区表 storage = 8.875 MiB 报告。 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
  const char* base_path;
  const char* partition_label;
  size_t max_files;
  bool format_if_mount_failed;
} esp_vfs_spiffs_conf_t;
esp_err_t esp_vfs_spiffs_register(const esp_vfs_spiffs_conf_t* conf);
esp_err_t esp_vfs_spiffs_unregister(const char* partition_label);
bool esp_spiffs_mounted(const char* partition_label);
esp_err_t esp_spiffs_format(const char* partition_label);
esp_err_t esp_spiffs_info(const char* partition_label, size_t* total_bytes, size_t* used_bytes);
esp_err_t esp_spiffs_check(const char* partition_label);
esp_err_t esp_spiffs_gc(const char* partition_label, size_t size_to_gc);
#ifdef __cplusplus
}
#endif
