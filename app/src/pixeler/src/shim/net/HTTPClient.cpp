#include "HTTPClient.h"
#include "defines.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <thread>

static String formatHttpHost(const String& host)
{
  return host.indexOf(':') >= 0 && !(host.startsWith("[") && host.endsWith("]")) ? String("[") + host + "]" : host;
}

HTTPClient::~HTTPClient() { end(); }

bool HTTPClient::parseURL(const String& url)
{
  const bool secure = url.startsWith("https://");
  if (!secure && !url.startsWith("http://"))
    return false;
  const unsigned int start = secure ? 8 : 7;
  int path = url.indexOf('/', start);
  const int query = url.indexOf('?', start);
  if (query >= 0 && (path < 0 || query < path))
    path = query;
  const String authority = path < 0 ? url.substring(start) : url.substring(start, path);
  int colon = -1;
  String host;
  if (authority.startsWith("["))
  {
    const int closing = authority.indexOf(']');
    if (closing < 0)
      return false;
    host = authority.substring(1, closing);
    if (static_cast<unsigned int>(closing + 1) < authority.length())
    {
      if (authority[closing + 1] != ':')
        return false;
      colon = closing + 1;
    }
  }
  else
  {
    colon = authority.lastIndexOf(':');
    host = colon < 0 ? authority : authority.substring(0, colon);
  }
  const String port_text = colon < 0 ? String() : authority.substring(colon + 1);
  if (colon >= 0)
  {
    if (port_text.isEmpty())
      return false;
    for (size_t i = 0; i < port_text.length(); ++i)
    {
      if (port_text[i] < '0' || port_text[i] > '9')
        return false;
    }
  }
  const long port = colon < 0 ? (secure ? 443 : 80) : port_text.toInt();
  if (host.isEmpty() || port < 1 || port > 65535 || authority.indexOf('@') >= 0)
    return false;
  _host = host;
  _port = static_cast<uint16_t>(port);
  _secure = secure;
  _uri = path < 0 ? String("/") : url.substring(path);
  if (_uri.startsWith("?"))
    _uri = String("/") + _uri;
  return true;
}

