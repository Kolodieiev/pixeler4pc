// freertos_pc_shim.h — PC-реалізація підмножини FreeRTOS API, яку використовує IContext
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

#define log_e(fmt, ...) printf("E: " fmt "\n", ##__VA_ARGS__)
#define log_i(fmt, ...) printf("I: " fmt "\n", ##__VA_ARGS__)
#define debug(fmt, ...) printf("I: " fmt, ##__VA_ARGS__)

using TaskFunction_t = void (*)(void*);
using BaseType_t = int;
using UBaseType_t = unsigned int;
using TickType_t = uint32_t;

constexpr int pdTRUE = 1;
constexpr int pdFALSE = 0;

constexpr BaseType_t pdPASS = 1;
constexpr BaseType_t pdFAIL = 0;

// ---- критичні секції (portMUX) ----
using portMUX_TYPE = std::recursive_mutex;
#define portMUX_INITIALIZER_UNLOCKED \
  {                                  \
  }

inline void portENTER_CRITICAL(portMUX_TYPE* mux)
{
  if (mux)
    mux->lock();
}

inline void portEXIT_CRITICAL(portMUX_TYPE* mux)
{
  if (mux)
    mux->unlock();
}

// Кидається з vTaskDelete(nullptr) для штатного завершення поточного таска.
// Перехоплюється у обгортці, створеній xTaskCreatePinnedToCore.
struct TaskDeletedException
{
};

struct TaskSuspendedException
{
};

class TaskControl
{
public:
  void waitForDeletion()
  {
    std::unique_lock<std::mutex> lock(_mutex);
    _cv.wait(lock, [this] { return _delete_requested; });
  }

  void requestDeletionAndWait()
  {
    std::unique_lock<std::mutex> lock(_mutex);
    _delete_requested = true;
    _cv.notify_all();
    _cv.wait(lock, [this] { return _finished; });
  }

  void finish()
  {
    {
      std::lock_guard<std::mutex> lock(_mutex);
      _finished = true;
    }
    _cv.notify_all();
  }

  /**
   * @brief Збільшує лічильник сповіщень задачі.
   */
  void notify()
  {
    {
      std::lock_guard<std::mutex> lock(_mutex);
      ++_notifications;
    }
    _cv.notify_all();
  }

  /**
   * @brief Очікує сповіщення та змінює його лічильник.
   *
   * @param clear_on_exit Очищати лічильник замість зменшення на одиницю.
   * @param ticks_to_wait Максимальний час очікування в тіках.
   * @return Значення лічильника до зміни або нуль після тайм-ауту.
   */
  uint32_t takeNotification(BaseType_t clear_on_exit, TickType_t ticks_to_wait)
  {
    std::unique_lock<std::mutex> lock(_mutex);
    if (ticks_to_wait == UINT32_MAX)
      _cv.wait(lock, [this] { return _notifications != 0; });
    else if (ticks_to_wait == 0)
    {
      if (_notifications == 0)
        return 0;
    }
    else if (!_cv.wait_for(lock, std::chrono::milliseconds(ticks_to_wait), [this] { return _notifications != 0; }))
      return 0;

    const uint32_t result = _notifications;
    if (clear_on_exit)
      _notifications = 0;
    else
      --_notifications;
    return result;
  }

private:
  std::mutex _mutex;
  std::condition_variable _cv;
  uint32_t _notifications{0};
  bool _delete_requested{false};
  bool _finished{false};
};

class TaskHandleImpl
{
public:
  TaskHandleImpl() = default;
  TaskHandleImpl(std::nullptr_t) {}
  TaskHandleImpl(std::thread::id id) : _id(id), _valid(true) {}
  TaskHandleImpl(std::thread::id id, std::shared_ptr<TaskControl> control)
      : _control(std::move(control)), _id(id), _valid(true) {}
  explicit operator bool() const { return _valid; }
  const std::shared_ptr<TaskControl>& control() const { return _control; }

  bool operator==(const TaskHandleImpl& other) const
  {
    return _valid == other._valid && (!_valid || _id == other._id);
  }
  bool operator!=(const TaskHandleImpl& other) const
  {
    return !(*this == other);
  }

private:
  std::shared_ptr<TaskControl> _control;
  std::thread::id _id{};
  bool _valid{false};
};

using TaskHandle_t = TaskHandleImpl;

inline std::shared_ptr<TaskControl>& currentTaskControl()
{
  thread_local std::shared_ptr<TaskControl> control;
  return control;
}

