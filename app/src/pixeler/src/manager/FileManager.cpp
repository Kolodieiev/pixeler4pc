#include "FileManager.h"

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>
#include <filesystem>

#include "util/MutexGuard.h"
#include "util/string_util.h"

namespace pixeler
{
  static constexpr uint32_t TASK_STACK_BYTES = 15 * 1024;
  static constexpr UBaseType_t TASK_PRIORITY = 10;
  static constexpr BaseType_t TASK_CORE = 0;
  static constexpr char REMOVE_TASK_NAME[] = "rmTask";
  static constexpr char WIPE_TASK_NAME[] = "wipeTask";
  static constexpr char COPY_TASK_NAME[] = "copyFileTask";
  static constexpr unsigned long YIELD_INTERVAL_MS = 200;
  static constexpr unsigned long YIELD_DELAY_MS = 1;
  static constexpr unsigned long EMPTY_COPY_DELAY_MS = 50;
  static constexpr uint8_t COPY_COMPLETE = 100;
  static constexpr uint32_t MAX_FILENAME_SUFFIX = UINT16_MAX;
  static constexpr size_t WRITE_BLOCK_SIZE = 16 * 1024;
  static constexpr size_t RAM_COPY_BUFFER_SIZE = 16 * 1024;
  static constexpr size_t PSRAM_COPY_BUFFER_SIZE = 160 * 1024;
  static constexpr size_t INITIAL_INDEX_CAPACITY = 40;
  static constexpr mode_t FILE_PERMISSIONS = 0666;
  static constexpr mode_t DIR_PERMISSIONS = 0777;
  static constexpr char PATH_SEPARATOR = '/';
  static constexpr char CURRENT_DIR[] = ".";
  static constexpr char PARENT_DIR[] = "..";
  static constexpr char DOT = '.';
  static constexpr char SUFFIX_OPEN = '(';
  static constexpr char SUFFIX_CLOSE = ')';

  static constexpr char BAD_ARGUMENTS[] = "Bad arguments";
  static constexpr char NULL_PATH[] = "(null)";
  static constexpr char FILE_LABEL[] = "File";
  static constexpr char DIR_LABEL[] = "Dir";
  static constexpr char NOT_FOUND[] = "not found";
  static constexpr char NOT_EXIST[] = "not exist";
  static constexpr char CREATE_DIR_ERROR[] = "Помилка створення директорії";
  static constexpr char DIR_EXISTS[] = "Директорія існує";
  static constexpr char OPEN_DIR_ERROR[] = "Помилка відкриття директорії";
  static constexpr char READ_DIR_ERROR[] = "Помилка читання директорії";
  static constexpr char CLOSE_DIR_ERROR[] = "Помилка закриття директорії";
  static constexpr char RENAME_ERROR[] = "Старе і нове ім'я збігаються або спроба переміщення каталогу до самого себе";
  static constexpr char OPEN_FILE_ERROR[] = "Помилка відкриття файлу";
  static constexpr char CREATE_FILE_ERROR[] = "Помилка створення файлу";
  static constexpr char CLOSE_FILE_ERROR[] = "Помилка закриття файлу";
  static constexpr char SEEK_ERROR[] = "Помилка встановлення позиції";
  static constexpr char READ_ERROR[] = "Помилка читання з файлу";
  static constexpr char WRITE_ERROR[] = "Помилка завершення запису файлу";
  static constexpr char READ_COUNT[] = "Прочитано";
  static constexpr char WRITE_COUNT[] = "Записано";
  static constexpr char EXPECTED_COUNT[] = "Очікувалося";
  static constexpr char ALLOCATION_ERROR[] = "Помилка виділення пам'яті";
  static constexpr char BUSY_ERROR[] = "Вже працює інша задача";
  static constexpr char REMOVE_ROOT_ERROR[] = "Видалення кореня карти або небезпечного шляху заборонено";
  static constexpr char HANDLER_ERROR[] = "Спроба зміни обробника під час фонової задачі. Скасовую задачу";
  static constexpr char RESTART_MESSAGE[] = "Задачу зупинено через спробу зміни обробника. Закриваю файли та відмонтовую карту перед перезапуском ESP32";
  static constexpr char UNMOUNT_BUSY[] = "Відмонтування відхилено: триває операція з картою";
  static constexpr char UNMOUNT_FILES[] = "Відмонтування відхилено: відкритих файлів";
  static constexpr char UNMOUNT_TASK[] = "Відмонтування відхилено: працює фонова задача";
  static constexpr char TASK_STARTED[] = "is working now";
  static constexpr char TASK_FAILED[] = "was not running";
  static constexpr char REMOVE_ERROR[] = "Помилка під час видалення";
  static constexpr char REMOVE_FILE_ERROR[] = "Помилка видалення файлу";
  static constexpr char REMOVE_SUCCESS[] = "Успішно видалено";
  static constexpr char UNKNOWN_ENTRY[] = "Невідомий тип або не вдалося прочитати";
  static constexpr char COPY_STARTED[] = "Починаю копіювання";
  static constexpr char COPY_SOURCE[] = "З";
  static constexpr char COPY_DESTINATION[] = "До";
  static constexpr char COPY_CANCELED[] = "Копіювання скасовано";
  static constexpr char COPY_SUCCESS[] = "Успішно скопійовано";
  static constexpr char COPY_ERROR[] = "Невдача копіювання";
  static constexpr char NOT_MOUNTED[] = "Карту пам'яті не примонтовано";
  static constexpr char ROOT_STAT_ERROR[] = "Помилка читання stat під час монтування SD";
  /**
   * @brief Дозволяє видалення лише за наявності імені нижче кореня карти.
   *
   * @param path Шлях без точки монтування.
   * @return true для дочірнього шляху, false для кореня, переходу вгору або некоректного шляху.
   */
  static bool isRemovalPathSafe(const char* path)
  {
    if (!path || *path != PATH_SEPARATOR)
      return false;

    bool has_name = false;
    while (*path)
    {
      if (*path == PATH_SEPARATOR)
      {
        ++path;
        continue;
      }

      bool named = false;
      size_t dots = 0;
      while (*path && *path != PATH_SEPARATOR)
      {
        if (*path == '\\' || static_cast<unsigned char>(*path) < ' ')
          return false;

        if (*path == DOT)
          ++dots;
        else if (*path != ' ')
          named = true;

        ++path;
      }

      if (!named && dots > 1)
        return false;

      if (named)
        has_name = true;
    }

    return has_name;
  }

