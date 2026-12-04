#include "WiFiManager.h"

#include <algorithm>
#include <cstdlib>

#include "esp_wifi.h"
#include "manager/SettingsManager.h"

static constexpr char STR_PREF_WIFI_POWER[] = "wifipower";
static constexpr uint32_t WIFI_OPERATION_TIMEOUT_MS = 15000;

namespace pixeler
{
  WiFiManager::WiFiManager() : _mutex{xSemaphoreCreateMutex()} {}
  WiFiManager::~WiFiManager()
  {
    if (!_event_lifetime.expired())
    {
      WiFi.removeEvent(_scan_event_id);
      WiFi.removeEvent(_disconnect_event_id);
      WiFi.removeEvent(_got_ip_event_id);
    }
    if (_mutex)
      vSemaphoreDelete(_mutex);
  }

  bool WiFiManager::ensureEventsRegistered()
  {
    if (!_mutex || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return false;
    if (!_events_registered)
    {
      _event_lifetime = WiFi.__eventLifetime();
      _scan_event_id = WiFi.onEvent(onEvent, ARDUINO_EVENT_WIFI_SCAN_DONE);
      _disconnect_event_id = WiFi.onEvent(onEvent, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
      _got_ip_event_id = WiFi.onEvent(onEvent, ARDUINO_EVENT_WIFI_STA_GOT_IP);
      _events_registered = true;
    }
    xSemaphoreGive(_mutex);
    return true;
  }

  void WiFiManager::recoverIfTimedOut()
  {
    OperationState expired = OP_IDLE;
    if (!_mutex || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return;
    if ((_op_state == OP_SCANNING || _op_state == OP_CONNECTING) &&
        static_cast<uint32_t>(millis() - _op_start_ms) >= _op_timeout_ms)
    {
      expired = _op_state;
      _op_state = OP_IDLE;
    }
    xSemaphoreGive(_mutex);
    if (expired == OP_SCANNING)
    {
      esp_wifi_scan_stop();
      WiFi.scanDelete();
    }
    else if (expired == OP_CONNECTING)
      WiFi.disconnect(false);
  }

  void WiFiManager::resetOpState(OperationState expected)
  {
    if (!_mutex || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return;
    if (_op_state == expected)
      _op_state = OP_IDLE;
    xSemaphoreGive(_mutex);
  }

  bool WiFiManager::tryConnectTo(const String& ssid, const String& pwd, uint8_t wifi_chan, bool autoreconnect)
  {
    if (ssid.isEmpty())
      return false;
    recoverIfTimedOut();
    if (!ensureEventsRegistered() || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return false;
    if (_op_state != OP_IDLE)
    {
      xSemaphoreGive(_mutex);
      return false;
    }
    _op_state = OP_PREPARING;
    xSemaphoreGive(_mutex);
    if (isApEnabled())
      WiFi.softAPdisconnect(false);
    if (WiFi.getMode() == WIFI_MODE_STA)
    {
      const bool was_connected = isConnected();
      WiFi.disconnect(false);
      if (was_connected)
        delay(100);
    }
    else
    {
      WiFi.persistent(false);
      if (!WiFi.mode(WIFI_MODE_STA))
      {
        resetOpState(OP_PREPARING);
        return false;
      }
      setPower(readPowerSettings());
    }
    wifi_chan = std::min<uint8_t>(wifi_chan, 13);
    if (xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return false;
    if (_op_state != OP_PREPARING)
    {
      xSemaphoreGive(_mutex);
      return false;
    }
    _last_ssid = ssid;
    _op_state = OP_CONNECTING;
    _op_start_ms = static_cast<uint32_t>(millis());
    _op_timeout_ms = WIFI_OPERATION_TIMEOUT_MS;
    xSemaphoreGive(_mutex);
    WiFi.setAutoReconnect(autoreconnect);
    WiFi.persistent(false);
    if (WiFi.begin(ssid.c_str(), pwd.isEmpty() ? nullptr : pwd.c_str(), wifi_chan) == WL_CONNECT_FAILED)
    {
      resetOpState(OP_CONNECTING);
      return false;
    }
    return true;
  }

  bool WiFiManager::tryConnectToKnown(const String& ssid, uint8_t wifi_chan, bool autoreconnect)
  {
    const String pwd = getSSIDKey(ssid);
    return !pwd.isEmpty() && tryConnectTo(ssid, pwd, wifi_chan, autoreconnect);
  }
  bool WiFiManager::saveSSID(const String& ssid, const String& pwd) const
  {
    return !ssid.isEmpty() && SettingsManager::set(ssid, pwd, STR_WIFI_SUBDIR);
  }
  bool WiFiManager::forgetSSID(const String& ssid) const
  {
    return !ssid.isEmpty() && SettingsManager::remove(ssid, STR_WIFI_SUBDIR);
  }
  bool WiFiManager::hasKnownSSID(const String& ssid) const
  {
    return !ssid.isEmpty() && !SettingsManager::get(ssid, STR_WIFI_SUBDIR).isEmpty();
  }
  String WiFiManager::getSSIDKey(const String& ssid) const
  {
    return ssid.isEmpty() ? String() : SettingsManager::get(ssid, STR_WIFI_SUBDIR);
  }

  bool WiFiManager::createAP(const String& ssid, const String& pwd, uint8_t max_connection, uint8_t wifi_chan, bool is_hidden)
  {
    if (ssid.isEmpty() || (!pwd.isEmpty() && (pwd.length() < 8 || pwd.length() > 63)))
      return false;
    recoverIfTimedOut();
    if (!_mutex || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return false;
    if (_op_state != OP_IDLE)
    {
      xSemaphoreGive(_mutex);
      return false;
    }
    _op_state = OP_PREPARING;
    xSemaphoreGive(_mutex);
    if (isConnected())
      WiFi.disconnect(false);
    WiFi.persistent(false);
    if (!WiFi.mode(WIFI_MODE_AP))
    {
      resetOpState(OP_PREPARING);
      return false;
    }
    const bool result = WiFi.softAP(ssid.c_str(), pwd.isEmpty() ? nullptr : pwd.c_str(), std::clamp<uint8_t>(wifi_chan, 1, 13),
                                    is_hidden, std::clamp<uint8_t>(max_connection, 1, MAX_WIFI_CONNECTION));
    delay(100);
    if (result)
      setPower(readPowerSettings());
    resetOpState(OP_PREPARING);
    return result;
  }
  void WiFiManager::onConnectComplete(ConnectCompleteHandler handler, void* arg)
  {
    if (!_mutex || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return;
    _connect_complete_handler = std::move(handler);
    _connect_complete_handler_arg = arg;
    xSemaphoreGive(_mutex);
  }
  void WiFiManager::onScanComplete(ScanCompleteHandler handler, void* arg)
  {
    if (!_mutex || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return;
    _scan_complete_handler = std::move(handler);
    _scan_complete_handler_arg = arg;
    xSemaphoreGive(_mutex);
  }
  bool WiFiManager::startScan()
  {
    recoverIfTimedOut();
    if (!ensureEventsRegistered() || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return false;
    if (_op_state != OP_IDLE)
    {
      xSemaphoreGive(_mutex);
      return false;
    }
    _op_state = OP_PREPARING;
    xSemaphoreGive(_mutex);
    if (WiFi.getMode() != WIFI_MODE_STA)
    {
      if (isApEnabled())
        WiFi.softAPdisconnect(false);
      WiFi.persistent(false);
      if (!WiFi.mode(WIFI_MODE_STA))
      {
        resetOpState(OP_PREPARING);
        return false;
      }
      setPower(readPowerSettings());
    }
    else if (!isConnected())
      WiFi.disconnect(false);
    WiFi.scanDelete();
    if (xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return false;
    if (_op_state != OP_PREPARING)
    {
      xSemaphoreGive(_mutex);
      return false;
    }
    _op_state = OP_SCANNING;
    _op_start_ms = static_cast<uint32_t>(millis());
    _op_timeout_ms = WIFI_OPERATION_TIMEOUT_MS;
    xSemaphoreGive(_mutex);
    if (WiFi.scanNetworks(true) != WIFI_SCAN_RUNNING)
    {
      resetOpState(OP_SCANNING);
      return false;
    }
    return true;
  }
  std::vector<String> WiFiManager::getScanResult()
  {
    std::vector<String> result;
    recoverIfTimedOut();
    if (isBusy())
      return result;
    const int16_t count = WiFi.scanComplete();
    if (count < 0)
      return result;
    for (int16_t i = 0; i < count; ++i)
      result.emplace_back(WiFi.SSID(static_cast<uint8_t>(i)));
    WiFi.scanDelete();
    return result;
  }
  bool WiFiManager::setPower(WiFiPowerLevel power)
  {
    switch (power)
    {
      case WIFI_POWER_MIN:
        return WiFi.setTxPower(WIFI_POWER_5dBm);
      case WIFI_POWER_MEDIUM:
        return WiFi.setTxPower(WIFI_POWER_15dBm);
      case WIFI_POWER_MAX:
        return WiFi.setTxPower(WIFI_POWER_19_5dBm);
      default:
        return false;
    }
  }
  bool WiFiManager::savePower(WiFiPowerLevel power)
  {
    if (power > WIFI_POWER_MAX)
      return false;
    if (isEnabled())
      setPower(power);
    return savePowerSettings(power);
  }
  WiFiManager::WiFiPowerLevel WiFiManager::getPower() const
  {
    const wifi_power_t power = WiFi.getTxPower();
    return power > WIFI_POWER_15dBm ? WIFI_POWER_MAX : power > WIFI_POWER_5dBm ? WIFI_POWER_MEDIUM :
                                                                                 WIFI_POWER_MIN;
  }
  WiFiManager::WiFiPowerLevel WiFiManager::readPowerSettings() const
  {
    const String value = SettingsManager::get(STR_PREF_WIFI_POWER, STR_WIFI_SUBDIR);
    const int power = value.isEmpty() ? 0 : std::atoi(value.c_str());
    return power >= WIFI_POWER_MIN && power <= WIFI_POWER_MAX ? static_cast<WiFiPowerLevel>(power) : WIFI_POWER_MIN;
  }
  bool WiFiManager::savePowerSettings(WiFiPowerLevel power) const
  {
    return SettingsManager::set(STR_PREF_WIFI_POWER, String(power), STR_WIFI_SUBDIR);
  }
  bool WiFiManager::isConnected() const
  {
    return WiFi.status() == WL_CONNECTED;
  }
  bool WiFiManager::isApEnabled() const
  {
    return (WiFi.getMode() & WIFI_MODE_AP) != 0;
  }
  String WiFiManager::getSSID() const
  {
    return isConnected() ? WiFi.SSID() : String();
  }
  void WiFiManager::disconnect()
  {
    resetOpState(OP_CONNECTING);
    WiFi.disconnect(false);
    delay(100);
  }
  bool WiFiManager::isEnabled() const
  {
    return WiFi.getMode() != WIFI_MODE_NULL;
  }
  bool WiFiManager::enable()
  {
    if (!ensureEventsRegistered())
      return false;
    if (WiFi.getMode() == WIFI_MODE_STA)
      return true;
    if (isApEnabled())
      WiFi.softAPdisconnect(false);
    WiFi.persistent(false);
    const bool result = WiFi.mode(WIFI_MODE_STA);
    if (result)
      setPower(readPowerSettings());
    return result;
  }
  void WiFiManager::disable()
  {
    OperationState previous = OP_IDLE;
    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE)
    {
      previous = _op_state;
      _op_state = OP_IDLE;
      xSemaphoreGive(_mutex);
    }
    if (previous == OP_SCANNING)
      esp_wifi_scan_stop();
    WiFi.setAutoReconnect(false);
    if (isApEnabled())
      WiFi.softAPdisconnect(false);
    WiFi.disconnect(false);
    WiFi.mode(WIFI_OFF);
    WiFi.scanDelete();
  }
  bool WiFiManager::toggle()
  {
    if (isEnabled())
    {
      disable();
      return true;
    }
    recoverIfTimedOut();
    return !isBusy() && enable();
  }
  String WiFiManager::getIP() const
  {
    return isApEnabled() ? WiFi.softAPIP().toString() : isConnected() ? WiFi.localIP().toString() :
                                                                        String();
  }
  bool WiFiManager::isBusy() const
  {
    if (!_mutex || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return false;
    bool busy = _op_state != OP_IDLE;
    if (busy && (_op_state == OP_SCANNING || _op_state == OP_CONNECTING) &&
        static_cast<uint32_t>(millis() - _op_start_ms) >= _op_timeout_ms)
      busy = false;
    xSemaphoreGive(_mutex);
    return busy;
  }
  void WiFiManager::handleConnDone(wl_status_t status)
  {
    ConnectCompleteHandler handler;
    void* arg;
    String ssid;
    if (!_mutex || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return;
    if (_op_state != OP_CONNECTING)
    {
      xSemaphoreGive(_mutex);
      return;
    }
    _op_state = OP_IDLE;
    handler = _connect_complete_handler;
    arg = _connect_complete_handler_arg;
    ssid = _last_ssid;
    xSemaphoreGive(_mutex);
    if (handler)
      handler(arg, ssid, status);
  }
  void WiFiManager::handleScanDone()
  {
    ScanCompleteHandler handler;
    void* arg;
    if (!_mutex || xSemaphoreTake(_mutex, portMAX_DELAY) != pdTRUE)
      return;
    if (_op_state != OP_SCANNING)
    {
      xSemaphoreGive(_mutex);
      return;
    }
    _op_state = OP_IDLE;
    handler = _scan_complete_handler;
    arg = _scan_complete_handler_arg;
    xSemaphoreGive(_mutex);
    if (handler)
      handler(arg);
    else
      WiFi.scanDelete();
  }
  void WiFiManager::onEvent(WiFiEvent_t event)
  {
    if (event == ARDUINO_EVENT_WIFI_SCAN_DONE)
      _wifi.handleScanDone();
    else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP)
      _wifi.handleConnDone(WL_CONNECTED);
    else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
    {
      const wl_status_t status = WiFi.status();
      _wifi.handleConnDone(status == WL_CONNECTED ? WL_DISCONNECTED : status);
    }
  }
  WiFiManager _wifi;
}  // namespace pixeler
