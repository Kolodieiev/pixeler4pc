#pragma once

#include <memory>
#include <ctime>
#include <vector>

#include "NetworkClientSecure.h"

constexpr int HTTPC_ERROR_CONNECTION_REFUSED = -1;
constexpr int HTTPC_ERROR_SEND_HEADER_FAILED = -2;
constexpr int HTTPC_ERROR_SEND_PAYLOAD_FAILED = -3;
constexpr int HTTPC_ERROR_NOT_CONNECTED = -4;
constexpr int HTTPC_ERROR_CONNECTION_LOST = -5;
constexpr int HTTPC_ERROR_NO_STREAM = -6;
constexpr int HTTPC_ERROR_NO_HTTP_SERVER = -7;
constexpr int HTTPC_ERROR_TOO_LESS_RAM = -8;
constexpr int HTTPC_ERROR_ENCODING = -9;
constexpr int HTTPC_ERROR_STREAM_WRITE = -10;
constexpr int HTTPC_ERROR_READ_TIMEOUT = -11;

enum t_http_codes
{
  HTTP_CODE_CONTINUE = 100,
  HTTP_CODE_SWITCHING_PROTOCOLS = 101,
  HTTP_CODE_PROCESSING = 102,
  HTTP_CODE_OK = 200,
  HTTP_CODE_CREATED = 201,
  HTTP_CODE_ACCEPTED = 202,
  HTTP_CODE_NON_AUTHORITATIVE_INFORMATION = 203,
  HTTP_CODE_NO_CONTENT = 204,
  HTTP_CODE_RESET_CONTENT = 205,
  HTTP_CODE_PARTIAL_CONTENT = 206,
  HTTP_CODE_MULTI_STATUS = 207,
  HTTP_CODE_ALREADY_REPORTED = 208,
  HTTP_CODE_IM_USED = 226,
  HTTP_CODE_MULTIPLE_CHOICES = 300,
  HTTP_CODE_MOVED_PERMANENTLY = 301,
  HTTP_CODE_FOUND = 302,
  HTTP_CODE_SEE_OTHER = 303,
  HTTP_CODE_NOT_MODIFIED = 304,
  HTTP_CODE_USE_PROXY = 305,
  HTTP_CODE_TEMPORARY_REDIRECT = 307,
  HTTP_CODE_PERMANENT_REDIRECT = 308,
  HTTP_CODE_BAD_REQUEST = 400,
  HTTP_CODE_UNAUTHORIZED = 401,
  HTTP_CODE_PAYMENT_REQUIRED = 402,
  HTTP_CODE_FORBIDDEN = 403,
  HTTP_CODE_NOT_FOUND = 404,
  HTTP_CODE_METHOD_NOT_ALLOWED = 405,
  HTTP_CODE_NOT_ACCEPTABLE = 406,
  HTTP_CODE_PROXY_AUTHENTICATION_REQUIRED = 407,
  HTTP_CODE_REQUEST_TIMEOUT = 408,
  HTTP_CODE_CONFLICT = 409,
  HTTP_CODE_GONE = 410,
  HTTP_CODE_LENGTH_REQUIRED = 411,
  HTTP_CODE_PRECONDITION_FAILED = 412,
  HTTP_CODE_PAYLOAD_TOO_LARGE = 413,
  HTTP_CODE_URI_TOO_LONG = 414,
  HTTP_CODE_UNSUPPORTED_MEDIA_TYPE = 415,
  HTTP_CODE_RANGE_NOT_SATISFIABLE = 416,
  HTTP_CODE_EXPECTATION_FAILED = 417,
  HTTP_CODE_MISDIRECTED_REQUEST = 421,
  HTTP_CODE_UNPROCESSABLE_ENTITY = 422,
  HTTP_CODE_LOCKED = 423,
  HTTP_CODE_FAILED_DEPENDENCY = 424,
  HTTP_CODE_UPGRADE_REQUIRED = 426,
  HTTP_CODE_PRECONDITION_REQUIRED = 428,
  HTTP_CODE_TOO_MANY_REQUESTS = 429,
  HTTP_CODE_REQUEST_HEADER_FIELDS_TOO_LARGE = 431,
  HTTP_CODE_INTERNAL_SERVER_ERROR = 500,
  HTTP_CODE_NOT_IMPLEMENTED = 501,
  HTTP_CODE_BAD_GATEWAY = 502,
  HTTP_CODE_SERVICE_UNAVAILABLE = 503,
  HTTP_CODE_GATEWAY_TIMEOUT = 504,
  HTTP_CODE_HTTP_VERSION_NOT_SUPPORTED = 505,
  HTTP_CODE_VARIANT_ALSO_NEGOTIATES = 506,
  HTTP_CODE_INSUFFICIENT_STORAGE = 507,
  HTTP_CODE_LOOP_DETECTED = 508,
  HTTP_CODE_NOT_EXTENDED = 510,
  HTTP_CODE_NETWORK_AUTHENTICATION_REQUIRED = 511
};

