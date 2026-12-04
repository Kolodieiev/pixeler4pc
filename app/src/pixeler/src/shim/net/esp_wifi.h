#pragma once

#include "WiFi.h"

inline esp_err_t esp_wifi_scan_stop()
{
  WiFi.stopScan();
  return ESP_OK;
}
