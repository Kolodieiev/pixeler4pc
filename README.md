<div align="center">

# 💻 pixeler4pc

**Desktop GUI Simulator & Port of the Pixeler Framework for Linux PC**  
*Порт GUI-частини фреймворку Pixeler для швидкої розробки інтерфейсів та 2D-ігор на Linux-ПК*

[![License](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Linux-lightgrey.svg)](https://github.com/Kolodieiev/pixeler4pc)
[![Renderer](https://img.shields.io/badge/SFML-3.0.2-8CC445.svg)](https://www.sfml-dev.org/download/sfml/3.0.2/)
[![IDE](https://img.shields.io/badge/IDE-VS_Code_%7C_CMake-007ACC.svg)](https://code.visualstudio.com/)
[![Core Framework](https://img.shields.io/badge/framework-Pixeler-orange.svg)](https://github.com/Kolodieiev/pixeler)

[**🇬🇧 English**](#-english) | [**🇺🇦 Українська**](#-українська) | [**🎨 Pixeler Framework**](https://github.com/Kolodieiev/pixeler) | [**📚 Docs / Документація**](https://github.com/Kolodieiev/pixeler/tree/main/docs)

---

### 📸 Showcase / Приклади роботи на ПК

| Sokoban 2D Game | Menu UI Example |
| :---: | :---: |
| ![pixeler4pc Sokoban Game](resources/image/sokoban.png) | ![pixeler4pc Menu UI](resources/image/cxxdroid_menu.png) |

</div>

---

## 🇬🇧 English

**pixeler4pc** is a desktop port of the GUI engine from the [**Pixeler**](https://github.com/Kolodieiev/pixeler) microcontroller framework to **Linux PC**. It provides **two-way GUI code compatibility** between ESP32 microcontrollers and Linux, significantly accelerating learning, 2D game development, and UI testing without constant reflashing.

Full framework documentation is available in the main [**Pixeler repository**](https://github.com/Kolodieiev/pixeler).

### ✨ Key Features

- **🔄 Two-Way Compatibility:** Write and test Pixeler contexts, widgets, and 2D games on Linux, then move the same GUI code directly to your ESP32 firmware.
- **🖼️ Powered by SFML 3.0.2:** Uses **SFML 3.0.2** for window rendering and input handling.
- **⌨️ Hardware Input Emulation:** Emulates physical buttons (including **short press** and **long press / hold** gestures) via keyboard, plus optional **touchscreen emulation** via mouse.
- **🔊 Audio:** Emulates I2S output using SFML Audio; the Pixeler sound player and compatible WAV resources can be used on Linux.
- **🌐 Networking:** Emulates Wi-Fi state while using Linux sockets for UDP, TCP, HTTP and HTTPS. This is not a complete ESP32 networking implementation.
- **⚡ Fast Iteration:** Build and debug directly in **VS Code** with instant launch instead of waiting for microcontroller flashing.

### Desktop example

The default example follows Perfect Devboard. Press `Enter` on the home screen
to open Files, Music, Maps, Games, Reader, Wi-Fi or Settings. The first launch
creates `~/Pixeler`. Copy a `.txt` book, `.mp3` track, `.png` image or `.lua`
script there to open it in the emulator. File transfers use port `8080`.

### 📚 PC Guides

- [Wi-Fi, HTTP(S) and networking limitations](docs/network.md)
- [Server and multiple clients on Linux](docs/multiple-instances.md)
- [Audio and filesystem notes](docs/audio-and-storage.md)

The PC guides are currently in Ukrainian. The [network shim reference](app/src/pixeler/src/shim/net/README.md) provides additional implementation details.

### 🛠️ Prerequisites & IDE Setup

- **OS:** Linux (Debian / Ubuntu-based instructions below)
- **Compiler:** Use the compiler recommended by SFML developers on the [Download SFML 3.0.2](https://www.sfml-dev.org/download/sfml/3.0.2/) page.
- **IDE:** [**Visual Studio Code**](https://code.visualstudio.com/) with the [**C/C++ Extension Pack**](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools-extension-pack) by Microsoft (includes CMake Tools).

> [!IMPORTANT]
> **Build directory:** The CMake project is located inside the **`app/`** folder — **always open or run the build from `app/`**, not from the repository root.

### 📦 Installing SFML 3.0.2 Locally & Configuring CMake

```bash
# 0. Install system dependencies
sudo apt update && sudo apt install -y \
    cmake build-essential \
    libfreetype6-dev libx11-dev libxrandr-dev libudev-dev \
    libgl1-mesa-dev libflac-dev libvorbis-dev libopenal-dev \
    libxcursor-dev libxi-dev libxinerama-dev libogg-dev \
    libmbedtls-dev libssh2-1-dev libfreetype-dev libharfbuzz-dev libssl-dev

# 1. Clone SFML 3.0.2 source code
git clone -b 3.0.2 https://github.com/SFML/SFML.git sfml-3.0.2
cd sfml-3.0.2

# 2. Configure (install locally into /usr/local)
cmake -B build -S . \
    -DCMAKE_BUILD_TYPE=Release \
    -DSFML_BUILD_EXAMPLES=OFF

# 3. Build using all CPU cores
cmake --build build -j$(nproc)

# 4. Install locally into the system
sudo cmake --install build
```

Then configure the SFML build flags in **`app/CMakeLists.txt`**:

```cmake
set(EN_GIT_BUILD OFF)       # Fetch SFML 3.0.2 via Git
set(EN_LOCAL_BUILD ON)      # Use locally installed SFML 3.0.2
set(EN_STATIC_SFML_LIB ON)  # ON if local SFML libraries are built statically, otherwise OFF
```

### 🚀 Building & Running in VS Code

1. Open the **`app/`** directory in VS Code (or select `app/CMakeLists.txt` in CMake Tools).
2. Make sure the **C/C++ Extension Pack** by Microsoft is installed.
3. Select your compiler kit, configure CMake, and build/run the target from the VS Code status bar or command palette.

### 🎮 Controls (Default Example)

| Input | Virtual Button | Action |
| :--- | :--- | :--- |
| `↑` `↓` `←` `→` (Arrow keys) | `BTN_UP`, `BTN_DOWN`, `BTN_LEFT`, `BTN_RIGHT` | Navigation / Movement |
| `Enter` | `BTN_OK` | Confirm / Select (**long press** supported in some screens, e.g., to open a context menu) |
| `Backspace` | `BTN_BACK` | Back / Cancel (**long press** supported in some screens) |
| Left / Right Mouse Button | Touchscreen | Touch & drag input (when `TOUCHSCREEN_SUPPORT` is enabled) |

#### 🔧 Customizing Keys & Input Behavior

1. **Configure virtual buttons, timings, and touchscreen** in [`app/src/pixeler/config/input_config.hpp`](app/src/pixeler/config/input_config.hpp):
   - Define virtual button IDs in `enum BtnID` and register them in the `BUTTONS` macro.
   - Adjust hold/lock thresholds (`PRESS_DURATION_TIME_MS`, `PRESS_LOCK_TIME_MS`, `CLICK_LOCK_TIME_MS`, `HOLD_LOCK_TIME_MS`).
   - Enable or disable `TOUCHSCREEN_SUPPORT` and set touch resolution/rotation.
2. **Remap keyboard scancodes** in [`app/src/pixeler/src/Pixeler.cpp`](app/src/pixeler/src/Pixeler.cpp):
   - Update the `sf::Keyboard::Scancode` mappings in the `sf::Event::KeyPressed`, `sf::Event::KeyReleased`, and `sf::Event::FocusLost` handlers.

---

## 🇺🇦 Українська

**pixeler4pc** — це порт GUI-частини прошивки фреймворку [**Pixeler**](https://github.com/Kolodieiev/pixeler) з мікроконтролера на **Linux-ПК**. Завдяки цьому порту досягається **двостороння сумісність коду для GUI** між мікроконтролером та ПК, що значно пришвидшує навчання, розробку 2D-ігор та тестування інтерфейсів без постійної перепрошивки плати.

Повну документацію фреймворку можна знайти в основному [**репозиторії Pixeler**](https://github.com/Kolodieiev/pixeler).

### ✨ Основні можливості

- **🔄 Двостороння сумісність GUI:** Код контекстів, віджетів та ігор можна переносити між ПК та ESP32; апаратні та мережеві можливості емулятора мають відмінності.
- **🖼️ Рендер на базі SFML 3.0.2:** Для виводу вікна та обробки подій використовується **SFML 3.0.2**.
- **⌨️ Емуляція вводу:** Підтримка фізичних кнопок із клавіатури (включно з **коротким натисканням** та **довгим утриманням**), а також емуляція **сенсорного екрана** мишею.
- **🔊 Звук:** Вивід I2S емулюється через SFML Audio; на Linux можна використовувати звуковий програвач Pixeler і сумісні WAV-ресурси.
- **🌐 Мережа:** Стан Wi-Fi імітується, а UDP, TCP, HTTP та HTTPS використовують сокети Linux. Це не повна реалізація мережевого API ESP32.
- **⚡ Швидка розробка у VS Code:** Миттєва збірка та відлагодження інтерфейсу без очікування прошивки мікроконтролера.

### Приклад для ПК

Стартовий приклад базується на Perfect Devboard. Натисніть `Enter` на головному
екрані, щоб відкрити меню файлів, музики, мап, ігор, читалки, Wi-Fi та налаштувань.
Під час першого запуску програма створює `~/Pixeler`. Скопіюйте туди книжку
`.txt`, трек `.mp3`, зображення `.png` чи скрипт `.lua`, щоб відкрити їх
в емуляторі. Файловий сервер використовує порт `8080`.

### 📚 Інструкції для ПК

- [Wi-Fi, HTTP(S) та мережеві обмеження](docs/network.md)
- [Сервер і кілька клієнтів на Linux](docs/multiple-instances.md)
- [Звук і файлове сховище](docs/audio-and-storage.md)
- [Деталі мережевого shim](app/src/pixeler/src/shim/net/README.md)

### 🛠️ Вимоги та середовище розробки

- **ОС:** Linux (інструкція нижче наведена для Debian / Ubuntu)
- **Компілятор:** Використовуйте компілятор, рекомендований розробниками SFML за посиланням: [Download SFML 3.0.2](https://www.sfml-dev.org/download/sfml/3.0.2/).
- **IDE:** [**Visual Studio Code**](https://code.visualstudio.com/) із встановленим розширенням [**C/C++ Extension Pack**](https://marketplace.visualstudio.com/items?itemName=ms-vscode.cpptools-extension-pack) від Microsoft.

> [!IMPORTANT]
> **Папка збірки:** Проєкт CMake розташований у директорії **`app/`** — **збірку потрібно виконувати саме з папки `app/`**, а не з кореня репозиторію.

### 📦 Встановлення SFML 3.0.2 локально та налаштування CMake

```bash
# 0. Встановлення залежностей
sudo apt update && sudo apt install -y \
    cmake build-essential \
    libfreetype6-dev libx11-dev libxrandr-dev libudev-dev \
    libgl1-mesa-dev libflac-dev libvorbis-dev libopenal-dev \
    libxcursor-dev libxi-dev libxinerama-dev libogg-dev \
    libmbedtls-dev libssh2-1-dev libfreetype-dev libharfbuzz-dev libssl-dev

# 1. Завантаження вихідного коду
git clone -b 3.0.2 https://github.com/SFML/SFML.git sfml-3.0.2
cd sfml-3.0.2

# 2. Конфігурація (встановлюємо локально в /usr/local)
cmake -B build -S . \
    -DCMAKE_BUILD_TYPE=Release \
    -DSFML_BUILD_EXAMPLES=OFF

# 3. Компіляція (використовуємо всі ядра процесора)
cmake --build build -j$(nproc)

# 4. Локальне встановлення в систему
sudo cmake --install build
```

Після цього налаштуйте прапори збірки у файлі **`app/CMakeLists.txt`**:

```cmake
set(EN_GIT_BUILD OFF)       # GIT SFML 3.0.2
set(EN_LOCAL_BUILD ON)      # Локальний SFML 3.0.2
set(EN_STATIC_SFML_LIB ON)  # Локальний SFML 3.0.2. Якщо бібліотеки зібрані статично — ON, інакше — OFF.
```

### 🚀 Збірка та запуск у VS Code

1. Відкрийте папку **`app/`** у VS Code (або вкажіть `app/CMakeLists.txt` у CMake Tools).
2. Переконайтеся, що встановлено плагін **C/C++ Extension Pack** від Microsoft.
3. Оберіть комплект компілятора (Kit), виконайте конфігурацію CMake та запустіть збірку проєкту.

### 🎮 Керування (у поточному прикладі)

| Клавіша / Ввід | Віртуальна кнопка | Дія |
| :--- | :--- | :--- |
| `↑` `↓` `←` `→` (Стрілки) | `BTN_UP`, `BTN_DOWN`, `BTN_LEFT`, `BTN_RIGHT` | Навігація / переміщення |
| `Enter` | `BTN_OK` | Підтвердження (у деяких вікнах підтримується **довге утримання**, наприклад, для відкриття контекстного меню) |
| `Backspace` | `BTN_BACK` | Назад / скасування (у деяких вікнах також підтримується **довге утримання**) |
| Ліва / права кнопка миші | Сенсорний екран | Емуляція дотиків та перетягування (якщо увімкнено `TOUCHSCREEN_SUPPORT`) |

#### 🔧 Зміна призначення та поведінки клавіш

1. **Налаштуйте віртуальні кнопки, таймінги та тачскрін** у файлі [`app/src/pixeler/config/input_config.hpp`](app/src/pixeler/config/input_config.hpp):
   - Додайте або змініть ідентифікатори кнопок у `enum BtnID` та в макросі `BUTTONS`.
   - За потреби скоригуйте час утримання (`PRESS_DURATION_TIME_MS`) і затримки блокування (`PRESS_LOCK_TIME_MS`, `CLICK_LOCK_TIME_MS`, `HOLD_LOCK_TIME_MS`).
   - Увімкніть або вимкніть `TOUCHSCREEN_SUPPORT` і задайте параметри сенсорної панелі.
2. **Прив'яжіть потрібні клавіші клавіатури** у файлі [`app/src/pixeler/src/Pixeler.cpp`](app/src/pixeler/src/Pixeler.cpp):
   - Змініть відповідність `sf::Keyboard::Scancode` у блоках обробки подій `sf::Event::KeyPressed`, `sf::Event::KeyReleased` та скидання стану в `sf::Event::FocusLost`.

---

## ⭐️ Підтримка проєкту / Support

If **pixeler4pc** helps you build and test your Pixeler UIs faster, please give this repository a **⭐️ Star**!  
Якщо проєкт став вам у пригоді — підтримайте репозиторій **⭐️ зірочкою**!

## 📄 License / Ліцензія

Licensed under the [**Apache License 2.0**](LICENSE).
