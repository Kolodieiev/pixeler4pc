#pragma once

#include <functional>
#include <vector>

#include "shim/net/WiFi.h"

namespace pixeler
{
  static constexpr char STR_WIFI_SUBDIR[] = "wifi";
  static constexpr char STR_ROUTER_NOT_CONNECTED[] = "Не підключено до маршрутизатора";
  static constexpr uint8_t MAX_WIFI_CONNECTION = 10u;

  class WiFiManager
  {
  public:
    using ConnectCompleteHandler = std::function<void(void*, const String&, wl_status_t)>;
    using ScanCompleteHandler = std::function<void(void*)>;
    enum WiFiPowerLevel : uint8_t
    {
      WIFI_POWER_MIN = 0,
      WIFI_POWER_MEDIUM,
      WIFI_POWER_MAX
    };

    WiFiManager();
    ~WiFiManager();
    WiFiManager(const WiFiManager&) = delete;
    WiFiManager& operator=(const WiFiManager&) = delete;
    WiFiManager(WiFiManager&&) = delete;
    WiFiManager& operator=(WiFiManager&&) = delete;

    bool tryConnectTo(const String& ssid, const String& pwd, uint8_t wifi_chan = 0u, bool autoreconnect = false);
    bool tryConnectToKnown(const String& ssid, uint8_t wifi_chan = 0u, bool autoreconnect = false);
    bool saveSSID(const String& ssid, const String& pwd) const;
    bool forgetSSID(const String& ssid) const;
    bool hasKnownSSID(const String& ssid) const;
    String getSSIDKey(const String& ssid) const;
    bool createAP(const String& ssid, const String& pwd, uint8_t max_connection = 1u, uint8_t wifi_chan = 1u, bool is_hidden = false);
    void onConnectComplete(ConnectCompleteHandler handler, void* arg);
    void onScanComplete(ScanCompleteHandler handler, void* arg);
    bool startScan();
    std::vector<String> getScanResult();
    bool setPower(WiFiPowerLevel power_lvl);
    bool savePower(WiFiPowerLevel power_lvl);
    WiFiPowerLevel getPower() const;
    bool isConnected() const;
    bool isApEnabled() const;
    String getSSID() const;
    void disconnect();
    bool isEnabled() const;
    bool enable();
    void disable();
    bool toggle();
    String getIP() const;
    bool isBusy() const;

  private:
    enum OperationState : uint8_t
    {
      OP_IDLE,
      OP_PREPARING,
      OP_SCANNING,
      OP_CONNECTING
    };
    bool ensureEventsRegistered();
    void recoverIfTimedOut();
    void resetOpState(OperationState expected);
    WiFiPowerLevel readPowerSettings() const;
    bool savePowerSettings(WiFiPowerLevel power) const;
    void handleConnDone(wl_status_t status);
    void handleScanDone();
    static void onEvent(WiFiEvent_t event);

    ScanCompleteHandler _scan_complete_handler{nullptr};
    ConnectCompleteHandler _connect_complete_handler{nullptr};
    std::weak_ptr<void> _event_lifetime;
    String _last_ssid;
    SemaphoreHandle_t _mutex{nullptr};
    void* _scan_complete_handler_arg{nullptr};
    void* _connect_complete_handler_arg{nullptr};
    uint32_t _op_start_ms{0};
    uint32_t _op_timeout_ms{0};
    WiFiEventId_t _scan_event_id{0};
    WiFiEventId_t _disconnect_event_id{0};
    WiFiEventId_t _got_ip_event_id{0};
    OperationState _op_state{OP_IDLE};
    bool _events_registered{false};
  };

  extern WiFiManager _wifi;
}  // namespace pixeler
