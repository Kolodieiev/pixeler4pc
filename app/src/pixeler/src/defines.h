#pragma once

#include <byteswap.h>

#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <thread>

#include "WString.h"
#include "WCharacter.h"
#include "freertos_pc_shim.h"
#include "shim/Esp.h"

inline UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task)
{
  (void)task;
  return 0;
}

#define __unused __attribute__((__unused__))

//--------------------------------------------------------------------------
using esp_err_t = int;
#define ESP_OK 0
#define ESP_FAIL -1

//--------------------------------------------------------------------------

#define PI 3.1415926535897932384626433832795

//--------------------------------------------------------------------------

#define MALLOC_CAP_8BIT 0
#define MALLOC_CAP_INTERNAL 0
#define MALLOC_CAP_SPIRAM 0

enum
{
  MALLOC_CAP_DEFAULT = 0,
  MALLOC_CAP_DMA = 0
};

#define esp_ptr_external_ram(p) false

inline size_t heap_caps_get_free_size(int)
{
  return 10485760;
}

inline bool psramInit()
{
  return true;
}

inline bool psramFound()
{
  return true;
}

inline void* ps_malloc(size_t _Size)
{
  return malloc(_Size);
}

inline void* ps_calloc(size_t count, size_t size)
{
  return calloc(count, size);
}

inline void* ps_realloc(void* _Memory, size_t _NewSize)
{
  return realloc(_Memory, _NewSize);
}

inline void* heap_caps_malloc(size_t size, uint32_t caps)
{
  (void)caps;
  return malloc(size);
}

inline void* heap_caps_realloc(void* ptr, size_t size, uint32_t caps)
{
  (void)caps;
  return realloc(ptr, size);
}

inline void* heap_caps_malloc_prefer(size_t size, size_t num, ...)
{
  return num ? malloc(size) : nullptr;
}

//--------------------------------------------------------------------------

typedef struct esp_timer* esp_timer_handle_t;
typedef void (*esp_timer_cb_t)(void* arg);

typedef enum
{
  ESP_TIMER_TASK = 0,
} esp_timer_dispatch_t;

typedef struct
{
  esp_timer_cb_t callback;
  void* arg;
  esp_timer_dispatch_t dispatch_method;
  const char* name;
  bool skip_unhandled_events;
} esp_timer_create_args_t;

inline esp_err_t esp_timer_create(const esp_timer_create_args_t* create_args, esp_timer_handle_t* out_handle)
{
  (void)create_args;
  if (out_handle)
    *out_handle = nullptr;
  return ESP_OK;
}

inline esp_err_t esp_timer_start_once(esp_timer_handle_t timer, uint64_t timeout_us)
{
  (void)timer;
  (void)timeout_us;
  return ESP_OK;
}

inline esp_err_t esp_timer_stop(esp_timer_handle_t timer)
{
  (void)timer;
  return ESP_OK;
}

inline esp_err_t esp_timer_delete(esp_timer_handle_t timer)
{
  (void)timer;
  return ESP_OK;
}

//--------------------------------------------------------------------------

#define esp_restart() exit(1)

//--------------------------------------------------------------------------

#define delay(ms) std::this_thread::sleep_for(std::chrono::milliseconds(ms))

#define millis() static_cast<unsigned long>(std::chrono::duration_cast<std::chrono::milliseconds>(   \
                                                std::chrono::steady_clock::now().time_since_epoch()) \
                                                .count())

inline bool setCpuFrequencyMhz(int ignored)
{
  return true;
}