bool HTTPClient::begin(NetworkClient& client, String url)
{
  end();
  if (!parseURL(url))
    return false;
  _client = &client;
  return true;
}
bool HTTPClient::begin(NetworkClient& client, String host, uint16_t port, String uri, bool https)
{
  return begin(client, String(https ? "https://" : "http://") + formatHttpHost(host) + ":" + String(port) + uri);
}
bool HTTPClient::begin(String url)
{
  end();
  _ca_certificate = "";
  _client_certificate = "";
  _client_key = "";
  if (!parseURL(url))
    return false;
  if (_secure)
  {
    auto client = std::make_unique<NetworkClientSecure>();
    if (_insecure)
      client->setInsecure();
    else if (_system_ca)
      client->useBuiltinCACertBundle();
    _owned_client = std::move(client);
  }
  else
    _owned_client = std::make_unique<NetworkClient>();
  _client = _owned_client.get();
  return true;
}
bool HTTPClient::begin(String url, const char* certificate)
{
  if (!begin(url))
    return false;
  auto* secure = dynamic_cast<NetworkClientSecure*>(_client);
  if (!secure)
    return false;
  _ca_certificate = certificate ? certificate : "";
  if (certificate)
  {
    _insecure = false;
    _system_ca = false;
    secure->setCACert(certificate);
  }
  return true;
}
bool HTTPClient::begin(String host, uint16_t port, String uri)
{
  return begin(String("http://") + formatHttpHost(host) + ":" + String(port) + uri);
}
bool HTTPClient::begin(String host, uint16_t port, String uri, const char* certificate)
{
  return begin(String("https://") + formatHttpHost(host) + ":" + String(port) + uri, certificate);
}
bool HTTPClient::begin(String host, uint16_t port, String uri, const char* certificate,
                       const char* client_certificate, const char* client_key)
{
  if (!begin(host, port, uri, certificate))
    return false;
  auto* secure = static_cast<NetworkClientSecure*>(_client);
  _client_certificate = client_certificate ? client_certificate : "";
  _client_key = client_key ? client_key : "";
  secure->setCertificate(client_certificate);
  secure->setPrivateKey(client_key);
  return true;
}
void HTTPClient::end()
{
  if (_client)
    _client->stop();
  _client = nullptr;
  _owned_client.reset();
  _request_headers.clear();
  _response_headers.clear();
  _size = -1;
  _response_consumed = false;
  _response_reuse_allowed = false;
}
bool HTTPClient::connected() { return _client && _client->connected(); }
void HTTPClient::setReuse(bool reuse) { _reuse = reuse; }
void HTTPClient::setUserAgent(const String& value) { _user_agent = value; }
void HTTPClient::setAcceptEncoding(const String& value) { _accept_encoding = value; }
void HTTPClient::setAuthorization(const char* user, const char* password)
{
  static constexpr char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const String input = String(user ? user : "") + ":" + String(password ? password : "");
  _authorization = "";
  for (size_t i = 0; i < input.length(); i += 3)
  {
    const uint32_t first = static_cast<uint8_t>(input[i]);
    const uint32_t second = i + 1 < input.length() ? static_cast<uint8_t>(input[i + 1]) : 0;
    const uint32_t third = i + 2 < input.length() ? static_cast<uint8_t>(input[i + 2]) : 0;
    const uint32_t value = (first << 16) | (second << 8) | third;
    _authorization += alphabet[(value >> 18) & 63];
    _authorization += alphabet[(value >> 12) & 63];
    _authorization += i + 1 < input.length() ? alphabet[(value >> 6) & 63] : '=';
    _authorization += i + 2 < input.length() ? alphabet[value & 63] : '=';
  }
}
void HTTPClient::setAuthorization(const char* authorization) { _authorization = authorization ? authorization : ""; }
void HTTPClient::setAuthorizationType(const char* type) { _authorization_type = type ? type : "Basic"; }
void HTTPClient::setConnectTimeout(int32_t timeout) { _connect_timeout = timeout; }
void HTTPClient::setTimeout(uint16_t timeout) { _timeout = timeout; }
void HTTPClient::useBuiltinCACertBundle()
{
  _system_ca = true;
  _insecure = false;
  _ca_certificate = "";
  if (auto* secure = dynamic_cast<NetworkClientSecure*>(_owned_client.get()))
    secure->useBuiltinCACertBundle();
}
void HTTPClient::setInsecure()
{
  _insecure = true;
  _system_ca = false;
  if (auto* secure = dynamic_cast<NetworkClientSecure*>(_owned_client.get()))
    secure->setInsecure();
}
void HTTPClient::setFollowRedirects(followRedirects_t follow) { _follow_redirects = follow; }
void HTTPClient::setRedirectLimit(uint16_t limit) { _redirect_limit = limit; }
uint16_t HTTPClient::getRedirectLimit() const { return _redirect_limit; }
bool HTTPClient::setURL(const String& url)
{
  if (url.startsWith("/"))
  {
    _uri = url;
    _size = -1;
    _response_consumed = false;
    return true;
  }
  if ((_secure && !url.startsWith("https://")) || (!_secure && !url.startsWith("http://")))
    return false;
  return parseURL(url);
}
void HTTPClient::useHTTP10(bool enabled)
{
  _http10 = enabled;
  _reuse = !enabled;
}
int HTTPClient::GET() { return sendRequest("GET"); }
int HTTPClient::PATCH(uint8_t* payload, size_t size) { return sendRequest("PATCH", payload, size); }
int HTTPClient::PATCH(String payload) { return sendRequest("PATCH", payload); }
int HTTPClient::POST(uint8_t* payload, size_t size) { return sendRequest("POST", payload, size); }
int HTTPClient::POST(String payload) { return sendRequest("POST", payload); }
int HTTPClient::PUT(uint8_t* payload, size_t size) { return sendRequest("PUT", payload, size); }
int HTTPClient::PUT(String payload) { return sendRequest("PUT", payload); }
int HTTPClient::sendRequest(const char* type, String payload)
{
  return sendRequest(type, reinterpret_cast<uint8_t*>(payload.begin()), payload.length());
}