enum followRedirects_t
{
  HTTPC_DISABLE_FOLLOW_REDIRECTS,
  HTTPC_STRICT_FOLLOW_REDIRECTS,
  HTTPC_FORCE_FOLLOW_REDIRECTS
};

struct Cookie
{
  String host;
  time_t date{0};
  String name;
  String value;
  String domain;
  String path;
  struct { time_t date{0}; bool valid{false}; } expires;
  struct { time_t duration{0}; bool valid{false}; } max_age;
  bool http_only{false};
  bool secure{false};
  bool host_only{true};
};
using CookieJar = std::vector<Cookie>;

class HTTPClient
{
public:
  HTTPClient() = default;
  ~HTTPClient();
  bool begin(NetworkClient& client, String url);
  bool begin(NetworkClient& client, String host, uint16_t port, String uri = "/", bool https = false);
  bool begin(String url);
  bool begin(String url, const char* certificate);
  bool begin(String host, uint16_t port, String uri = "/");
  bool begin(String host, uint16_t port, String uri, const char* certificate);
  bool begin(String host, uint16_t port, String uri, const char* certificate, const char* client_certificate, const char* client_key);
  void end();
  bool connected();
  void setReuse(bool reuse);
  void setUserAgent(const String& user_agent);
  void setAcceptEncoding(const String& encoding);
  void setAuthorization(const char* user, const char* password);
  void setAuthorization(const char* authorization);
  void setAuthorizationType(const char* type);
  void setConnectTimeout(int32_t timeout);
  void setTimeout(uint16_t timeout);
  void useBuiltinCACertBundle();
  void setInsecure();
  void setFollowRedirects(followRedirects_t follow);
  void setRedirectLimit(uint16_t limit);
  uint16_t getRedirectLimit() const;
  bool setURL(const String& url);
  void useHTTP10(bool enabled = true);
  int GET();
  int PATCH(uint8_t* payload, size_t size);
  int PATCH(String payload);
  int POST(uint8_t* payload, size_t size);
  int POST(String payload);
  int PUT(uint8_t* payload, size_t size);
  int PUT(String payload);
  int sendRequest(const char* type, String payload);
  int sendRequest(const char* type, uint8_t* payload = nullptr, size_t size = 0);
  int sendRequest(const char* type, Stream* stream, size_t size = 0);
  void addHeader(const String& name, const String& value, bool first = false, bool replace = true);
  void collectAllHeaders(bool collect_all = true);
  void collectHeaders(const char* keys[], size_t count);
  String header(const char* name);
  String header(size_t index);
  String headerName(size_t index);
  int headers();
  bool hasHeader(const char* name);
  int getSize();
  const String& getLocation();
  NetworkClient& getStream();
  NetworkClient* getStreamPtr();
  NetworkClient* getClient();
  int writeToStream(Stream* stream);
  String getString();
  static String errorToString(int error);
  void setCookieJar(CookieJar* cookie_jar);
  void resetCookieJar();
  void clearAllCookies();

private:
  struct Header
  {
    String name;
    String value;
  };
  bool parseURL(const String& url);
  int sendRequestInternal(const char* type, const uint8_t* payload, size_t size, Stream* stream);
  bool readLine(String& line);
  void resetResponseHeaders();
  int readResponseHeaders();
  int transferBody(Stream* stream);
  void storeCookie(const String& value);
  String cookieHeader();
  std::unique_ptr<NetworkClient> _owned_client;
  NetworkClient _empty_client;
  NetworkClient* _client{nullptr};
  CookieJar* _cookie_jar{nullptr};
  std::vector<Header> _request_headers;
  std::vector<Header> _response_headers;
  std::vector<String> _collected_headers;
  String _host;
  String _uri;
  String _location;
  String _user_agent{"ESP32HTTPClient"};
  String _accept_encoding{"identity;q=1,chunked;q=0.1,*;q=0"};
  String _authorization;
  String _authorization_type{"Basic"};
  String _ca_certificate;
  String _client_certificate;
  String _client_key;
  String _connected_host;
  int32_t _connect_timeout{5000};
  int _size{-1};
  uint16_t _port{0};
  uint16_t _timeout{5000};
  uint16_t _redirect_limit{10};
  uint16_t _redirect_depth{0};
  uint16_t _connected_port{0};
  followRedirects_t _follow_redirects{HTTPC_DISABLE_FOLLOW_REDIRECTS};
  bool _secure{false};
  bool _insecure{false};
  bool _system_ca{true};
  bool _collect_all{false};
  bool _chunked{false};
  bool _http10{false};
  bool _reuse{true};
  bool _response_consumed{false};
  bool _response_reuse_allowed{false};
  bool _connected_secure{false};
};
