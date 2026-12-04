#include "NetworkClientSecure.h"
#include "defines.h"

#include <algorithm>
#include <chrono>
#include <cerrno>
#include <climits>
#include <cstring>
#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <pthread.h>
#include <poll.h>
#include <signal.h>

class SigpipeGuard
{
public:
  SigpipeGuard()
  {
    sigemptyset(&_signal);
    sigaddset(&_signal, SIGPIPE);
    _blocked = pthread_sigmask(SIG_BLOCK, &_signal, &_previous) == 0;
    sigset_t pending;
    _previously_pending = _blocked && sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE) == 1;
  }
  ~SigpipeGuard()
  {
    if (!_blocked)
      return;
    if (!_previously_pending && sigismember(&_previous, SIGPIPE) != 1)
    {
      timespec timeout{};
      sigtimedwait(&_signal, nullptr, &timeout);
    }
    pthread_sigmask(SIG_SETMASK, &_previous, nullptr);
  }

private:
  sigset_t _signal{};
  sigset_t _previous{};
  bool _blocked{false};
  bool _previously_pending{false};
};

struct NetworkClientSecure::TLSState
{
  SSL_CTX* context{nullptr};
  SSL* connection{nullptr};
  String certificate;
  String client_certificate;
  String private_key;
  uint32_t handshake_timeout{120000};
  bool insecure{false};
  bool system_ca{false};
  bool open{false};
};

NetworkClientSecure::NetworkClientSecure() : _tls(std::make_unique<TLSState>()) {}
NetworkClientSecure::~NetworkClientSecure() { stop(); }
int NetworkClientSecure::connect(IPAddress ip, uint16_t port) { return connect(ip.toString(true).c_str(), port); }
int NetworkClientSecure::connect(IPAddress ip, uint16_t port, int32_t timeout_ms)
{
  return connect(ip.toString(true).c_str(), port, timeout_ms);
}
int NetworkClientSecure::connect(const char* host, uint16_t port) { return connect(host, port, 5000); }