int HTTPClient::sendRequest(const char* type, uint8_t* payload, size_t size)
{
  return sendRequestInternal(type, payload, size, nullptr);
}

int HTTPClient::sendRequestInternal(const char* type, const uint8_t* payload, size_t size, Stream* stream)
{
  if (!_client || !type)
    return HTTPC_ERROR_NOT_CONNECTED;
  if (_secure && dynamic_cast<NetworkClientSecure*>(_client) == nullptr)
  {
    log_e("HTTPClient: HTTPS-запит до %s:%u вимагає NetworkClientSecure", _host.c_str(), static_cast<unsigned int>(_port));
    return HTTPC_ERROR_CONNECTION_REFUSED;
  }
  _client->setTimeout(_timeout);
  const bool can_reuse = _reuse && _response_consumed && _response_reuse_allowed &&
                         _connected_host == _host && _connected_port == _port &&
                         _connected_secure == _secure && _client->connected();
  if (!can_reuse)
  {
    _client->stop();
    if (!_client->connect(_host.c_str(), _port, _connect_timeout))
    {
      log_e("HTTPClient: не вдалося встановити %s-з'єднання з %s:%u",
            _secure ? "HTTPS" : "HTTP", _host.c_str(), static_cast<unsigned int>(_port));
      return HTTPC_ERROR_CONNECTION_REFUSED;
    }
    _connected_host = _host;
    _connected_port = _port;
    _connected_secure = _secure;
  }
  _response_consumed = false;
  _response_reuse_allowed = false;
  resetResponseHeaders();
  _location = "";
  _size = -1;
  _chunked = false;
  String request = String(type) + " " + _uri + (_http10 ? " HTTP/1.0\r\nHost: " : " HTTP/1.1\r\nHost: ") + formatHttpHost(_host);
  if ((_secure && _port != 443) || (!_secure && _port != 80))
    request += String(":") + String(_port);
  request += String("\r\nUser-Agent: ") + _user_agent + "\r\nAccept-Encoding: " + _accept_encoding +
             (_reuse ? "\r\nConnection: keep-alive\r\n" : "\r\nConnection: close\r\n");
  if (!_authorization.isEmpty())
    request += String("Authorization: ") + _authorization_type + " " + _authorization + "\r\n";
  const String cookies = cookieHeader();
  if (!cookies.isEmpty())
    request += String("Cookie: ") + cookies + "\r\n";
  const auto request_headers = _request_headers;
  for (const auto& header : request_headers)
    request += header.name + ": " + header.value + "\r\n";
  if ((stream && size) || (!stream && (payload || size || std::strcmp(type, "POST") == 0 ||
                                      std::strcmp(type, "PUT") == 0 || std::strcmp(type, "PATCH") == 0)))
    request += String("Content-Length: ") + String(static_cast<unsigned long>(size)) + "\r\n";
  request += "\r\n";
  _request_headers.clear();
  if (_client->write(reinterpret_cast<const uint8_t*>(request.c_str()), request.length()) != request.length())
  {
    _client->stop();
    return HTTPC_ERROR_SEND_HEADER_FAILED;
  }
  if (stream)
  {
    uint8_t buffer[1024];
    size_t remaining = size;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
    while (remaining || !size)
    {
      const int available = stream->available();
      if (available < 0)
        break;
      if (!available)
      {
        if (std::chrono::steady_clock::now() >= deadline || !_client->connected())
          break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        continue;
      }
      size_t wanted = std::min(static_cast<size_t>(available), sizeof(buffer));
      if (size)
        wanted = std::min(wanted, remaining);
      const size_t count = stream->readBytes(buffer, wanted);
      if (!count || _client->write(buffer, count) != count)
      {
        _client->stop();
        return HTTPC_ERROR_SEND_PAYLOAD_FAILED;
      }
      if (size)
        remaining -= count;
      deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
    }
    if (remaining)
    {
      _client->stop();
      return HTTPC_ERROR_SEND_PAYLOAD_FAILED;
    }
  }
  else if (size && (!payload || _client->write(payload, size) != size))
  {
    _client->stop();
    return HTTPC_ERROR_SEND_PAYLOAD_FAILED;
  }
  const int status = readResponseHeaders();
  if (status < 0)
  {
    _client->stop();
    return status;
  }
  if (std::strcmp(type, "HEAD") == 0 || status == 204 || status == 304 || _size == 0)
    _response_consumed = true;
  const bool is_redirect = status == 301 || status == 302 || status == 303 || status == 307;
  const bool is_safe_method = std::strcmp(type, "GET") == 0 || std::strcmp(type, "HEAD") == 0;
  const bool redirect_as_get = status == 302 || status == 303;
  if (!stream && is_redirect && !_location.isEmpty() && _follow_redirects != HTTPC_DISABLE_FOLLOW_REDIRECTS &&
      (redirect_as_get || _follow_redirects == HTTPC_FORCE_FOLLOW_REDIRECTS || is_safe_method))
  {
    if (_redirect_depth >= _redirect_limit)
      return status;
    String next = _location;
    if (next.startsWith("/"))
      next = String(_secure ? "https://" : "http://") + formatHttpHost(_host) + ":" + String(_port) + next;
    else if (!next.startsWith("http://") && !next.startsWith("https://"))
    {
      const int slash = _uri.lastIndexOf('/');
      const String prefix = slash < 0 ? String("/") : _uri.substring(0, slash + 1);
      next = String(_secure ? "https://" : "http://") + formatHttpHost(_host) + ":" + String(_port) + prefix + next;
    }
    const bool previous_secure = _secure;
    if (!parseURL(next))
      return HTTPC_ERROR_ENCODING;
    if (_secure != previous_secure)
    {
      if (!_owned_client)
        return HTTPC_ERROR_ENCODING;
      _client->stop();
      if (_secure)
      {
        auto client = std::make_unique<NetworkClientSecure>();
        if (_insecure)
          client->setInsecure();
        else if (!_ca_certificate.isEmpty())
          client->setCACert(_ca_certificate.c_str());
        else if (_system_ca)
          client->useBuiltinCACertBundle();
        if (!_client_certificate.isEmpty())
          client->setCertificate(_client_certificate.c_str());
        if (!_client_key.isEmpty())
          client->setPrivateKey(_client_key.c_str());
        _owned_client = std::move(client);
      }
      else
        _owned_client = std::make_unique<NetworkClient>();
      _client = _owned_client.get();
    }
    _request_headers = request_headers;
    ++_redirect_depth;
    const int result = redirect_as_get ? sendRequestInternal("GET", nullptr, 0, nullptr)
                                       : sendRequestInternal(type, payload, size, nullptr);
    --_redirect_depth;
    return result;
  }
  return status;
}

