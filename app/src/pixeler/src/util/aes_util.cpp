#include "aes_util.h"

#include <openssl/evp.h>
#include <openssl/rand.h>

#include <climits>
#include <memory>

static constexpr int AES_KEY_SIZE = 32;
static constexpr int AES_IV_SIZE = 12;
static constexpr int AES_TAG_SIZE = 16;

namespace pixeler
{
  using CipherContext = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;

  bool aes256Encrypt(const uint8_t* aes_key, const uint8_t* plain_data, size_t plain_data_len, uint8_t* out_cipher_data)
  {
    if (plain_data_len > INT_MAX || RAND_bytes(out_cipher_data, AES_IV_SIZE) != 1)
      return false;

    CipherContext ctx(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    uint8_t* tag = out_cipher_data + AES_IV_SIZE;
    uint8_t* data = tag + AES_TAG_SIZE;
    int written = 0;
    int tail = 0;
    return ctx && EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, aes_key, out_cipher_data) == 1 &&
           EVP_EncryptUpdate(ctx.get(), data, &written, plain_data, plain_data_len) == 1 &&
           EVP_EncryptFinal_ex(ctx.get(), data + written, &tail) == 1 &&
           EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, AES_TAG_SIZE, tag) == 1;
  }

  bool aes256Decrypt(const uint8_t* aes_key, const uint8_t* cipher_data, size_t plain_data_len, uint8_t* out_plain_data)
  {
    if (plain_data_len > INT_MAX)
      return false;

    CipherContext ctx(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    uint8_t tag[AES_TAG_SIZE];
    memcpy(tag, cipher_data + AES_IV_SIZE, sizeof(tag));
    const uint8_t* data = cipher_data + AES_IV_SIZE + AES_TAG_SIZE;
    int written = 0;
    int tail = 0;
    if (ctx && EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, aes_key, cipher_data) == 1 &&
        EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, AES_TAG_SIZE, tag) == 1 &&
        EVP_DecryptUpdate(ctx.get(), out_plain_data, &written, data, plain_data_len) == 1 &&
        EVP_DecryptFinal_ex(ctx.get(), out_plain_data + written, &tail) == 1)
      return true;

    OPENSSL_cleanse(out_plain_data, plain_data_len);
    return false;
  }

  void generateAes256Key(uint8_t* out_aes_key_buff)
  {
    if (RAND_bytes(out_aes_key_buff, AES_KEY_SIZE) != 1)
      std::abort();
  }
}  // namespace pixeler
