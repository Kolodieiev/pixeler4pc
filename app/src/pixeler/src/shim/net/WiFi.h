#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "IPAddress.h"
#include "defines.h"

enum wl_status_t : uint8_t
{
  WL_IDLE_STATUS = 0,
  WL_NO_SSID_AVAIL = 1,
  WL_SCAN_COMPLETED = 2,
  WL_CONNECTED = 3,
  WL_CONNECT_FAILED = 4,
  WL_CONNECTION_LOST = 5,
  WL_DISCONNECTED = 6,
  WL_STOPPED = 254,
  WL_NO_SHIELD = 255
};

enum wifi_mode_t : uint8_t
{
  WIFI_MODE_NULL = 0,
  WIFI_MODE_STA = 1,
  WIFI_MODE_AP = 2,
  WIFI_MODE_APSTA = 3
};

using WiFiMode_t = wifi_mode_t;
constexpr wifi_mode_t WIFI_OFF = WIFI_MODE_NULL;
constexpr wifi_mode_t WIFI_STA = WIFI_MODE_STA;
constexpr wifi_mode_t WIFI_AP = WIFI_MODE_AP;
constexpr wifi_mode_t WIFI_AP_STA = WIFI_MODE_APSTA;
constexpr int16_t WIFI_SCAN_RUNNING = -1;
constexpr int16_t WIFI_SCAN_FAILED = -2;

enum wifi_power_t : int8_t
{
  WIFI_POWER_5dBm = 20,
  WIFI_POWER_15dBm = 60,
  WIFI_POWER_19_5dBm = 78
};

enum wifi_ps_type_t : uint8_t
{
  WIFI_PS_NONE = 0,
  WIFI_PS_MIN_MODEM = 1,
  WIFI_PS_MAX_MODEM = 2
};

enum wifi_auth_mode_t : uint8_t
{
  WIFI_AUTH_OPEN = 0,
  WIFI_AUTH_WEP = 1,
  WIFI_AUTH_WPA_PSK = 2,
  WIFI_AUTH_WPA2_PSK = 3,
  WIFI_AUTH_WPA_WPA2_PSK = 4
};

enum WiFiEvent_t : uint16_t
{
  ARDUINO_EVENT_WIFI_OFF = 100,
  ARDUINO_EVENT_WIFI_READY = 101,
  ARDUINO_EVENT_WIFI_SCAN_DONE = 102,
  ARDUINO_EVENT_WIFI_STA_START = 110,
  ARDUINO_EVENT_WIFI_STA_STOP = 111,
  ARDUINO_EVENT_WIFI_STA_CONNECTED = 112,
  ARDUINO_EVENT_WIFI_STA_DISCONNECTED = 113,
  ARDUINO_EVENT_WIFI_STA_GOT_IP = 115,
  ARDUINO_EVENT_WIFI_AP_START = 130,
  ARDUINO_EVENT_WIFI_AP_STOP = 131,
  ARDUINO_EVENT_MAX = 207
};

using WiFiEventId_t = size_t;
using WiFiEventCb = void (*)(WiFiEvent_t);

struct PcNetworkEndpoint;

class WiFiClass
{
public:
  WiFiClass();
  ~WiFiClass();
  WiFiClass(const WiFiClass&) = delete;
  WiFiClass& operator=(const WiFiClass&) = delete;

  WiFiEventId_t onEvent(WiFiEventCb callback, WiFiEvent_t event = ARDUINO_EVENT_MAX);
  void removeEvent(WiFiEventId_t id);
  bool mode(wifi_mode_t mode);
  wifi_mode_t getMode() const;
  void persistent(bool persistent);
  bool setAutoReconnect(bool enabled);
  bool getAutoReconnect() const;
  wl_status_t begin(const char* ssid, const char* password = nullptr, int32_t channel = 0, const uint8_t* bssid = nullptr, bool try_connect = true);
  wl_status_t begin(const String& ssid, const String& password = String(), int32_t channel = 0, const uint8_t* bssid = nullptr, bool try_connect = true);
  wl_status_t begin();
  bool reconnect();
  uint8_t waitForConnectResult(unsigned long timeout = 60000);
  bool disconnect(bool wifi_off = false, bool erase_ap = false, unsigned long timeout = 100);
  wl_status_t status() const;
  bool isConnected() const;
  String SSID() const;
  String SSID(uint8_t index) const;
  String psk() const;
  int8_t RSSI() const;
  int32_t RSSI(uint8_t index) const;
  int32_t channel() const;
  int32_t channel(uint8_t index) const;
  wifi_auth_mode_t encryptionType(uint8_t index) const;
  uint8_t* BSSID(uint8_t index, uint8_t* buffer = nullptr);
  String BSSIDstr(uint8_t index);
  bool getNetworkInfo(uint8_t index, String& ssid, uint8_t& encryption, int32_t& rssi, uint8_t*& bssid, int32_t& channel);
  int16_t scanNetworks(bool async = false, bool show_hidden = false, bool passive = false, uint32_t max_ms_per_chan = 300, uint8_t channel = 0, const char* ssid = nullptr, const uint8_t* bssid = nullptr);
  int16_t scanComplete() const;
  void scanDelete();
  void stopScan();
  bool softAP(const char* ssid, const char* password = nullptr, int channel = 1, int hidden = 0, int max_connection = 4);
  bool softAPdisconnect(bool wifi_off = false);
  String softAPSSID() const;
  bool setTxPower(wifi_power_t power);
  wifi_power_t getTxPower() const;
  bool setSleep(wifi_ps_type_t sleep_type);
  IPAddress localIP() const;
  IPAddress softAPIP() const;
  bool enableIPv6(bool enabled = true);
  IPAddress linkLocalIPv6() const;
  IPAddress globalIPv6() const;
  IPAddress softAPlinkLocalIPv6() const;
  int hostByName(const char* host, IPAddress& result);
  std::shared_ptr<std::atomic<uint32_t>> __networkEpoch() const;
  std::weak_ptr<void> __eventLifetime() const;
  bool __networkReady() const;
  bool __registerNetworkEndpoint(const std::shared_ptr<PcNetworkEndpoint>& endpoint, uint32_t expected_epoch);

private:
  struct State;
  void __invalidateNetwork();
  std::unique_ptr<State> _state;
};

extern WiFiClass WiFi;

#include "WiFiClient.h"
#include "WiFiUdp.h"