int HTTPClient::sendRequest(const char* type, Stream* stream, size_t size)
{
  if (!stream)
    return HTTPC_ERROR_NO_STREAM;
  return sendRequestInternal(type, nullptr, size, stream);
}

bool HTTPClient::readLine(String& line)
{
  line = "";
  auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
  while (std::chrono::steady_clock::now() < deadline)
  {
    const int value = _client->read();
    if (value >= 0)
    {
      deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
      if (value == '\n')
      {
        if (line.endsWith("\r"))
          line.remove(line.length() - 1);
        return true;
      }
      line += static_cast<char>(value);
      if (line.length() > 16384)
        return false;
    }
    else if (!_client->connected())
      return false;
    else
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return false;
}

int HTTPClient::readResponseHeaders()
{
  String line;
  for (;;)
  {
    if (!readLine(line) || !line.startsWith("HTTP/"))
      return HTTPC_ERROR_NO_HTTP_SERVER;
    const int space = line.indexOf(' ');
    if (space < 0)
      return HTTPC_ERROR_NO_HTTP_SERVER;
    const int status = line.substring(space + 1).toInt();
    _response_reuse_allowed = !line.startsWith("HTTP/1.0");
    bool complete = false;
    while (readLine(line))
    {
      if (line.isEmpty())
      {
        complete = true;
        break;
      }
      const int colon = line.indexOf(':');
      if (colon < 0)
        continue;
      String name = line.substring(0, colon);
      String value = line.substring(colon + 1);
      value.trim();
      if (name.equalsIgnoreCase("Content-Length"))
        _size = value.toInt();
      else if (name.equalsIgnoreCase("Transfer-Encoding"))
      {
        value.toLowerCase();
        _chunked = value.indexOf("chunked") >= 0;
      }
      else if (name.equalsIgnoreCase("Location"))
        _location = value;
      else if (name.equalsIgnoreCase("Set-Cookie"))
        storeCookie(value);
      else if (name.equalsIgnoreCase("Connection"))
      {
        String connection = value;
        connection.toLowerCase();
        if (connection.indexOf("close") >= 0)
          _response_reuse_allowed = false;
        else if (connection.indexOf("keep-alive") >= 0)
          _response_reuse_allowed = true;
      }
      if (_collect_all)
        _response_headers.push_back({name, value});
      else
      {
        for (auto& header : _response_headers)
        {
          if (header.name.equalsIgnoreCase(name))
          {
            header.value = value;
            break;
          }
        }
      }
    }
    if (!complete)
      return HTTPC_ERROR_READ_TIMEOUT;
    if (status >= 100 && status < 200 && status != 101)
    {
      resetResponseHeaders();
      _size = -1;
      _chunked = false;
      continue;
    }
    if (_chunked)
      _size = -1;
    else if (_size < 0)
      _response_reuse_allowed = false;
    return status;
  }
}

void HTTPClient::addHeader(const String& name, const String& value, bool first, bool replace)
{
  if (replace)
  {
    _request_headers.erase(std::remove_if(_request_headers.begin(), _request_headers.end(),
      [&name](const Header& header) { return header.name.equalsIgnoreCase(name); }), _request_headers.end());
  }
  if (first)
    _request_headers.insert(_request_headers.begin(), {name, value});
  else
    _request_headers.push_back({name, value});
}
void HTTPClient::collectAllHeaders(bool collect_all) { _collect_all = collect_all; }
void HTTPClient::resetResponseHeaders()
{
  _response_headers.clear();
  if (!_collect_all)
  {
    for (const auto& key : _collected_headers)
      _response_headers.push_back({key, String()});
  }
}
void HTTPClient::collectHeaders(const char* keys[], size_t count)
{
  if (_collect_all)
    return;
  _collected_headers.clear();
  for (size_t i = 0; i < count; ++i)
    _collected_headers.emplace_back(keys[i]);
  resetResponseHeaders();
}
String HTTPClient::header(const char* name)
{
  for (const auto& item : _response_headers)
    if (item.name.equalsIgnoreCase(name) && !item.value.isEmpty())
      return item.value;
  return String();
}
String HTTPClient::header(size_t index) { return index < _response_headers.size() ? _response_headers[index].value : String(); }
String HTTPClient::headerName(size_t index) { return index < _response_headers.size() ? _response_headers[index].name : String(); }
int HTTPClient::headers() { return static_cast<int>(_response_headers.size()); }
bool HTTPClient::hasHeader(const char* name)
{
  for (const auto& item : _response_headers)
    if (item.name.equalsIgnoreCase(name) && !item.value.isEmpty())
      return true;
  return false;
}
int HTTPClient::getSize() { return _size; }
const String& HTTPClient::getLocation() { return _location; }
NetworkClient& HTTPClient::getStream() { return connected() ? *_client : _empty_client; }
NetworkClient* HTTPClient::getStreamPtr() { return connected() ? _client : nullptr; }
NetworkClient* HTTPClient::getClient() { return _client; }

int HTTPClient::transferBody(Stream* output)
{
  if (!_client || !output)
    return HTTPC_ERROR_NO_STREAM;
  int total = 0;
  int remaining = _size;
  uint8_t buffer[1024];
  for (;;)
  {
    if (_chunked)
    {
      String line;
      if (!readLine(line))
        return HTTPC_ERROR_READ_TIMEOUT;
      char* end = nullptr;
      const unsigned long chunk = std::strtoul(line.c_str(), &end, 16);
      if (end == line.c_str() || chunk > static_cast<unsigned long>(INT32_MAX))
        return HTTPC_ERROR_ENCODING;
      remaining = static_cast<int>(chunk);
      if (!remaining)
      {
        while (readLine(line) && !line.isEmpty()) {}
        break;
      }
    }
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
    while (remaining != 0)
    {
      const size_t wanted = remaining < 0 ? sizeof(buffer) : std::min<size_t>(remaining, sizeof(buffer));
      const int count = _client->read(buffer, wanted);
      if (count <= 0)
      {
        if (!_client->connected())
          return remaining < 0 ? total : HTTPC_ERROR_CONNECTION_LOST;
        if (std::chrono::steady_clock::now() >= deadline)
          return HTTPC_ERROR_READ_TIMEOUT;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        continue;
      }
      deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_timeout);
      if (output->write(buffer, static_cast<size_t>(count)) != static_cast<size_t>(count))
        return HTTPC_ERROR_STREAM_WRITE;
      total += count;
      if (remaining > 0)
        remaining -= count;
      if (remaining < 0 && !_client->connected() && !_client->available())
        return total;
    }
    if (!_chunked)
      break;
    String line;
    if (!readLine(line) || !line.isEmpty())
      return HTTPC_ERROR_ENCODING;
  }
  return total;
}
int HTTPClient::writeToStream(Stream* stream)
{
  const int result = transferBody(stream);
  _response_consumed = result >= 0;
  if (result < 0 && _client)
    _client->stop();
  return result;
}

