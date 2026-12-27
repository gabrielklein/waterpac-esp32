#pragma once
#include <cstdint>
#include <cstring>

struct esp_partition_t { size_t size; };
using esp_ota_handle_t = int;
constexpr int ESP_OK = 0, OTA_WITH_SEQUENTIAL_WRITES = -1;
static esp_partition_t slot{1024};
static int starts, aborts, installs, validation;
inline const esp_partition_t *esp_ota_get_next_update_partition(void *) { return &slot; }
inline int esp_ota_begin(const esp_partition_t *, int, int *) { ++starts; return 0; }
inline int esp_ota_write(int, const uint8_t *, size_t) { return 0; }
inline void esp_ota_abort(int) { ++aborts; }
inline int esp_ota_end(int) { return validation; }
inline int esp_ota_set_boot_partition(const esp_partition_t *) { ++installs; return 0; }
