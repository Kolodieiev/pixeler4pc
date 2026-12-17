#pragma once

#include "defines.h"

namespace pixeler
{
  /**
   * @brief Шифрує дані за допомогою AES-256-GCM.
   *
   * @param aes_key Ключ із 32 байтів.
   * @param plain_data Вхідні дані.
   * @param plain_data_len Кількість байтів даних.
   * @param[out] out_cipher_data Буфер для IV (12 байтів), тегу (16 байтів) і шифротексту.
   * @return true у разі успіху, false у разі помилки.
   */
  bool aes256Encrypt(const uint8_t* aes_key, const uint8_t* plain_data, size_t plain_data_len, uint8_t* out_cipher_data);

  /**
   * @brief Перевіряє тег і розшифровує дані AES-256-GCM.
   *
   * @param aes_key Ключ із 32 байтів.
   * @param cipher_data IV, тег і шифротекст.
   * @param plain_data_len Кількість байтів без IV і тегу.
   * @param[out] out_plain_data Буфер для розшифрованих даних.
   * @return true у разі успіху, false у разі помилки або невідповідності тегу.
   */
  bool aes256Decrypt(const uint8_t* aes_key, const uint8_t* cipher_data, size_t plain_data_len, uint8_t* out_plain_data);

  /**
   * @brief Генерує випадковий ключ AES-256.
   *
   * @param[out] out_aes_key_buff Буфер для 32 байтів ключа.
   */
  void generateAes256Key(uint8_t* out_aes_key_buff);
}  // namespace pixeler
