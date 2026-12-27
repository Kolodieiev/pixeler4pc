#include "WiFi.h"

#include <ifaddrs.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include "Network.h"
#include "pc_network.h"

static constexpr char PC_SSID[] = "Pixeler-PC";

struct WiFiClass::State
{
  struct Handler
  {
    WiFiEventId_t id;
    WiFiEventCb callback;
    WiFiEvent_t event;
  };
  struct Operation
  {
    WiFiEvent_t event;
    uint32_t generation;
    wl_status_t status;
    int16_t scan_count;
  };

  mutable std::mutex mutex;
  std::condition_variable wake;
  std::thread worker;
  std::vector<Handler> handlers;
  std::deque<Operation> pending;
  std::shared_ptr<std::atomic<uint32_t>> network_epoch{std::make_shared<std::atomic<uint32_t>>(0)};
  std::shared_ptr<void> event_lifetime{std::make_shared<uint8_t>(0)};
  std::vector<std::weak_ptr<PcNetworkEndpoint>> endpoints;
  String ssid;
  String password;
  String ap_ssid;
  uint8_t bssid[6]{0x02, 0x50, 0x49, 0x58, 0x45, 0x4c};
  WiFiEventId_t next_id{1};
  uint32_t scan_generation{0};
  uint32_t connection_generation{0};
  wifi_mode_t mode{WIFI_MODE_NULL};
  wl_status_t status{WL_DISCONNECTED};
  wifi_power_t power{WIFI_POWER_19_5dBm};
  wifi_ps_type_t sleep_type{WIFI_PS_MIN_MODEM};
  int16_t scan_result{WIFI_SCAN_FAILED};
  bool autoreconnect{false};
  bool ap_active{false};
  bool stopping{false};
  bool dispatching{false};
};

WiFiClass::WiFiClass() : _state(std::make_unique<State>())
{
  State* state = _state.get();
  state->worker = std::thread([state]()
                              {
    std::unique_lock<std::mutex> lock(state->mutex);
    while (!state->stopping)
    {
      state->wake.wait(lock, [state]() { return state->stopping || !state->pending.empty(); });
      if (state->stopping)
        break;
      const State::Operation operation = state->pending.front();
      state->pending.pop_front();
      state->wake.wait_for(lock, std::chrono::milliseconds(10), [state]() { return state->stopping; });
      if (state->stopping)
        break;
      if (operation.event == ARDUINO_EVENT_WIFI_SCAN_DONE)
      {
        if (operation.generation != state->scan_generation || state->scan_result != WIFI_SCAN_RUNNING)
          continue;
        state->scan_result = operation.scan_count;
      }
      else
      {
        if (operation.generation != state->connection_generation || !(state->mode & WIFI_MODE_STA))
          continue;
        state->status = operation.status;
      }
      state->wake.notify_all();
      const auto handlers = state->handlers;
      state->dispatching = true;
      lock.unlock();
      for (const auto& handler : handlers)
      {
        if (handler.callback && (handler.event == operation.event || handler.event == ARDUINO_EVENT_MAX))
          handler.callback(operation.event);
      }
      lock.lock();
      state->dispatching = false;
      state->wake.notify_all();
    } });
}

WiFiClass::~WiFiClass()
{
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    _state->stopping = true;
    _state->event_lifetime.reset();
  }
  _state->wake.notify_all();
  __invalidateNetwork();
  if (_state->worker.joinable())
    _state->worker.join();
}

WiFiEventId_t WiFiClass::onEvent(WiFiEventCb callback, WiFiEvent_t event)
{
  if (!callback)
    return 0;
  std::lock_guard<std::mutex> lock(_state->mutex);
  const WiFiEventId_t id = _state->next_id++;
  _state->handlers.push_back({id, callback, event});
  return id;
}

void WiFiClass::removeEvent(WiFiEventId_t id)
{
  std::unique_lock<std::mutex> lock(_state->mutex);
  auto& handlers = _state->handlers;
  handlers.erase(std::remove_if(handlers.begin(), handlers.end(), [id](const State::Handler& handler)
                                { return handler.id == id; }),
                 handlers.end());
  if (_state->worker.get_id() != std::this_thread::get_id())
    _state->wake.wait(lock, [this]()
                      { return !_state->dispatching; });
}

bool WiFiClass::mode(wifi_mode_t mode)
{
  if (mode > WIFI_MODE_APSTA)
    return false;
  bool invalidate;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    invalidate = _state->mode != WIFI_MODE_NULL && _state->mode != mode;
    _state->mode = mode;
    if (!(mode & WIFI_MODE_AP))
    {
      _state->ap_active = false;
      _state->ap_ssid = "";
    }
    if (!(mode & WIFI_MODE_STA))
    {
      ++_state->connection_generation;
      ++_state->scan_generation;
      _state->status = WL_DISCONNECTED;
      _state->scan_result = WIFI_SCAN_FAILED;
      _state->wake.notify_all();
    }
  }
  if (invalidate)
    __invalidateNetwork();
  return true;
}

