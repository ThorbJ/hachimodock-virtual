/*
 * 闪存：分区表（上游 firmware/partitions.csv）、原始外观分区、SPIFFS、A/B 升级、应用描述。
 *
 * - appearance0（出厂内置外观，8.5 MiB）开机时从预加载文件 /flash/appearance0.bin 读进内存；appearance1 全 0xFF。
 *   擦除 = 写 0xFF，写入只能把 1 变 0（与 NOR 闪存相同），固件写自定义外观时的行为一致。
 * - SPIFFS：/spiffs 目录是预加载的出厂文件树（emscripten 内存文件系统），挂载只检查目录存在；容量按分区大小报告。
 * - OTA：运行在 ota_0、镜像状态"已验证"；没有第二个固件槽，esp_ota_begin 返回 ESP_ERR_NOT_SUPPORTED。
 * 断电（JS 回收模块）后全部恢复出厂内容；刷新页面 = 重新上电。
 */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_spiffs.h"
#include "vdev_io.h"

#ifndef VHW_APP_VERSION
#error "VHW_APP_VERSION 由 build.mjs 从上游 CMakeLists.txt 读出"
#endif

static const char* TAG = "vhw-flash";

#define MAX_RAW 2
static esp_partition_t s_parts[] = {
  {NULL, ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, 0x9000, 0x6000, 4096, "nvs", false, false},
  {NULL, ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, 0x10000, 0x300000, 4096, "ota_0", false, false},
  {NULL, ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, 0x310000, 0x300000, 4096, "ota_1", false, false},
  {NULL, ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, 0x610000, 0x2000, 4096, "otadata", false, false},
  {NULL, ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, 0x620000, 0x8E0000, 4096, "storage", false, false},
  {NULL, ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, 0xF00000, 0x880000, 4096, "appearance0", false, false},
  {NULL, ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x41, 0x1780000, 0x880000, 4096, "appearance1", false, false},
};
#define NPARTS (sizeof s_parts / sizeof s_parts[0])
static uint8_t* s_raw[NPARTS];

static int part_index(const esp_partition_t* p) {
  for (unsigned i = 0; i < NPARTS; i++) if (p == &s_parts[i]) return (int)i;
  return -1;
}

static uint8_t* raw_buffer(int i) {
  if (s_raw[i]) return s_raw[i];
  uint8_t* buf = malloc(s_parts[i].size);
  if (!buf) return NULL;
  memset(buf, 0xff, s_parts[i].size);
  if (!strcmp(s_parts[i].label, "appearance0")) {
    FILE* f = fopen("/flash/appearance0.bin", "rb");
    size_t n = f ? fread(buf, 1, s_parts[i].size, f) : 0;
    if (f) fclose(f);
    ESP_LOGI(TAG, "appearance0 loaded from factory image: %u bytes", (unsigned)n);
  }
  s_raw[i] = buf;
  return buf;
}

const esp_partition_t* esp_partition_find_first(esp_partition_type_t type, esp_partition_subtype_t subtype, const char* label) {
  for (unsigned i = 0; i < NPARTS; i++) {
    const esp_partition_t* p = &s_parts[i];
    if (type != ESP_PARTITION_TYPE_ANY && p->type != type) continue;
    if (subtype != ESP_PARTITION_SUBTYPE_ANY && p->subtype != subtype) continue;
    if (label && strcmp(label, p->label)) continue;
    return p;
  }
  return NULL;
}

struct esp_partition_iterator_opaque_ { esp_partition_type_t type; esp_partition_subtype_t subtype; const char* label; unsigned next; const esp_partition_t* cur; };
static esp_partition_iterator_t iter_advance(esp_partition_iterator_t it) {
  for (; it->next < NPARTS; it->next++) {
    const esp_partition_t* p = &s_parts[it->next];
    if (it->type != ESP_PARTITION_TYPE_ANY && p->type != it->type) continue;
    if (it->subtype != ESP_PARTITION_SUBTYPE_ANY && p->subtype != it->subtype) continue;
    if (it->label && strcmp(it->label, p->label)) continue;
    it->cur = p;
    it->next++;
    return it;
  }
  free(it);
  return NULL;
}
esp_partition_iterator_t esp_partition_find(esp_partition_type_t type, esp_partition_subtype_t subtype, const char* label) {
  esp_partition_iterator_t it = calloc(1, sizeof *it);
  if (!it) return NULL;
  *it = (struct esp_partition_iterator_opaque_){type, subtype, label, 0, NULL};
  return iter_advance(it);
}
const esp_partition_t* esp_partition_get(esp_partition_iterator_t it) { return it ? it->cur : NULL; }
esp_partition_iterator_t esp_partition_next(esp_partition_iterator_t it) { return it ? iter_advance(it) : NULL; }
void esp_partition_iterator_release(esp_partition_iterator_t it) { free(it); }

esp_err_t esp_partition_read(const esp_partition_t* p, size_t off, void* dst, size_t size) {
  int i = part_index(p);
  if (i < 0 || !dst) return ESP_ERR_INVALID_ARG;
  if (off + size > p->size) return ESP_ERR_INVALID_SIZE;
  uint8_t* buf = raw_buffer(i);
  if (!buf) return ESP_ERR_NO_MEM;
  memcpy(dst, buf + off, size);
  return ESP_OK;
}

