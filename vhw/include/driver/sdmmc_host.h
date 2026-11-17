/* SD 卡：套件没有用到，BSP 头文件引用它只为类型。 */
#pragma once
#include "esp_err.h"
typedef struct { int slot; } sdmmc_host_t;
typedef struct { int width; } sdmmc_slot_config_t;
typedef struct sdmmc_card_t sdmmc_card_t;