wifi_mode_t WiFiClass::getMode() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->mode;
}

void WiFiClass::persistent(bool) {}
bool WiFiClass::setAutoReconnect(bool enabled)
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  _state->autoreconnect = enabled;
  return true;
}
bool WiFiClass::getAutoReconnect() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->autoreconnect;
}

wl_status_t WiFiClass::begin(const char* ssid, const char* password, int32_t, const uint8_t*, bool try_connect)
{
  if (!ssid || !*ssid)
    return WL_CONNECT_FAILED;
  bool invalidate;
  uint32_t generation;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    invalidate = _state->status == WL_CONNECTED;
    _state->mode = static_cast<wifi_mode_t>(_state->mode | WIFI_MODE_STA);
    _state->ssid = ssid;
    _state->password = password ? password : "";
    _state->status = WL_IDLE_STATUS;
    generation = ++_state->connection_generation;
  }
  if (invalidate)
    __invalidateNetwork();
  if (try_connect)
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    if (_state->connection_generation == generation && _state->status == WL_IDLE_STATUS)
    {
      const WiFiEvent_t event = _state->ssid == PC_SSID ? ARDUINO_EVENT_WIFI_STA_GOT_IP : ARDUINO_EVENT_WIFI_STA_DISCONNECTED;
      _state->pending.push_back({event, generation, event == ARDUINO_EVENT_WIFI_STA_GOT_IP ? WL_CONNECTED : WL_NO_SSID_AVAIL, 0});
      _state->wake.notify_one();
    }
  }
  return WL_IDLE_STATUS;
}

wl_status_t WiFiClass::begin(const String& ssid, const String& password, int32_t channel, const uint8_t* bssid, bool try_connect)
{
  return begin(ssid.c_str(), password.c_str(), channel, bssid, try_connect);
}
wl_status_t WiFiClass::begin()
{
  String ssid;
  String password;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    ssid = _state->ssid;
    password = _state->password;
  }
  return begin(ssid, password);
}
bool WiFiClass::reconnect()
{
  return begin() != WL_CONNECT_FAILED;
}
uint8_t WiFiClass::waitForConnectResult(unsigned long timeout)
{
  std::unique_lock<std::mutex> lock(_state->mutex);
  if (_state->status == WL_IDLE_STATUS)
  {
    const bool finished = _state->wake.wait_for(lock, std::chrono::milliseconds(timeout), [this]()
                                                { return _state->status != WL_IDLE_STATUS || _state->stopping; });
    if (!finished)
      return WL_CONNECT_FAILED;
  }
  return _state->status;
}

bool WiFiClass::disconnect(bool wifi_off, bool erase_ap, unsigned long)
{
  bool invalidate;
  bool notify;
  uint32_t generation;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    notify = (_state->mode & WIFI_MODE_STA) && _state->status == WL_CONNECTED && !wifi_off;
    invalidate = (_state->mode & WIFI_MODE_STA) && _state->status != WL_DISCONNECTED;
    generation = ++_state->connection_generation;
    _state->status = WL_DISCONNECTED;
    _state->wake.notify_all();
    if (erase_ap)
    {
      _state->ssid = "";
      _state->password = "";
    }
    if (wifi_off)
      _state->mode = static_cast<wifi_mode_t>(_state->mode & ~WIFI_MODE_STA);
  }
  if (invalidate)
    __invalidateNetwork();
  if (notify)
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    if (_state->connection_generation == generation)
    {
      _state->pending.push_back({ARDUINO_EVENT_WIFI_STA_DISCONNECTED, generation, WL_DISCONNECTED, 0});
      _state->wake.notify_one();
    }
  }
  return true;
}