esp_err_t esp_partition_write(const esp_partition_t* p, size_t off, const void* src, size_t size) {
  int i = part_index(p);
  if (i < 0 || !src) return ESP_ERR_INVALID_ARG;
  if (off + size > p->size) return ESP_ERR_INVALID_SIZE;
  uint8_t* buf = raw_buffer(i);
  if (!buf) return ESP_ERR_NO_MEM;
  const uint8_t* s = src;
  for (size_t k = 0; k < size; k++) buf[off + k] &= s[k]; /* NOR：只能 1→0 */
  return ESP_OK;
}

esp_err_t esp_partition_erase_range(const esp_partition_t* p, size_t off, size_t size) {
  int i = part_index(p);
  if (i < 0) return ESP_ERR_INVALID_ARG;
  if (off % p->erase_size || size % p->erase_size || off + size > p->size) return ESP_ERR_INVALID_SIZE;
  uint8_t* buf = raw_buffer(i);
  if (!buf) return ESP_ERR_NO_MEM;
  memset(buf + off, 0xff, size);
  return ESP_OK;
}

/* ---------- SPIFFS ---------- */

static bool s_spiffs_mounted;

esp_err_t esp_vfs_spiffs_register(const esp_vfs_spiffs_conf_t* conf) {
  if (!conf || !conf->base_path) return ESP_ERR_INVALID_ARG;
  struct stat st;
  if (stat(conf->base_path, &st) != 0 || !S_ISDIR(st.st_mode)) {
    ESP_LOGE(TAG, "factory SPIFFS tree missing at %s", conf->base_path);
    return ESP_FAIL;
  }
  s_spiffs_mounted = true;
  return ESP_OK;
}
esp_err_t esp_vfs_spiffs_unregister(const char* label) { (void)label; s_spiffs_mounted = false; return ESP_OK; }
bool esp_spiffs_mounted(const char* label) { (void)label; return s_spiffs_mounted; }
esp_err_t esp_spiffs_format(const char* label) { (void)label; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_spiffs_check(const char* label) { (void)label; return ESP_OK; }
esp_err_t esp_spiffs_gc(const char* label, size_t size) { (void)label; (void)size; return ESP_OK; }

esp_err_t esp_spiffs_info(const char* label, size_t* total, size_t* used) {
  (void)label;
  if (!s_spiffs_mounted) return ESP_ERR_INVALID_STATE;
  /* SPIFFS 可用容量约为分区的 ~95%（元数据页）；已用 = 文件大小之和 */
  size_t sum = 0;
  DIR* d = opendir("/spiffs");
  if (d) {
    struct dirent* e;
    char path[300];
    struct stat st;
    while ((e = readdir(d))) {
      if (e->d_name[0] == '.') continue;
      snprintf(path, sizeof path, "/spiffs/%s", e->d_name);
      if (stat(path, &st) == 0 && S_ISREG(st.st_mode)) sum += (size_t)st.st_size;
    }
    closedir(d);
  }
  if (total) *total = (size_t)0x8E0000 / 100 * 95;
  if (used) *used = sum;
  return ESP_OK;
}

/* ---------- OTA ---------- */

const esp_partition_t* esp_ota_get_running_partition(void) { return &s_parts[1]; }
const esp_partition_t* esp_ota_get_boot_partition(void) { return &s_parts[1]; }
const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t* from) { (void)from; return &s_parts[2]; }
esp_err_t esp_ota_get_state_partition(const esp_partition_t* p, esp_ota_img_states_t* st) {
  if (!p || !st) return ESP_ERR_INVALID_ARG;
  if (p != &s_parts[1]) return ESP_ERR_NOT_FOUND;
  *st = ESP_OTA_IMG_VALID;
  return ESP_OK;
}
esp_err_t esp_ota_get_partition_description(const esp_partition_t* p, esp_app_desc_t* d) {
  if (!p || !d) return ESP_ERR_INVALID_ARG;
  if (p != &s_parts[1]) return ESP_ERR_NOT_FOUND;
  *d = *esp_app_get_description();
  return ESP_OK;
}
esp_err_t esp_ota_begin(const esp_partition_t* p, size_t size, esp_ota_handle_t* h) { (void)p; (void)size; (void)h; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_ota_write(esp_ota_handle_t h, const void* data, size_t size) { (void)h; (void)data; (void)size; return ESP_ERR_INVALID_STATE; }
esp_err_t esp_ota_end(esp_ota_handle_t h) { (void)h; return ESP_ERR_INVALID_STATE; }
esp_err_t esp_ota_abort(esp_ota_handle_t h) { (void)h; return ESP_OK; }
esp_err_t esp_ota_set_boot_partition(const esp_partition_t* p) { (void)p; return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_ota_mark_app_valid_cancel_rollback(void) { return ESP_OK; }
esp_err_t esp_ota_mark_app_invalid_rollback_and_reboot(void) { return ESP_ERR_OTA_ROLLBACK_FAILED; }

/* ---------- 应用描述 ---------- */

static const esp_app_desc_t s_app_desc = {
  .magic_word = 0xABCD5432,
  .version = VHW_APP_VERSION,
  .project_name = VHW_APP_PROJECT,
  .time = "00:00:00",
  .date = "Nov 15 2026",
  .idf_ver = "v5.5.1",
  .min_efuse_blk_rev_full = 0,
  .max_efuse_blk_rev_full = 199,
};
const esp_app_desc_t* esp_app_get_description(void) { return &s_app_desc; }
int esp_app_get_elf_sha256(char* dst, size_t size) {
  if (!dst || !size) return 0;
  snprintf(dst, size, "%s", "0000000000000000");
  return (int)strlen(dst);
}