int NetworkClientSecure::connect(const char* host, uint16_t port, int32_t timeout_ms)
{
  log_i("TLS: спроба підключення до %s:%u", host ? host : "(null)", static_cast<unsigned int>(port));
  stop();
  {
    std::lock_guard<std::recursive_mutex> lock(socketMutex());
    if (!_tls->insecure && !_tls->system_ca && _tls->certificate.isEmpty())
    {
      log_e("TLS: для %s не задано довірений CA-сертифікат, системний набір CA або setInsecure()", host ? host : "(null)");
      return 0;
    }
  }
  if (!NetworkClient::connect(host, port, timeout_ms))
    return 0;
  std::unique_lock<std::recursive_mutex> init_lock(socketMutex());
  if (socketFd() < 0)
  {
    log_e("TLS: TCP-з'єднання з %s було закрито до початку handshake", host);
    return 0;
  }
  _tls->context = SSL_CTX_new(TLS_client_method());
  if (!_tls->context)
  {
    log_e("TLS: не вдалося створити контекст OpenSSL для %s", host);
    stop();
    return 0;
  }
  if (_tls->insecure)
    SSL_CTX_set_verify(_tls->context, SSL_VERIFY_NONE, nullptr);
  else
  {
    SSL_CTX_set_verify(_tls->context, SSL_VERIFY_PEER, nullptr);
    if (_tls->system_ca && SSL_CTX_set_default_verify_paths(_tls->context) != 1)
    {
      log_e("TLS: не вдалося завантажити системні CA-сертифікати для %s", host);
      stop();
      return 0;
    }
    if (!_tls->certificate.isEmpty())
    {
      BIO* input = BIO_new_mem_buf(_tls->certificate.c_str(), static_cast<int>(_tls->certificate.length()));
      bool loaded = false;
      if (input)
      {
        X509* certificate;
        while ((certificate = PEM_read_bio_X509(input, nullptr, nullptr, nullptr)) != nullptr)
        {
          if (X509_STORE_add_cert(SSL_CTX_get_cert_store(_tls->context), certificate) == 1)
            loaded = true;
          X509_free(certificate);
        }
        BIO_free(input);
        ERR_clear_error();
      }
      if (!loaded)
      {
        log_e("TLS: не вдалося завантажити заданий CA-сертифікат для %s", host);
        stop();
        return 0;
      }
    }
  }
  if (!_tls->client_certificate.isEmpty() || !_tls->private_key.isEmpty())
  {
    BIO* cert_input = BIO_new_mem_buf(_tls->client_certificate.c_str(), static_cast<int>(_tls->client_certificate.length()));
    BIO* key_input = BIO_new_mem_buf(_tls->private_key.c_str(), static_cast<int>(_tls->private_key.length()));
    X509* certificate = cert_input ? PEM_read_bio_X509(cert_input, nullptr, nullptr, nullptr) : nullptr;
    EVP_PKEY* key = key_input ? PEM_read_bio_PrivateKey(key_input, nullptr, nullptr, nullptr) : nullptr;
    const bool valid = certificate && key && SSL_CTX_use_certificate(_tls->context, certificate) == 1 &&
                       SSL_CTX_use_PrivateKey(_tls->context, key) == 1 && SSL_CTX_check_private_key(_tls->context) == 1;
    X509_free(certificate);
    EVP_PKEY_free(key);
    BIO_free(cert_input);
    BIO_free(key_input);
    if (!valid)
    {
      log_e("TLS: некоректний клієнтський сертифікат або ключ для %s", host);
      stop();
      return 0;
    }
  }
  _tls->connection = SSL_new(_tls->context);
  if (!_tls->connection || SSL_set_fd(_tls->connection, socketFd()) != 1 ||
      SSL_set_tlsext_host_name(_tls->connection, host) != 1)
  {
    log_e("TLS: не вдалося налаштувати з'єднання OpenSSL для %s", host);
    stop();
    return 0;
  }
  if (!_tls->insecure)
  {
    in_addr ip{};
    in6_addr ip6{};
    X509_VERIFY_PARAM* params = SSL_get0_param(_tls->connection);
    String identity(host);
    const int scope = identity.indexOf('%');
    if (scope >= 0)
      identity.remove(scope);
    const int success = inet_pton(AF_INET, identity.c_str(), &ip) == 1 || inet_pton(AF_INET6, identity.c_str(), &ip6) == 1
                            ? X509_VERIFY_PARAM_set1_ip_asc(params, identity.c_str())
                            : X509_VERIFY_PARAM_set1_host(params, host, 0);
    if (success != 1)
    {
      log_e("TLS: не вдалося налаштувати перевірку імені сервера %s", host);
      stop();
      return 0;
    }
  }
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(_tls->handshake_timeout);
  init_lock.unlock();
  int handshake_error = 0;
  int system_error = 0;
  unsigned long openssl_error = 0;
  long verify_result = X509_V_OK;
  bool timed_out = false;
  for (;;)
  {
    int error;
    int fd;
    {
      std::lock_guard<std::recursive_mutex> lock(socketMutex());
      fd = socketFd();
      if (fd < 0 || !_tls->connection)
        break;
      SigpipeGuard guard;
      ERR_clear_error();
      errno = 0;
      const int result = SSL_connect(_tls->connection);
      system_error = errno;
      if (result == 1)
      {
        _tls->open = true;
        return 1;
      }
      error = SSL_get_error(_tls->connection, result);
      if (error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE)
      {
        handshake_error = error;
        verify_result = SSL_get_verify_result(_tls->connection);
        openssl_error = ERR_peek_last_error();
      }
    }
    if (error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE)
      break;
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
    if (remaining <= 0)
    {
      timed_out = true;
      break;
    }
    pollfd descriptor{fd, static_cast<short>(error == SSL_ERROR_WANT_READ ? POLLIN : POLLOUT), 0};
    const int polled = poll(&descriptor, 1, static_cast<int>(std::min<int64_t>(remaining, 50)));
    if (polled < 0 && errno != EINTR)
    {
      system_error = errno;
      handshake_error = SSL_ERROR_SYSCALL;
      break;
    }
  }
  if (verify_result != X509_V_OK)
    log_e("TLS: перевірка сертифіката %s не вдалася: %s", host, X509_verify_cert_error_string(verify_result));
  else if (openssl_error)
  {
    char message[256];
    ERR_error_string_n(openssl_error, message, sizeof(message));
    log_e("TLS: помилка OpenSSL для %s: %s", host, message);
  }
  else if (handshake_error == SSL_ERROR_SYSCALL && system_error)
    log_e("TLS: системна помилка для %s: %s (%d)", host, std::strerror(system_error), system_error);
  else if (timed_out)
    log_e("TLS: перевищено час очікування з'єднання з %s", host);
  else if (handshake_error)
    log_e("TLS: не вдалося встановити з'єднання з %s (SSL error %d)", host, handshake_error);
  else
    log_e("TLS: з'єднання з %s було перервано", host);
  stop();
  return 0;
}