  FileManager::FileManager() : _ACCESS_MUTEX(&_mutex_storage)
  {
    const char* home = getenv("HOME");
    if (home && *home == '/')
      _root = String(home) + SD_MOUNTPOINT;
  }

  String FileManager::makeFullPath(const char* path)
  {
    if (!path || *path != '/' || !isMountedUnlocked())
      return emptyString;

    std::filesystem::path full_path(_root.c_str());
    for (const auto& part : std::filesystem::path(path).relative_path())
    {
      if (part == "..")
        return emptyString;

      full_path /= part;
      struct stat info;
      if (lstat(full_path.c_str(), &info) != 0)
      {
        if (errno == ENOENT)
          continue;

        return emptyString;
      }

      if (!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode))
        return emptyString;
    }

    return full_path.c_str();
  }

  String FileManager::makeUniqueFilename(const String& file_path)
  {
    if (!fileExistSilently(file_path.c_str()))
      return file_path;

    const int slash_pos = file_path.lastIndexOf(PATH_SEPARATOR);
    const int dot_pos = file_path.lastIndexOf(DOT);
    const size_t base_length = dot_pos > slash_pos ? dot_pos : file_path.length();
    const char* extension = file_path.c_str() + base_length;
    String candidate;
    unsigned long last_yield_ms = millis();

    for (uint32_t counter = 1; counter <= MAX_FILENAME_SUFFIX; ++counter)
    {
      candidate.clear();
      if (!candidate.concat(file_path.c_str(), base_length) || !candidate.concat(SUFFIX_OPEN) ||
          !candidate.concat(counter) || !candidate.concat(SUFFIX_CLOSE) || !candidate.concat(extension))
        return emptyString;

      if (!fileExistSilently(candidate.c_str()))
        return candidate;

      if (millis() - last_yield_ms > YIELD_INTERVAL_MS)
      {
        delay(YIELD_DELAY_MS);
        last_yield_ms = millis();
      }
    }

    return emptyString;
  }

  bool FileManager::readStat(struct stat& out_stat, const char* path)
  {
    const String full_path = makeFullPath(path);
    if (full_path.isEmpty())
      return false;

    MutexGuard lock(_ACCESS_MUTEX);
    return _card_state == CardState::READY && stat(full_path.c_str(), &out_stat) == 0;
  }

  size_t FileManager::getFileSize(const char* path)
  {
    struct stat info;
    if (!readStat(info, path) || !S_ISREG(info.st_mode))
      return 0;

    return static_cast<size_t>(info.st_size);
  }

  uint8_t FileManager::getEntryTypeUnlocked(const char* path)
  {
    struct stat info;
    if (lstat(path, &info) != 0)
      return DT_UNKNOWN;

    if (S_ISREG(info.st_mode))
      return DT_REG;

    return S_ISDIR(info.st_mode) ? DT_DIR : DT_UNKNOWN;
  }

  bool FileManager::fileExist(const char* path)
  {
    const bool found = fileExistSilently(path);
    if (!found)
      log_e("%s [ %s ] %s", FILE_LABEL, path ? path : NULL_PATH, NOT_FOUND);

    return found;
  }

  bool FileManager::fileExistSilently(const char* path)
  {
    struct stat info;
    return readStat(info, path) && S_ISREG(info.st_mode);
  }

  bool FileManager::dirExist(const char* path)
  {
    const bool found = dirExistSilently(path);
    if (!found)
      log_e("%s [ %s ] %s", DIR_LABEL, path ? path : NULL_PATH, NOT_FOUND);

    return found;
  }

  bool FileManager::dirExistSilently(const char* path)
  {
    struct stat info;
    return readStat(info, path) && S_ISDIR(info.st_mode);
  }

  bool FileManager::exists(const char* path)
  {
    const bool found = existsSilently(path);
    if (!found)
      log_e("[ %s ] %s", path ? path : NULL_PATH, NOT_EXIST);

    return found;
  }

  bool FileManager::existsSilently(const char* path)
  {
    struct stat info;
    return readStat(info, path) && (S_ISREG(info.st_mode) || S_ISDIR(info.st_mode));
  }

  bool FileManager::createDir(const char* path)
  {
    const String full_path = makeFullPath(path);
    if (full_path.isEmpty())
      return false;

    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
      return false;

    if (mkdir(full_path.c_str(), DIR_PERMISSIONS) == 0)
      return true;

    const int error = errno;
    log_e("%s: %s", CREATE_DIR_ERROR, full_path.c_str());
    if (error == EEXIST)
      log_e("%s", DIR_EXISTS);

    return false;
  }

  bool FileManager::rename(const char* old_name, const char* new_name, bool replace)
  {
    if (!isRemovalPathSafe(old_name) || !isRemovalPathSafe(new_name) || !exists(old_name))
      return false;

    const String source = makeFullPath(old_name);
    const String destination = makeFullPath(new_name);
    if (source.isEmpty() || destination.isEmpty())
      return false;

    if (destination.startsWith(source) &&
        (destination.length() == source.length() || destination[source.length()] == PATH_SEPARATOR))
    {
      log_e("%s", RENAME_ERROR);
      return false;
    }

    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
      return false;

    return renameat2(AT_FDCWD, source.c_str(), AT_FDCWD, destination.c_str(), replace ? 0 : RENAME_NOREPLACE) == 0;
  }

  size_t FileManager::readFile(const char* path, void* out_buffer, size_t len, int32_t seek_pos)
  {
    const String full_path = makeFullPath(path);
    if (full_path.isEmpty() || !out_buffer || len == 0)
      return 0;

    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
      return 0;

    const int fd = open(full_path.c_str(), O_RDONLY);
    if (fd < 0)
    {
      log_e("%s: %s", OPEN_FILE_ERROR, full_path.c_str());
      return 0;
    }

    const size_t bytes_read = readUnlocked(fd, out_buffer, len, seek_pos > 0 ? seek_pos : 0);
    if (close(fd) != 0)
      log_e("%s: %s", CLOSE_FILE_ERROR, full_path.c_str());

    return bytes_read;
  }

  size_t FileManager::readFromFile(FILE* file, void* out_buffer, size_t len, size_t seek_pos)
  {
    if (!file || !out_buffer)
    {
      log_e("%s", BAD_ARGUMENTS);
      return 0;
    }

    if (len == 0)
      return 0;

    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
      return 0;

    return readUnlocked(fileno(file), out_buffer, len, seek_pos);
  }

  size_t FileManager::readUnlocked(int fd, void* buffer, size_t len, size_t offset)
  {
    if (offset > 0 && lseek(fd, offset, SEEK_SET) == -1)
    {
      log_e("%s [%zu]", SEEK_ERROR, offset);
      return 0;
    }

    const ssize_t bytes_read = read(fd, buffer, len);
    if (bytes_read < 0)
    {
      log_e("%s", READ_ERROR);
      return 0;
    }

    if (static_cast<size_t>(bytes_read) != len)
      log_e("%s: [ %zd ]  %s: [ %zu ]", READ_COUNT, bytes_read, EXPECTED_COUNT, len);

    return bytes_read;
  }

  bool FileManager::readFromFileExact(FILE* file, void* out_buffer, size_t len, size_t seek_pos)
  {
    return readFromFile(file, out_buffer, len, seek_pos) == len;
  }

  String FileManager::readFileToStr(const String& path)
  {
    if (path.isEmpty())
      return emptyString;

    const size_t file_size = getFileSize(path.c_str());
    if (file_size == 0 || file_size == SIZE_MAX)
      return emptyString;

    char* buffer = static_cast<char*>(malloc(file_size + 1));
    if (!buffer)
    {
      log_e("%s: %zu b", ALLOCATION_ERROR, file_size);
      return emptyString;
    }

    const size_t bytes_read = readFile(path.c_str(), buffer, file_size);
    buffer[bytes_read] = '\0';
    String contents(buffer);
    free(buffer);
    return contents;
  }

  size_t FileManager::writeFile(const char* path, const void* buffer, size_t len)
  {
    if (len == 0)
      return 0;

    const String full_path = makeFullPath(path);
    if (full_path.isEmpty() || !buffer)
    {
      log_e("%s", BAD_ARGUMENTS);
      return 0;
    }

    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
      return 0;

    const int fd = open(full_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, FILE_PERMISSIONS);
    if (fd < 0)
    {
      log_e("%s: %s", OPEN_FILE_ERROR, full_path.c_str());
      return 0;
    }

    const size_t written = writeBlocksUnlocked(fd, buffer, len);
    return finishWriteUnlocked(fd, path) ? written : 0;
  }

  bool FileManager::finishWriteUnlocked(int fd, const char* path)
  {
    const bool synced = fsync(fd) == 0;
    const bool closed = close(fd) == 0;
    if (!synced || !closed)
      log_e("%s: %s", WRITE_ERROR, path);

    return synced && closed;
  }

  bool FileManager::writeFileExact(const char* path, const void* buffer, size_t len)
  {
    return len != 0 && writeFile(path, buffer, len) == len;
  }

  size_t FileManager::writeToFile(FILE* file, const void* buffer, size_t len)
  {
    if (len == 0)
      return 0;

    if (!file || !buffer)
    {
      log_e("%s", BAD_ARGUMENTS);
      return 0;
    }

    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
      return 0;

    return writeBlocksUnlocked(fileno(file), buffer, len);
  }

  size_t FileManager::writeBlocksUnlocked(int fd, const void* buffer, size_t len)
  {
    const uint8_t* data = static_cast<const uint8_t*>(buffer);
    size_t total_written = 0;
    unsigned long last_yield_ms = millis();

    while (total_written < len)
    {
      const size_t chunk = std::min(len - total_written, WRITE_BLOCK_SIZE);
      const ssize_t written = write(fd, data + total_written, chunk);
      if (written <= 0)
        break;

      total_written += static_cast<size_t>(written);
      if (millis() - last_yield_ms > YIELD_INTERVAL_MS)
      {
        delay(YIELD_DELAY_MS);
        last_yield_ms = millis();
      }
    }

    if (total_written != len)
      log_e("%s: [ %zu ]  %s: [ %zu ]", WRITE_COUNT, total_written, EXPECTED_COUNT, len);

    return total_written;
  }

  FILE* FileManager::openFile(const char* path, const char* mode)
  {
    const String full_path = makeFullPath(path);
    if (full_path.isEmpty() || !mode)
      return nullptr;

    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
      return nullptr;

    FILE* file = fopen(full_path.c_str(), mode);
    if (file)
      _open_files.push_back(file);
    else
      log_e("%s: %s", OPEN_FILE_ERROR, full_path.c_str());

    return file;
  }

  bool FileManager::closeFile(FILE*& file)
  {
    if (!file)
      return false;

    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
      return false;

    const auto entry = std::find(_open_files.begin(), _open_files.end(), file);
    if (entry != _open_files.end())
      _open_files.erase(entry);

    const bool success = closeStreamUnlocked(file);
    file = nullptr;
    return success;
  }

  bool FileManager::closeStreamUnlocked(FILE* file)
  {
    const bool flushed = fflush(file) == 0;
    const bool synced = fsync(fileno(file)) == 0;
    const bool closed = fclose(file) == 0;
    return flushed && synced && closed;
  }

  bool FileManager::seekPos(FILE* file, int32_t pos, uint8_t mode)
  {
    if (!file)
      return false;

    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
      return false;

    if (lseek(fileno(file), pos, mode) == -1)
    {
      log_e("%s [%d]", SEEK_ERROR, pos);
      return false;
    }

    return true;
  }

  off_t FileManager::currentPosition(FILE* file) const
  {
    if (!file)
      return -1;

    MutexGuard lock(_ACCESS_MUTEX);
    return _card_state == CardState::READY ? lseek(fileno(file), 0, SEEK_CUR) : -1;
  }

  size_t FileManager::getPos(FILE* file)
  {
    const off_t position = currentPosition(file);
    return position < 0 ? 0 : static_cast<size_t>(position);
  }

  size_t FileManager::available(FILE* file, size_t file_size)
  {
    const off_t position = currentPosition(file);
    if (position < 0 || static_cast<size_t>(position) >= file_size)
      return 0;

    return file_size - static_cast<size_t>(position);
  }

  bool FileManager::indexFilesByExt(const char* dir_path, const std::vector<String>& file_ext, std::vector<FileInfo>& out_entries)
  {
    return index(dir_path, FILES_BY_EXTENSION, file_ext, out_entries);
  }

  bool FileManager::indexFiles(const char* dir_path, std::vector<FileInfo>& out_entries)
  {
    return index(dir_path, FILES, {}, out_entries);
  }

  bool FileManager::indexDirs(const char* dir_path, std::vector<FileInfo>& out_entries)
  {
    return index(dir_path, DIRECTORIES, {}, out_entries);
  }

  bool FileManager::indexAll(const char* dir_path, std::vector<FileInfo>& out_entries)
  {
    return index(dir_path, ALL_ENTRIES, {}, out_entries);
  }

  bool FileManager::index(const char* dir_path, IndexMode mode, const std::vector<String>& file_ext, std::vector<FileInfo>& out_entries)
  {
    out_entries.clear();
    const String full_path = makeFullPath(dir_path);
    if (full_path.isEmpty())
      return false;

    out_entries.reserve(INITIAL_INDEX_CAPACITY);
    {
      MutexGuard lock(_ACCESS_MUTEX);
      if (_card_state != CardState::READY)
        return false;

      DIR* dir = opendir(full_path.c_str());
      if (!dir)
      {
        log_e("%s %s", OPEN_DIR_ERROR, full_path.c_str());
        return false;
      }

      bool success = false;
      unsigned long last_yield_ms = millis();
      while (true)
      {
        if (millis() - last_yield_ms > YIELD_INTERVAL_MS)
        {
          delay(YIELD_DELAY_MS);
          last_yield_ms = millis();
        }

        errno = 0;
        const dirent* entry = readdir(dir);
        if (!entry)
        {
          success = errno == 0;
          if (!success)
            log_e("%s %s: %d", READ_DIR_ERROR, full_path.c_str(), errno);

          break;
        }

        const char* name = entry->d_name;
        if (std::strcmp(name, CURRENT_DIR) == 0 || std::strcmp(name, PARENT_DIR) == 0)
          continue;

        uint8_t type = entry->d_type;
        if (type == DT_UNKNOWN)
        {
          String entry_path = full_path;
          if (!entry_path || !entry_path.concat(PATH_SEPARATOR) || !entry_path.concat(name))
            break;

          type = getEntryTypeUnlocked(entry_path.c_str());
        }

        const bool is_dir = type == DT_DIR;
        if (!is_dir && type != DT_REG)
          continue;

        bool include = mode == ALL_ENTRIES || (is_dir ? mode == DIRECTORIES : mode == FILES);
        if (!is_dir && mode == FILES_BY_EXTENSION)
        {
          for (const String& extension : file_ext)
          {
            if (endsWith(name, extension.c_str()))
            {
              include = true;
              break;
            }
          }
        }

        if (include)
          out_entries.emplace_back(name, is_dir);
      }

      if (closedir(dir) != 0)
      {
        log_e("%s: %s", CLOSE_DIR_ERROR, full_path.c_str());
        success = false;
      }

      if (!success)
      {
        out_entries.clear();
        return false;
      }
    }

    out_entries.shrink_to_fit();
    std::sort(out_entries.begin(), out_entries.end());
    return true;
  }

  bool FileManager::startRemoving(const char* path)
  {
    if (!isRemovalPathSafe(path))
    {
      log_e("%s", REMOVE_ROOT_ERROR);
      return false;
    }

    return startTask(Task::REMOVE, path, nullptr);
  }

  bool FileManager::startCopyingFile(const char* from, const char* to)
  {
    return startTask(Task::COPY, from, to);
  }

  bool FileManager::startWiping(const char* path)
  {
    if (!isRemovalPathSafe(path))
    {
      log_e("%s", REMOVE_ROOT_ERROR);
      return false;
    }

    return startTask(Task::WIPE, path, nullptr);
  }

  bool FileManager::startTask(Task task, const char* source, const char* destination)
  {
    const bool copying = task == Task::COPY;
    const bool wiping = task == Task::WIPE;
    if (isEmptyStr(source) || (copying && isEmptyStr(destination)))
    {
      log_e("%s", BAD_ARGUMENTS);
      return false;
    }

    if (isWorking())
    {
      log_e("%s", BUSY_ERROR);
      return false;
    }

    const bool found = (copying || wiping) ? fileExist(source) : exists(source);
    if (!found)
      return false;

    portENTER_CRITICAL(&_state_lock);
    const bool can_start = _card_state == CardState::READY && !isWorking();
    if (can_start)
    {
      _is_canceled = false;
      _active_task = task;
    }
    portEXIT_CRITICAL(&_state_lock);

    if (!can_start)
      return false;

    _source_path = source;
    if (copying)
    {
      _copy_to_path = destination;
      _copy_progress = 0;
    }

    if (_source_path != source || (copying && _copy_to_path != destination))
    {
      log_e("%s", ALLOCATION_ERROR);
      finishTask();
      return false;
    }

    const char* task_name = copying ? COPY_TASK_NAME : (wiping ? WIPE_TASK_NAME : REMOVE_TASK_NAME);
    if (xTaskCreatePinnedToCore(runTask, task_name, TASK_STACK_BYTES, this, TASK_PRIORITY, nullptr, TASK_CORE) != pdPASS)
    {
      log_e("%s %s", task_name, TASK_FAILED);
      finishTask();
      return false;
    }

    log_i("%s %s", task_name, TASK_STARTED);
    return true;
  }

  void FileManager::runTask(void* params)
  {
    FileManager* manager = static_cast<FileManager*>(params);
    bool result = false;
    if (!manager->_is_canceled)
    {
      if (manager->_active_task == Task::REMOVE)
        result = manager->removeEntry();
      else if (manager->_active_task == Task::WIPE)
        result = manager->wipeEntry();
      else
        result = manager->copyFile();
    }

    manager->_last_task_result = result;

    if (manager->_card_state != CardState::RESTARTING && manager->_done_handler)
      manager->_done_handler(result, manager->_done_arg);

    manager->finishTask();
    vTaskDelete(nullptr);
  }

  void FileManager::finishTask()
  {
    portENTER_CRITICAL(&_state_lock);
    _active_task = Task::IDLE;
    const bool restart = _card_state == CardState::RESTARTING;
    portEXIT_CRITICAL(&_state_lock);
    if (!restart)
      return;

    log_e("%s", RESTART_MESSAGE);
    while (true)
    {
      portENTER_CRITICAL(&_state_lock);
      const bool drained = _active_removals == 0;
      portEXIT_CRITICAL(&_state_lock);
      if (drained)
        break;

      delay(YIELD_DELAY_MS);
    }

    {
      MutexGuard lock(_ACCESS_MUTEX);
      releaseCardUnlocked();
    }

    esp_restart();
  }

  void FileManager::cancel()
  {
    _is_canceled = true;
  }

  bool FileManager::isWorking() const
  {
    return _active_task != Task::IDLE;
  }

  bool FileManager::lastTaskResult() const
  {
    return _last_task_result;
  }

  uint8_t FileManager::getCopyProgress() const
  {
    return _copy_progress;
  }

  template <typename Handler>
  void FileManager::setHandler(Handler& current, void*& current_arg, Handler& handler, void* arg)
  {
    portENTER_CRITICAL(&_state_lock);
    const bool violation = isWorking();
    if (violation)
    {
      _card_state = CardState::RESTARTING;
      _is_canceled = true;
    }
    else if (_card_state != CardState::RESTARTING)
    {
      current.swap(handler);
      current_arg = arg;
    }
    portEXIT_CRITICAL(&_state_lock);

    if (violation)
      log_e("%s", HANDLER_ERROR);
  }

  void FileManager::onTaskDone(TaskDoneHandler handler, void* arg)
  {
    setHandler(_done_handler, _done_arg, handler, arg);
  }

  void FileManager::onCopyProgress(CopyProgressHandler handler, void* arg)
  {
    setHandler(_copy_progress_handler, _copy_progress_arg, handler, arg);
  }

  void FileManager::notifyCopyProgress(uint8_t progress)
  {
    if (!_is_canceled && _copy_progress_handler)
      _copy_progress_handler(progress, _copy_progress_arg);
  }

  bool FileManager::removeEntry()
  {
    const String full_path = makeFullPath(_source_path.c_str());
    if (full_path.isEmpty())
      return false;

    bool removed;
    {
      MutexGuard lock(_ACCESS_MUTEX);
      if (getEntryTypeUnlocked(full_path.c_str()) == DT_DIR)
      {
        unsigned long last_yield_ms = millis();
        removed = rmDirRecursively(full_path.c_str(), last_yield_ms);
      }
      else
      {
        removed = !_is_canceled && rmFileUnlocked(full_path.c_str());
      }
    }

    if (removed)
      log_i("%s: %s", REMOVE_SUCCESS, full_path.c_str());

    return removed;
  }

  bool FileManager::rmFile(const char* path)
  {
    if (isEmptyStr(path))
    {
      log_e("%s", BAD_ARGUMENTS);
      return false;
    }

    const String full_path = makeFullPath(path);
    if (full_path.isEmpty())
      return false;

    MutexGuard lock(_ACCESS_MUTEX);
    return _card_state == CardState::READY && rmFileUnlocked(full_path.c_str());
  }

  bool FileManager::wipeFile(const char* path)
  {
    if (isEmptyStr(path))
    {
      log_e("%s", BAD_ARGUMENTS);
      return false;
    }

    const String full_path = makeFullPath(path);
    if (full_path.isEmpty())
      return false;

    MutexGuard lock(_ACCESS_MUTEX);
    return _card_state == CardState::READY && wipeFileUnlocked(full_path.c_str(), false);
  }

  bool FileManager::wipeEntry()
  {
    const String full_path = makeFullPath(_source_path.c_str());
    if (full_path.isEmpty())
      return false;

    bool wiped;
    {
      MutexGuard lock(_ACCESS_MUTEX);
      wiped = !_is_canceled && wipeFileUnlocked(full_path.c_str(), true);
    }

    if (wiped)
      log_i("%s: %s", REMOVE_SUCCESS, full_path.c_str());

    return wiped;
  }

  bool FileManager::wipeFileUnlocked(const char* path, bool cancellable)
  {
    const int fd = open(path, O_RDWR);
    if (fd < 0)
    {
      log_e("%s: %s", OPEN_FILE_ERROR, path);
      return false;
    }

    struct stat info;
    if (fstat(fd, &info) != 0 || !S_ISREG(info.st_mode))
    {
      close(fd);
      log_e("%s: %s", OPEN_FILE_ERROR, path);
      return false;
    }

    size_t remaining = info.st_size > 0 ? static_cast<size_t>(info.st_size) : 0;
    bool write_ok = true;
    if (remaining > 0)
    {
      static constexpr size_t STACK_ZERO_SIZE = 512;
      const size_t desired = std::min(remaining, WRITE_BLOCK_SIZE);
      uint8_t* heap_zero = desired > STACK_ZERO_SIZE ? static_cast<uint8_t*>(calloc(1, desired)) : nullptr;
      uint8_t stack_zero[STACK_ZERO_SIZE]{};
      const uint8_t* zero_buf = heap_zero ? heap_zero : stack_zero;
      const size_t chunk_cap = heap_zero ? desired : STACK_ZERO_SIZE;

      unsigned long last_yield_ms = millis();
      while (remaining > 0)
      {
        if (cancellable && _is_canceled)
        {
          write_ok = false;
          break;
        }

        const size_t chunk = std::min(remaining, chunk_cap);
        if (writeBlocksUnlocked(fd, zero_buf, chunk) != chunk)
        {
          write_ok = false;
          break;
        }

        remaining -= chunk;
        if (cancellable && millis() - last_yield_ms >= YIELD_INTERVAL_MS)
        {
          delay(YIELD_DELAY_MS);
          last_yield_ms = millis();
        }
      }

      free(heap_zero);
    }

    const bool flushed = finishWriteUnlocked(fd, path);
    if (!write_ok || !flushed)
      return false;

    return rmFileUnlocked(path);
  }

  bool FileManager::rmFileUnlocked(const char* path)
  {
    if (unlink(path) == 0)
      return true;

    log_e("%s: %s", REMOVE_FILE_ERROR, path);
    return false;
  }

  bool FileManager::rmDir(const char* path)
  {
    if (!isRemovalPathSafe(path))
    {
      log_e("%s", REMOVE_ROOT_ERROR);
      return false;
    }

    const String full_path = makeFullPath(path);
    if (full_path.isEmpty())
      return false;

    portENTER_CRITICAL(&_state_lock);
    const bool ready = _card_state == CardState::READY;
    if (ready)
    {
      ++_active_removals;
      if (!isWorking())
        _is_canceled = false;
    }
    portEXIT_CRITICAL(&_state_lock);
    if (!ready)
      return false;

    bool removed;
    {
      MutexGuard lock(_ACCESS_MUTEX);
      unsigned long last_yield_ms = millis();
      removed = rmDirRecursively(full_path.c_str(), last_yield_ms);
    }

    portENTER_CRITICAL(&_state_lock);
    --_active_removals;
    portEXIT_CRITICAL(&_state_lock);
    return removed;
  }

  bool FileManager::rmDirRecursively(const char* path, unsigned long& last_yield_ms)
  {
    DIR* dir = opendir(path);
    if (!dir)
    {
      log_e("%s: %s", OPEN_DIR_ERROR, path);
      return false;
    }

    bool reached_end = false;
    while (!_is_canceled)
    {
      errno = 0;
      const dirent* entry = readdir(dir);
      if (!entry)
      {
        reached_end = errno == 0;
        break;
      }

      const char* name = entry->d_name;
      if (std::strcmp(name, CURRENT_DIR) == 0 || std::strcmp(name, PARENT_DIR) == 0)
        continue;

      String entry_path = path;
      if (!entry_path || !entry_path.concat(PATH_SEPARATOR) || !entry_path.concat(name))
        break;

      uint8_t type = entry->d_type;
      if (type == DT_UNKNOWN)
        type = getEntryTypeUnlocked(entry_path.c_str());

      if (type == DT_REG)
      {
        if (!rmFileUnlocked(entry_path.c_str()))
          break;
      }
      else if (type == DT_DIR)
      {
        if (!rmDirRecursively(entry_path.c_str(), last_yield_ms))
          break;
      }
      else
      {
        log_e("%s: %s", UNKNOWN_ENTRY, entry_path.c_str());
        break;
      }

      if (millis() - last_yield_ms > YIELD_INTERVAL_MS)
      {
        xSemaphoreGive(_ACCESS_MUTEX);
        delay(YIELD_DELAY_MS);
        xSemaphoreTake(_ACCESS_MUTEX, portMAX_DELAY);
        last_yield_ms = millis();
      }
    }

    const bool closed = closedir(dir) == 0;
    if (_is_canceled)
      return false;

    if (!reached_end || !closed || rmdir(path) != 0)
    {
      log_e("%s: %s", REMOVE_ERROR, path);
      return false;
    }

    return true;
  }

  bool FileManager::copyFile()
  {
    _copy_to_path = makeUniqueFilename(_copy_to_path);
    if (_copy_to_path.isEmpty())
      return false;

    const String from = makeFullPath(_source_path.c_str());
    const String to = makeFullPath(_copy_to_path.c_str());
    if (from.isEmpty() || to.isEmpty())
      return false;

    const bool copied = createFileCopy(from.c_str(), to.c_str());
    if (copied)
      log_i("%s: %s", COPY_SUCCESS, from.c_str());
    else if (_is_canceled)
      log_i("%s: %s", COPY_CANCELED, from.c_str());
    else
      log_i("%s: %s", COPY_ERROR, from.c_str());

    return copied;
  }

  int FileManager::openCopySourceUnlocked(const char* path, size_t& file_size)
  {
    const int fd = open(path, O_RDONLY);
    if (fd < 0)
    {
      log_e("%s: %s", OPEN_FILE_ERROR, path);
      return -1;
    }

    struct stat info;
    if (fstat(fd, &info) != 0)
    {
      log_e("%s: %s", READ_ERROR, path);
      if (close(fd) != 0)
        log_e("%s: %s", CLOSE_FILE_ERROR, path);

      return -1;
    }

    file_size = static_cast<size_t>(info.st_size);
    return fd;
  }

  bool FileManager::createFileCopy(const char* from, const char* to)
  {
    MutexGuard lock(_ACCESS_MUTEX);
    if (_is_canceled)
      return false;

    size_t file_size;
    const int source_fd = openCopySourceUnlocked(from, file_size);
    if (source_fd < 0)
      return false;

    const int destination_fd = open(to, O_WRONLY | O_CREAT | O_EXCL, FILE_PERMISSIONS);
    if (destination_fd < 0)
    {
      log_e("%s: %s", CREATE_FILE_ERROR, to);
      if (close(source_fd) != 0)
        log_e("%s: %s", CLOSE_FILE_ERROR, from);

      return false;
    }

    size_t remaining = file_size;
    if (file_size == 0)
    {
      _copy_progress = COPY_COMPLETE;
      delay(EMPTY_COPY_DELAY_MS);
    }
    else
    {
      const bool use_psram = psramInit();
      const size_t buffer_size = std::min(file_size, use_psram ? PSRAM_COPY_BUFFER_SIZE : RAM_COPY_BUFFER_SIZE);
      void* buffer = use_psram ? ps_malloc(buffer_size) : malloc(buffer_size);
      if (!buffer)
      {
        close(destination_fd);
        close(source_fd);
        log_e("%s: %zu b", ALLOCATION_ERROR, buffer_size);
        esp_restart();
      }

      log_i("%s", COPY_STARTED);
      log_i("%s: %s", COPY_SOURCE, from);
      log_i("%s: %s", COPY_DESTINATION, to);

      unsigned long last_yield_ms = millis();
      uint8_t reported_progress = 0;
      while (!_is_canceled && remaining > 0)
      {
        const size_t chunk = std::min(remaining, buffer_size);
        const ssize_t bytes_read = read(source_fd, buffer, chunk);
        if (bytes_read <= 0)
          break;

        const size_t written = writeBlocksUnlocked(destination_fd, buffer, bytes_read);
        if (written != static_cast<size_t>(bytes_read))
          break;

        remaining -= written;
        const float fraction = static_cast<float>(file_size - remaining) / file_size;
        const uint8_t progress = static_cast<uint8_t>(fraction * COPY_COMPLETE);
        _copy_progress = progress;

        if (millis() - last_yield_ms > YIELD_INTERVAL_MS)
        {
          // Даємо IDLE0 повний тік, поки FileServer ще чекає на м'ютекс карти.
          delay(YIELD_DELAY_MS);
          xSemaphoreGive(_ACCESS_MUTEX);
          if (reported_progress != progress)
          {
            reported_progress = progress;
            notifyCopyProgress(progress);
          }

          delay(YIELD_DELAY_MS);
          xSemaphoreTake(_ACCESS_MUTEX, portMAX_DELAY);
          last_yield_ms = millis();
        }
      }

      free(buffer);
    }

    const bool saved = finishWriteUnlocked(destination_fd, to);
    const bool closed = close(source_fd) == 0;
    if (_is_canceled)
    {
      rmFileUnlocked(to);
      return false;
    }

    return remaining == 0 && saved && closed;
  }

  bool FileManager::isMounted() const
  {
    MutexGuard lock(_ACCESS_MUTEX);
    if (_card_state != CardState::READY)
    {
      log_e("%s", NOT_MOUNTED);
      return false;
    }

    return isMountedUnlocked();
  }

  bool FileManager::isMountedUnlocked() const
  {
    struct stat info;
    if (lstat(_root.c_str(), &info) != 0)
    {
      log_e("%s", ROOT_STAT_ERROR);
      return false;
    }

    return S_ISDIR(info.st_mode);
  }

  bool FileManager::mount()
  {
    MutexGuard lock(_ACCESS_MUTEX);
    if (_root.isEmpty() || (mkdir(_root.c_str(), 0700) != 0 && errno != EEXIST) || !isMountedUnlocked())
      return false;

    _card_state = CardState::READY;
    return true;
  }

  void FileManager::unmount()
  {
    if (xSemaphoreTake(_ACCESS_MUTEX, 0) != pdTRUE)
    {
      log_i("%s", UNMOUNT_BUSY);
      return;
    }

    const size_t open_files = _open_files.size();
    portENTER_CRITICAL(&_state_lock);
    const CardState state = _card_state;
    const bool task_running = isWorking();
    const bool busy = state != CardState::READY || _active_removals != 0;
    const bool can_unmount = !busy && !task_running && open_files == 0;
    if (can_unmount)
      _card_state = CardState::UNMOUNTING;
    portEXIT_CRITICAL(&_state_lock);

    if (can_unmount)
    {
      releaseCardUnlocked();
      _card_state = CardState::UNMOUNTED;
    }
    xSemaphoreGive(_ACCESS_MUTEX);

    if (can_unmount || state == CardState::UNMOUNTED)
      return;

    if (task_running)
      log_i("%s", UNMOUNT_TASK);
    else if (busy)
      log_i("%s", UNMOUNT_BUSY);
    else
      log_i("%s: %zu", UNMOUNT_FILES, open_files);
  }

  void FileManager::releaseCardUnlocked()
  {
    for (FILE* file : _open_files)
      if (!closeStreamUnlocked(file))
        log_e("%s", CLOSE_FILE_ERROR);

    _open_files.clear();
  }

  FileManager _fs;
}  // namespace pixeler