inline BaseType_t xTaskCreatePinnedToCore(
    TaskFunction_t pvTaskCode,
    const char* pcName,
    uint32_t usStackDepth,
    void* pvParameters,
    uint32_t uxPriority,
    TaskHandle_t* pxCreatedTask,
    int xCoreID)
{
  try
  {
    std::promise<void> ready;
    std::future<void> ready_future = ready.get_future();
    auto control = std::make_shared<TaskControl>();
    std::thread t([pvTaskCode, pvParameters, control, ready_future = std::move(ready_future)]() mutable
                  {
      ready_future.wait();
      currentTaskControl() = control;
      try
      {
        pvTaskCode(pvParameters);
      }
      catch (const TaskDeletedException&)
      {
        // vTaskDelete(nullptr) — штатне самовидалення, не помилка.
      }
      catch (const TaskSuspendedException&)
      {
        control->waitForDeletion();
      }
      control->finish();
      currentTaskControl().reset(); });
    if (pxCreatedTask)
      *pxCreatedTask = TaskHandle_t(t.get_id(), control);
    ready.set_value();
    t.detach();
    return pdPASS;
  }
  catch (...)
  {
    return pdFAIL;
  }
}

// ---- м'ютекси та бінарні семафори ----
constexpr TickType_t portMAX_DELAY = UINT32_MAX;

class SemaphoreImpl
{
public:
  explicit SemaphoreImpl(bool initially_available, bool recursive = false)
      : _available(initially_available), _recursive(recursive) {}

  BaseType_t take(unsigned long timeout_ms)
  {
    std::unique_lock<std::mutex> lock(_mutex);

    if (timeout_ms == portMAX_DELAY)
    {
      _cv.wait(lock, [this]
               { return _available; });
    }
    else if (timeout_ms == 0)
    {
      if (!_available)
        return pdFALSE;
    }
    else
    {
      if (!_cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this]
                        { return _available; }))
        return pdFALSE;
    }

    _available = false;
    return pdTRUE;
  }

  BaseType_t give()
  {
    {
      std::lock_guard<std::mutex> lock(_mutex);
      _available = true;
    }
    _cv.notify_one();
    return pdTRUE;
  }

  BaseType_t takeRecursive(unsigned long timeout_ms)
  {
    std::unique_lock<std::mutex> lock(_mutex);
    if (!_recursive)
      return pdFALSE;

    const std::thread::id current = std::this_thread::get_id();
    if (_owner == current)
    {
      ++_recursion_count;
      return pdTRUE;
    }

    if (timeout_ms == portMAX_DELAY)
      _cv.wait(lock, [this] { return _available; });
    else if (timeout_ms == 0)
    {
      if (!_available)
        return pdFALSE;
    }
    else if (!_cv.wait_for(lock, std::chrono::milliseconds(timeout_ms), [this] { return _available; }))
      return pdFALSE;

    _available = false;
    _owner = current;
    _recursion_count = 1;
    return pdTRUE;
  }

  BaseType_t giveRecursive()
  {
    std::unique_lock<std::mutex> lock(_mutex);
    if (!_recursive || _recursion_count == 0 || _owner != std::this_thread::get_id())
      return pdFALSE;

    if (--_recursion_count == 0)
    {
      _owner = std::thread::id{};
      _available = true;
      lock.unlock();
      _cv.notify_one();
    }
    return pdTRUE;
  }

 private:
  std::mutex _mutex;
  std::condition_variable _cv;
  std::thread::id _owner{};
  unsigned int _recursion_count{0};
  bool _available;
  bool _recursive;
};

using SemaphoreHandle_t = SemaphoreImpl*;

inline SemaphoreHandle_t xSemaphoreCreateMutex()
{
  return new SemaphoreImpl(true);
}

inline SemaphoreHandle_t xSemaphoreCreateRecursiveMutex()
{
  return new SemaphoreImpl(true, true);
}

inline SemaphoreHandle_t xSemaphoreCreateBinary()
{
  return new SemaphoreImpl(false);
}

inline void vSemaphoreDelete(SemaphoreHandle_t handle)
{
  delete handle;
}

inline BaseType_t xSemaphoreTake(SemaphoreHandle_t handle, unsigned long timeout_ms)
{
  return handle ? handle->take(timeout_ms) : pdFALSE;
}

inline BaseType_t xSemaphoreGive(SemaphoreHandle_t handle)
{
  return handle ? handle->give() : pdFALSE;
}

inline BaseType_t xSemaphoreTakeRecursive(SemaphoreHandle_t handle, unsigned long timeout_ms)
{
  return handle ? handle->takeRecursive(timeout_ms) : pdFALSE;
}

inline BaseType_t xSemaphoreGiveRecursive(SemaphoreHandle_t handle)
{
  return handle ? handle->giveRecursive() : pdFALSE;
}

inline TickType_t pdMS_TO_TICKS(unsigned long ms)
{
  return static_cast<TickType_t>(ms);
}

inline TaskHandle_t xTaskGetCurrentTaskHandle()
{
  return TaskHandle_t(std::this_thread::get_id(), currentTaskControl());
}

inline BaseType_t xTaskNotifyGive(TaskHandle_t task)
{
  if (!task.control())
    return pdFAIL;

  task.control()->notify();
  return pdPASS;
}