wl_status_t WiFiClass::status() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->status;
}
bool WiFiClass::isConnected() const
{
  return status() == WL_CONNECTED;
}
String WiFiClass::SSID() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->ssid;
}
String WiFiClass::SSID(uint8_t index) const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return index == 0 && _state->scan_result == 1 ? String(PC_SSID) : String();
}
String WiFiClass::psk() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->password;
}
int8_t WiFiClass::RSSI() const
{
  return isConnected() ? -42 : 0;
}
int32_t WiFiClass::RSSI(uint8_t index) const
{
  return SSID(index).isEmpty() ? 0 : -42;
}
int32_t WiFiClass::channel() const
{
  return getMode() == WIFI_MODE_NULL ? 0 : 1;
}
int32_t WiFiClass::channel(uint8_t index) const
{
  return SSID(index).isEmpty() ? 0 : 1;
}
wifi_auth_mode_t WiFiClass::encryptionType(uint8_t index) const
{
  return SSID(index).isEmpty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
}
uint8_t* WiFiClass::BSSID(uint8_t index, uint8_t* buffer)
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  const bool found = index == 0 && _state->scan_result == 1;
  if (buffer)
  {
    if (found)
      std::memcpy(buffer, _state->bssid, 6);
    else
      std::memset(buffer, 0, 6);
    return buffer;
  }
  return found ? _state->bssid : nullptr;
}
String WiFiClass::BSSIDstr(uint8_t index)
{
  uint8_t address[6];
  if (SSID(index).isEmpty())
    return String();
  BSSID(index, address);
  char text[18];
  std::snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X",
                address[0], address[1], address[2], address[3], address[4], address[5]);
  return String(text);
}
bool WiFiClass::getNetworkInfo(uint8_t index, String& ssid, uint8_t& encryption, int32_t& rssi, uint8_t*& bssid, int32_t& channel)
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  if (index != 0 || _state->scan_result != 1)
    return false;
  ssid = PC_SSID;
  encryption = WIFI_AUTH_WPA2_PSK;
  rssi = -42;
  bssid = _state->bssid;
  channel = 1;
  return true;
}

int16_t WiFiClass::scanNetworks(bool async, bool, bool, uint32_t, uint8_t channel, const char* ssid, const uint8_t* bssid)
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  if (_state->scan_result == WIFI_SCAN_RUNNING)
    return WIFI_SCAN_RUNNING;
  _state->mode = static_cast<wifi_mode_t>(_state->mode | WIFI_MODE_STA);
  const int16_t count = (!ssid || std::strcmp(ssid, PC_SSID) == 0) &&
          (!bssid || std::memcmp(bssid, _state->bssid, 6) == 0) && (channel == 0 || channel == 1) ?
      1 :
      0;
  const uint32_t generation = ++_state->scan_generation;
  if (!async)
  {
    _state->scan_result = count;
    return count;
  }
  _state->scan_result = WIFI_SCAN_RUNNING;
  _state->pending.push_back({ARDUINO_EVENT_WIFI_SCAN_DONE, generation, WL_IDLE_STATUS, count});
  _state->wake.notify_one();
  return WIFI_SCAN_RUNNING;
}

int16_t WiFiClass::scanComplete() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->scan_result;
}
void WiFiClass::scanDelete()
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  ++_state->scan_generation;
  _state->scan_result = WIFI_SCAN_FAILED;
}
void WiFiClass::stopScan()
{
  scanDelete();
}

bool WiFiClass::softAP(const char* ssid, const char* password, int channel, int, int max_connection)
{
  if (!ssid || !*ssid || channel < 1 || channel > 13 || max_connection < 1 || max_connection > 10)
    return false;
  const size_t length = password ? std::strlen(password) : 0;
  if (length && (length < 8 || length > 63))
    return false;
  std::lock_guard<std::mutex> lock(_state->mutex);
  _state->mode = static_cast<wifi_mode_t>(_state->mode | WIFI_MODE_AP);
  _state->ap_active = true;
  _state->ap_ssid = ssid;
  return true;
}
bool WiFiClass::softAPdisconnect(bool wifi_off)
{
  bool invalidate;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    invalidate = _state->ap_active;
    _state->ap_active = false;
    _state->ap_ssid = "";
    if (wifi_off)
      _state->mode = static_cast<wifi_mode_t>(_state->mode & ~WIFI_MODE_AP);
  }
  if (invalidate)
    __invalidateNetwork();
  return true;
}
String WiFiClass::softAPSSID() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->ap_ssid;
}
bool WiFiClass::setTxPower(wifi_power_t power)
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  if (_state->mode == WIFI_MODE_NULL)
    return false;
  _state->power = power;
  return true;
}
wifi_power_t WiFiClass::getTxPower() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->power;
}
bool WiFiClass::setSleep(wifi_ps_type_t sleep_type)
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  if (_state->mode == WIFI_MODE_NULL)
    return false;
  _state->sleep_type = sleep_type;
  return true;
}

