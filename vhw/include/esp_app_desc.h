/* 应用描述：版本号取上游 firmware/CMakeLists.txt 的 PROJECT_VER（编译宏 VHW_APP_VERSION，build.mjs 读出）。 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
  uint32_t magic_word;
  uint32_t secure_version;
  uint32_t reserv1[2];
  char version[32];
  char project_name[32];
  char time[16];
  char date[16];
  char idf_ver[32];
  uint8_t app_elf_sha256[32];
  uint16_t min_efuse_blk_rev_full;
  uint16_t max_efuse_blk_rev_full;
  uint8_t mmu_page_size;
  uint8_t reserv3[3];
  uint32_t reserv2[18];
} esp_app_desc_t;
const esp_app_desc_t* esp_app_get_description(void);
int esp_app_get_elf_sha256(char* dst, size_t size);
#ifdef __cplusplus
}
#endif