size_t NetworkClientSecure::write(uint8_t data) { return write(&data, 1); }
size_t NetworkClientSecure::write(const uint8_t* data, size_t size)
{
  size_t written = 0;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(getTimeout());
  while (written < size)
  {
    int error;
    int fd;
    {
      std::lock_guard<std::recursive_mutex> lock(socketMutex());
      fd = socketFd();
      if (!_tls->open || fd < 0)
        break;
      const int amount = static_cast<int>(std::min<size_t>(size - written, INT_MAX));
      SigpipeGuard guard;
      const int result = SSL_write(_tls->connection, data + written, amount);
      if (result > 0)
      {
        written += static_cast<size_t>(result);
        continue;
      }
      error = SSL_get_error(_tls->connection, result);
      if (error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE)
        _tls->open = false;
    }
    if (error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE)
      break;
    const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
    if (remaining <= 0)
      break;
    pollfd descriptor{fd, static_cast<short>(error == SSL_ERROR_WANT_READ ? POLLIN : POLLOUT), 0};
    const int polled = poll(&descriptor, 1, static_cast<int>(std::min<int64_t>(remaining, 50)));
    if (polled < 0 && errno != EINTR)
      break;
  }
  return written;
}
int NetworkClientSecure::available()
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  if (!_tls->open || socketFd() < 0)
    return 0;
  const int pending = SSL_pending(_tls->connection);
  if (pending > 0)
    return pending;
  uint8_t byte;
  SigpipeGuard guard;
  const int result = SSL_peek(_tls->connection, &byte, 1);
  if (result > 0)
    return SSL_pending(_tls->connection);
  const int error = SSL_get_error(_tls->connection, result);
  if (error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE)
    _tls->open = false;
  return 0;
}
int NetworkClientSecure::read()
{
  uint8_t byte;
  return read(&byte, 1) == 1 ? byte : -1;
}
int NetworkClientSecure::read(uint8_t* buffer, size_t size)
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  if (!_tls->open || socketFd() < 0 || !size)
    return -1;
  SigpipeGuard guard;
  const int result = SSL_read(_tls->connection, buffer, static_cast<int>(std::min<size_t>(size, INT_MAX)));
  if (result > 0)
    return result;
  const int error = SSL_get_error(_tls->connection, result);
  if (error != SSL_ERROR_WANT_READ && error != SSL_ERROR_WANT_WRITE)
    _tls->open = false;
  return -1;
}
int NetworkClientSecure::peek()
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  if (!_tls->open || socketFd() < 0)
    return -1;
  uint8_t byte;
  SigpipeGuard guard;
  return SSL_peek(_tls->connection, &byte, 1) == 1 ? byte : -1;
}
void NetworkClientSecure::stop()
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  if (_tls)
  {
    _tls->open = false;
    if (_tls->connection)
      SSL_free(_tls->connection);
    if (_tls->context)
      SSL_CTX_free(_tls->context);
    _tls->connection = nullptr;
    _tls->context = nullptr;
  }
  NetworkClient::stop();
}
uint8_t NetworkClientSecure::connected()
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  return _tls->open && socketFd() >= 0 ? 1 : 0;
}
void NetworkClientSecure::setInsecure()
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  _tls->insecure = true;
}
void NetworkClientSecure::setCACert(const char* certificate)
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  _tls->certificate = certificate ? certificate : "";
  _tls->system_ca = false;
  _tls->insecure = false;
}
void NetworkClientSecure::setCertificate(const char* certificate)
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  _tls->client_certificate = certificate ? certificate : "";
}
void NetworkClientSecure::setPrivateKey(const char* key)
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  _tls->private_key = key ? key : "";
}
void NetworkClientSecure::useBuiltinCACertBundle()
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  _tls->system_ca = true;
  _tls->certificate = "";
  _tls->insecure = false;
}
void NetworkClientSecure::setHandshakeTimeout(unsigned long seconds)
{
  std::lock_guard<std::recursive_mutex> lock(socketMutex());
  _tls->handshake_timeout = static_cast<uint32_t>(std::min<unsigned long>(seconds, UINT32_MAX / 1000) * 1000);
}