String HTTPClient::getString()
{
  class StringStream : public Stream
  {
  public:
    String value;
    size_t write(uint8_t byte) override { return value.concat(static_cast<char>(byte)) ? 1 : 0; }
    size_t write(const uint8_t* data, size_t size) override { return value.concat(data, size) ? size : 0; }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}
  };
  StringStream output;
  writeToStream(&output);
  return output.value;
}

String HTTPClient::errorToString(int error)
{
  switch (error)
  {
    case HTTPC_ERROR_CONNECTION_REFUSED: return "connection refused";
    case HTTPC_ERROR_SEND_HEADER_FAILED: return "send header failed";
    case HTTPC_ERROR_SEND_PAYLOAD_FAILED: return "send payload failed";
    case HTTPC_ERROR_NOT_CONNECTED: return "not connected";
    case HTTPC_ERROR_CONNECTION_LOST: return "connection lost";
    case HTTPC_ERROR_NO_STREAM: return "no stream";
    case HTTPC_ERROR_NO_HTTP_SERVER: return "no HTTP server";
    case HTTPC_ERROR_ENCODING: return "encoding error";
    case HTTPC_ERROR_STREAM_WRITE: return "stream write error";
    case HTTPC_ERROR_READ_TIMEOUT: return "read timeout";
    default: return "unknown error";
  }
}

