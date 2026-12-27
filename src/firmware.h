#pragma once
#include <esp_ota_ops.h>

// One multipart request at a time. Only the final route may switch boot slots.
class FirmwareUpload {
  const esp_partition_t *slot = nullptr;
  esp_ota_handle_t handle = 0;
  size_t expected = 0, written = 0, matched = 0;
  bool active = false, identified = false, complete = false;

public:
  bool attempted = false, authorized = false;

  void begin(long size) {
    slot = esp_ota_get_next_update_partition(nullptr);
    if (!slot || size < 36 || size > long(slot->size)) return;
    expected = size;
  }

  void write(const uint8_t *data, size_t length) {
    if (!expected || complete || length > expected - written) return cancel();
    if (!length) return;
    if (!written) {
      // ESP32 image, classic chip ID and application descriptor.
      if (length < 36 || data[0] != 0xe9 || data[12] || data[13] ||
          memcmp(data + 32, "\x32\x54\xcd\xab", 4) ||
          esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &handle) != ESP_OK)
        return cancel();
      active = true;
    }
    // Accidental wrong-project guard, not a signature. Match across buffers.
    static constexpr char marker[] = "@WaterPAC-tenstar-v1";
    for (size_t i = 0; !identified && i < length; ++i) {
      matched = data[i] == marker[matched] ? matched + 1 : size_t(data[i] == '@');
      identified = matched == sizeof(marker) - 1;
    }
    if (esp_ota_write(handle, data, length) != ESP_OK) return cancel();
    written += length;
  }

  void finish() { complete = active && identified && written == expected; }

  bool install() {
    if (!complete || !active) return false;
    active = false; // esp_ota_end releases the handle even on validation failure.
    return esp_ota_end(handle) == ESP_OK && esp_ota_set_boot_partition(slot) == ESP_OK;
  }

  void cancel() {
    if (active) esp_ota_abort(handle);
    active = complete = false;
    expected = 0;
  }
};