inline uint32_t ulTaskNotifyTake(BaseType_t clear_on_exit, TickType_t ticks_to_wait)
{
  const auto& control = currentTaskControl();
  return control ? control->takeNotification(clear_on_exit, ticks_to_wait) : 0;
}

inline void vTaskDelete(TaskHandle_t task_to_delete)
{
  if (task_to_delete != nullptr && task_to_delete != xTaskGetCurrentTaskHandle())
  {
    if (task_to_delete.control())
      task_to_delete.control()->requestDeletionAndWait();
    else
      log_e("Не вдалося видалити задачу без дескриптора керування");
    return;
  }

  throw TaskDeletedException();
}

inline void vTaskSuspend(TaskHandle_t task_to_suspend)
{
  if (task_to_suspend != nullptr && task_to_suspend != xTaskGetCurrentTaskHandle())
  {
    log_e("Призупинення іншої задачі не підтримується");
    return;
  }

  // У shim підтримується завершальний suspend із подальшим vTaskDelete.
  throw TaskSuspendedException();
}

// ---- черга ----
class QueueImpl
{
public:
  QueueImpl(size_t depth, size_t item_size)
      : _depth(depth), _item_size(item_size) {}

  bool send(const void* item, TickType_t ticks_to_wait)
  {
    std::unique_lock<std::mutex> lock(_mutex);

    bool ok;
    if (ticks_to_wait == portMAX_DELAY)
    {
      _not_full.wait(lock, [this]
                     { return _queue.size() < _depth; });
      ok = true;
    }
    else
    {
      ok = _not_full.wait_for(lock, std::chrono::milliseconds(ticks_to_wait),
                              [this]
                              { return _queue.size() < _depth; });
    }

    if (!ok)
      return false;

    std::vector<uint8_t> buf(_item_size);
    std::memcpy(buf.data(), item, _item_size);
    _queue.push(std::move(buf));

    lock.unlock();
    _not_empty.notify_all();
    return true;
  }

  bool receive(void* out_item, TickType_t ticks_to_wait, bool peek = false)
  {
    std::unique_lock<std::mutex> lock(_mutex);

    if (ticks_to_wait == 0)
    {
      if (_queue.empty())
        return false;
    }
    else if (ticks_to_wait == portMAX_DELAY)
    {
      _not_empty.wait(lock, [this]
                      { return !_queue.empty(); });
    }
    else
    {
      bool ok = _not_empty.wait_for(lock, std::chrono::milliseconds(ticks_to_wait),
                                    [this]
                                    { return !_queue.empty(); });
      if (!ok)
        return false;
    }

    std::memcpy(out_item, _queue.front().data(), _item_size);
    if (peek)
      return true;

    _queue.pop();
    lock.unlock();
    _not_full.notify_one();
    return true;
  }

  /**
   * @brief Записує або замінює елемент черги довжиною один.
   *
   * @param item Дані елемента.
   * @return true Якщо елемент записано; false якщо довжина черги не дорівнює одному.
   */
  bool overwrite(const void* item)
  {
    std::unique_lock<std::mutex> lock(_mutex);
    if (_depth != 1)
      return false;

    if (_queue.empty())
      _queue.push(std::vector<uint8_t>(_item_size));
    std::memcpy(_queue.front().data(), item, _item_size);
    lock.unlock();
    _not_empty.notify_all();
    return true;
  }

  UBaseType_t spacesAvailable()
  {
    std::lock_guard<std::mutex> lock(_mutex);
    return static_cast<UBaseType_t>(_depth - _queue.size());
  }

private:
  std::mutex _mutex;
  std::condition_variable _not_empty;
  std::condition_variable _not_full;
  std::queue<std::vector<uint8_t>> _queue;
  size_t _depth;
  size_t _item_size;
};

using QueueHandle_t = QueueImpl*;

inline QueueHandle_t xQueueCreate(size_t depth, size_t item_size)
{
  return new QueueImpl(depth, item_size);
}

inline int xQueueSend(QueueHandle_t q, const void* item, TickType_t ticks_to_wait)
{
  return q->send(item, ticks_to_wait) ? pdTRUE : pdFALSE;
}

inline int xQueueReceive(QueueHandle_t q, void* out_item, TickType_t ticks_to_wait)
{
  return q->receive(out_item, ticks_to_wait) ? pdTRUE : pdFALSE;
}

inline BaseType_t xQueuePeek(QueueHandle_t q, void* out_item, TickType_t ticks_to_wait)
{
  return q->receive(out_item, ticks_to_wait, true) ? pdTRUE : pdFALSE;
}

inline BaseType_t xQueueOverwrite(QueueHandle_t q, const void* item)
{
  return q->overwrite(item) ? pdPASS : pdFAIL;
}

inline UBaseType_t uxQueueSpacesAvailable(QueueHandle_t q)
{
  return q->spacesAvailable();
}

inline void vQueueDelete(QueueHandle_t q)
{
  delete q;
}