void HTTPClient::setCookieJar(CookieJar* cookie_jar) { _cookie_jar = cookie_jar; }
void HTTPClient::resetCookieJar() { _cookie_jar = nullptr; }
void HTTPClient::clearAllCookies() { if (_cookie_jar) _cookie_jar->clear(); }

void HTTPClient::storeCookie(const String& value)
{
  if (!_cookie_jar)
    return;
  const int separator = value.indexOf(';');
  String first = separator < 0 ? value : value.substring(0, separator);
  const int equals = first.indexOf('=');
  if (equals <= 0)
    return;
  Cookie cookie;
  cookie.host = _host;
  cookie.domain = _host;
  cookie.path = "/";
  cookie.date = std::time(nullptr);
  cookie.name = first.substring(0, equals);
  cookie.name.trim();
  cookie.value = first.substring(equals + 1);
  cookie.value.trim();
  if (cookie.name.isEmpty())
    return;
  unsigned int position = separator < 0 ? value.length() : static_cast<unsigned int>(separator + 1);
  while (position < value.length())
  {
    const int next = value.indexOf(';', position);
    String attribute = next < 0 ? value.substring(position) : value.substring(position, next);
    attribute.trim();
    const int split = attribute.indexOf('=');
    String name = split < 0 ? attribute : attribute.substring(0, split);
    String data = split < 0 ? String() : attribute.substring(split + 1);
    name.trim();
    data.trim();
    if (name.equalsIgnoreCase("secure"))
      cookie.secure = true;
    else if (name.equalsIgnoreCase("httponly"))
      cookie.http_only = true;
    else if (name.equalsIgnoreCase("domain") && !data.isEmpty())
    {
      if (data.startsWith("."))
        data.remove(0, 1);
      data.toLowerCase();
      String host = _host;
      host.toLowerCase();
      if (host != data && !host.endsWith(String(".") + data))
        return;
      cookie.domain = data;
      cookie.host_only = false;
    }
    else if (name.equalsIgnoreCase("path") && data.startsWith("/"))
      cookie.path = data;
    else if (name.equalsIgnoreCase("max-age") && !data.isEmpty())
    {
      char* end = nullptr;
      const long duration = std::strtol(data.c_str(), &end, 10);
      if (end != data.c_str() && *end == '\0')
      {
        cookie.max_age.duration = duration;
        cookie.max_age.valid = true;
      }
    }
    else if (name.equalsIgnoreCase("expires") && !data.isEmpty())
    {
      tm parsed{};
      char* end = strptime(data.c_str(), "%a, %d %b %Y %H:%M:%S GMT", &parsed);
      if (end && !*end)
      {
        cookie.expires.date = timegm(&parsed);
        cookie.expires.valid = true;
      }
    }
    if (next < 0)
      break;
    position = static_cast<unsigned int>(next + 1);
  }
  auto& jar = *_cookie_jar;
  auto existing = std::find_if(jar.begin(), jar.end(), [&cookie](const Cookie& entry)
  {
    return entry.name == cookie.name && entry.domain.equalsIgnoreCase(cookie.domain) && entry.path == cookie.path;
  });
  const bool expired = cookie.max_age.valid ? cookie.max_age.duration <= 0
                                           : cookie.expires.valid && cookie.expires.date <= cookie.date;
  if (expired)
  {
    if (existing != jar.end())
      jar.erase(existing);
  }
  else if (existing != jar.end())
    *existing = cookie;
  else
    jar.push_back(cookie);
}

String HTTPClient::cookieHeader()
{
  if (!_cookie_jar)
    return String();
  const time_t now = std::time(nullptr);
  auto& jar = *_cookie_jar;
  jar.erase(std::remove_if(jar.begin(), jar.end(), [now](const Cookie& cookie)
  {
    return cookie.max_age.valid ? cookie.max_age.duration <= 0 || now - cookie.date >= cookie.max_age.duration
                                : cookie.expires.valid && now >= cookie.expires.date;
  }), jar.end());
  String host = _host;
  host.toLowerCase();
  String result;
  for (const auto& cookie : jar)
  {
    String domain = cookie.domain;
    domain.toLowerCase();
    const bool domain_matches = host == domain || (!cookie.host_only && host.endsWith(String(".") + domain));
    const bool path_matches = cookie.path.isEmpty() || (_uri.startsWith(cookie.path) &&
                              (cookie.path.endsWith("/") || _uri.length() == cookie.path.length() ||
                               _uri[cookie.path.length()] == '/' || _uri[cookie.path.length()] == '?'));
    if (!domain_matches || (cookie.secure && !_secure) || !path_matches)
      continue;
    if (!result.isEmpty())
      result += "; ";
    result += cookie.name + "=" + cookie.value;
  }
  return result;
}