IPAddress WiFiClass::localIP() const
{
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    if (_state->status != WL_CONNECTED && !(_state->mode & WIFI_MODE_AP))
      return IPAddress();
  }
  const IPAddress configured = pcNetworkBindAddress();
  if (configured != IPAddress())
    return configured;
  sockaddr_in destination{};
  destination.sin_family = AF_INET;
  destination.sin_port = htons(53);
  destination.sin_addr.s_addr = htonl(0x01010101);
  const int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd >= 0)
  {
    sockaddr_in local{};
    socklen_t length = sizeof(local);
    const bool found = ::connect(fd, reinterpret_cast<sockaddr*>(&destination), sizeof(destination)) == 0 &&
        getsockname(fd, reinterpret_cast<sockaddr*>(&local), &length) == 0;
    ::close(fd);
    if (found && local.sin_addr.s_addr != INADDR_ANY)
      return IPAddress(local.sin_addr.s_addr);
  }
  return IPAddress(127, 0, 0, 1);
}
IPAddress WiFiClass::softAPIP() const
{
  if (!(getMode() & WIFI_MODE_AP))
    return IPAddress();
  return localIP();
}
bool WiFiClass::enableIPv6(bool)
{
  return getMode() != WIFI_MODE_NULL;
}
IPAddress WiFiClass::linkLocalIPv6() const
{
  if (!__networkReady())
    return IPAddress(IPv6);
  ifaddrs* interfaces = nullptr;
  if (getifaddrs(&interfaces) != 0)
    return IPAddress(IPv6);
  IPAddress result(IPv6);
  for (ifaddrs* item = interfaces; item; item = item->ifa_next)
  {
    if (!item->ifa_addr || item->ifa_addr->sa_family != AF_INET6 || !(item->ifa_flags & IFF_UP))
      continue;
    const auto* address = reinterpret_cast<const sockaddr_in6*>(item->ifa_addr);
    if (!IN6_IS_ADDR_LINKLOCAL(&address->sin6_addr))
      continue;
    const unsigned int index = if_nametoindex(item->ifa_name);
    if (index && index <= UINT8_MAX)
    {
      result = IPAddress(IPv6, address->sin6_addr.s6_addr, static_cast<uint8_t>(index));
      break;
    }
  }
  freeifaddrs(interfaces);
  return result;
}
IPAddress WiFiClass::globalIPv6() const
{
  if (!__networkReady())
    return IPAddress(IPv6);
  ifaddrs* interfaces = nullptr;
  if (getifaddrs(&interfaces) != 0)
    return IPAddress(IPv6);
  IPAddress result(IPv6);
  for (ifaddrs* item = interfaces; item; item = item->ifa_next)
  {
    if (!item->ifa_addr || item->ifa_addr->sa_family != AF_INET6 || !(item->ifa_flags & IFF_UP) ||
        (item->ifa_flags & IFF_LOOPBACK))
      continue;
    const auto* address = reinterpret_cast<const sockaddr_in6*>(item->ifa_addr);
    if (!IN6_IS_ADDR_LINKLOCAL(&address->sin6_addr) && !IN6_IS_ADDR_UNSPECIFIED(&address->sin6_addr) &&
        !IN6_IS_ADDR_MULTICAST(&address->sin6_addr))
    {
      result = IPAddress(IPv6, address->sin6_addr.s6_addr);
      break;
    }
  }
  freeifaddrs(interfaces);
  return result;
}
IPAddress WiFiClass::softAPlinkLocalIPv6() const
{
  return (getMode() & WIFI_MODE_AP) ? linkLocalIPv6() : IPAddress(IPv6);
}
int WiFiClass::hostByName(const char* host, IPAddress& result)
{
  return Network.hostByName(host, result);
}
std::shared_ptr<std::atomic<uint32_t>> WiFiClass::__networkEpoch() const
{
  return _state->network_epoch;
}
std::weak_ptr<void> WiFiClass::__eventLifetime() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->event_lifetime;
}
bool WiFiClass::__networkReady() const
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  return _state->status == WL_CONNECTED || _state->ap_active;
}
bool WiFiClass::__registerNetworkEndpoint(const std::shared_ptr<PcNetworkEndpoint>& endpoint, uint32_t expected_epoch)
{
  std::lock_guard<std::mutex> lock(_state->mutex);
  if (_state->stopping || _state->network_epoch->load() != expected_epoch ||
      (_state->status != WL_CONNECTED && !_state->ap_active))
    return false;
  auto& endpoints = _state->endpoints;
  endpoints.erase(std::remove_if(endpoints.begin(), endpoints.end(), [](const auto& item)
                                 { return item.expired(); }),
                  endpoints.end());
  endpoints.emplace_back(endpoint);
  return true;
}
void WiFiClass::__invalidateNetwork()
{
  std::vector<std::shared_ptr<PcNetworkEndpoint>> endpoints;
  {
    std::lock_guard<std::mutex> lock(_state->mutex);
    ++*_state->network_epoch;
    for (const auto& endpoint : _state->endpoints)
    {
      if (auto active = endpoint.lock())
        endpoints.push_back(std::move(active));
    }
    _state->endpoints.clear();
  }
  for (const auto& endpoint : endpoints)
    endpoint->close();
}

WiFiClass WiFi;
