# BUILD — сборка приложения

## 1. Статус

| Что | Статус |
|---|---|
| Исходники upstream | Подключены как подмодуль, закреплён коммит `7bd5d0e7377a0db66b9ac73acc1580681d564a3f` (VESC Tool 8.00) |
| Компилятор и Qt | Проверены: MSVC 14.44.35207 (VS Build Tools 2022, Windows SDK 10.0.26100) + Qt 6.12.0 `msvc2022_64` с Qt Serial Port; кросс-сборка clang 20 + lld + `xwin` (Windows SDK 10.0.22621) + Qt 6.12.0 `win64_msvc2022_64`; Linux-хост clang 18 + Qt 6.12.0 `linux_gcc_64` |
| CMake и структура сборки | Готовы: `CMakeLists.txt`, `cmake/toolchain-windows-x64.cmake`, патчи в `patches/upstream/` |
| Скрипты PowerShell | `scripts/build.ps1`, `scripts/test.ps1` проверены на Windows 11 (CMake 4.4.4, Ninja 1.13.2, Visual Studio Build Tools 2022); `KI-015` закрыт |
| Исполняемый файл `motor-cli.exe` | Собран нативно (`build/bin/Release/motor-cli.exe` генератором Visual Studio, `build/bin/motor-cli.exe` с Ninja) и кросс-сборкой (`build-win/bin/motor-cli.exe`, PE32+); `version`/`commands` проверены на Windows |
| Проверка без GUI | На Windows: `motor-cli-tests` — 85 проверок, 0 ошибок (Release, MSVC); на Linux: 146 проверок, 0 ошибок; GUI-плагины не требуются. Для запуска `.exe` нужны Qt DLL в `PATH` или переносимая сборка (раздел 8) |
| Переносимая сборка | Каталог `dist/motor-cli-win64` собирается скриптом упаковки, но пока не хватает runtime DLL (`KI-011`) |

## 2. Целевая платформа и окружение

- **Целевая ОС MVP:** Windows x64.
- **Язык:** C++17.
- **Qt:** Qt 6.12.0, модули `Core`, `Network`, `SerialPort` (без `Gui`, `Widgets`, `Quick`, `Qml`). Для Windows используется пакет `msvc2022_64`; host-инструменты `moc`/`rcc`/`uic`/`qmake` — из `linux_gcc_64` (при кросс-сборке) или из установленного Windows Qt.
- **Компилятор Windows:** MSVC из Visual Studio Build Tools (нативная сборка) либо clang 20 + lld + `xwin` (кросс-сборка с Linux).
- **Система сборки:** CMake ≥3.24, генератор Ninja (или Visual Studio / Ninja на Windows).
- **Git:** обязателен, с поддержкой подмодулей.

> **Отклонение окружения:** сервер разработки работает под Linux, без прав root и без Windows/MSVC. Владелец разрешил действовать автономно и откладывать блокеры в задачи. Целевая платформа остаётся Windows x64; кросс-сборка используется для получения и проверки `.exe`, а Linux-сборка — для автоматических тестов. Решение зафиксировано в `D-014`.

## 3. Получение исходников

```bash
git clone --recurse-submodules https://github.com/AsianMoscow/vesc-tools-ai.git
cd vesc-tools-ai
git switch dev
git submodule update --init --recursive
```

Если репозиторий уже клонирован без подмодулей:

```bash
git submodule update --init --recursive
```

Оригинальный VESC Tool находится в `upstream/vesc_tool` и **не редактируется**. CMake копирует необходимые файлы в `build/generated/upstream` и применяет к ним патчи из `patches/upstream/` (см. `docs/UPSTREAM.md`). Для применения патчей в `PATH` должен быть `git`.

## 3.1. Дополнительные требования

- Для кросс-сборки/тестов на Linux нужен `git` (используется внешний CLI для локальной истории конфигурации).
- На целевой Windows-машине также требуется установленный `git` в `PATH`; библиотека libgit2 не используется. Упаковка `git` в дистрибутив не входит (`KI-017`).

## 4. Сборка на Windows (целевой способ)

Требуется Qt 6.12.0 `msvc2022_64` с модулем `qtserialport`, Visual Studio Build Tools (MSVC, Windows SDK) и CMake/Ninja. Сборка проверена на Windows 11 с MSVC 14.44.35207 (Build Tools 2022), Windows SDK 10.0.26100, CMake 4.4.4 и Ninja 1.13.2.

Прямые команды с `-G Ninja` нужно запускать из «Developer PowerShell for VS» или после `vcvars64.bat`, чтобы `cl.exe` был в `PATH`. Без этого CMake выбирает установленный Visual Studio generator (multi-config; артефакт — `build\bin\<Config>\motor-cli.exe`, например `build\bin\Release\motor-cli.exe`).

```powershell
# Из корня репозитория
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.12.0/msvc2022_64" `
  -DMOTOR_CLI_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Артефакт: `build/bin/motor-cli.exe` (CMake задаёт `RUNTIME_OUTPUT_DIRECTORY` = `bin`).

Обёртки:

| Скрипт | Назначение |
|---|---|
| `scripts/build.ps1` | Настройка и сборка (`-QtRoot <path>`, `-Config Release|Debug`, `-BuildDir build`) |
| `scripts/test.ps1` | Сборка и запуск `motor-cli-tests` |

Пример:

```powershell
.\scripts\build.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
.\scripts\test.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
```

Скрипты не требуют предварительного `vcvars64.bat`: при чистом каталоге CMake выбирает доступный Visual Studio generator. `test.ps1` добавляет `<QtRoot>\bin` в `PATH`; для ручного запуска `motor-cli.exe` добавьте `C:\Qt\6.12.0\msvc2022_64\bin` в `PATH` или используйте переносимую сборку (`BUILD-008`).

## 5. Кросс-сборка Windows x64 на Linux (используется в текущем окружении)

Инструменты устанавливаются локально (без root) в `/home/opencode/toolchain`:

- `llvm20` — clang 20, lld, `llvm-ar`, `llvm-rc` (clang 18 не проходит проверки STL из `xwin`);
- `xwin` — MSVC CRT и Windows SDK 10.0.22621 (`xwin --accept-license splat`);
- `qt-host` — Qt 6.12.0 `linux_gcc_64` (host-инструменты);
- `qt-win-tmp` — Qt 6.12.0 `win64_msvc2022_64` + `qtserialport` (распакованы вручную из архивов Qt);
- `cmake`, `tools/ninja`.

Команда (или `bash scripts/cross-build-win64.sh`):

```bash
TOOLCHAIN_ROOT=/home/opencode/toolchain \
cmake -S . -B build-win -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-windows-x64.cmake \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TRY_COMPILE_CONFIGURATION=Release \
  -DMOTOR_CLI_BUILD_TESTS=OFF \
  -DCMAKE_PREFIX_PATH=/home/opencode/toolchain/qt-win-tmp \
  -DQT_HOST_PATH=/home/opencode/toolchain/qt-host/6.12.0/gcc_64 \
  -DCMAKE_MAKE_PROGRAM=/home/opencode/toolchain/tools/ninja
cmake --build build-win -j2
```

Результат: `build-win/bin/motor-cli.exe` (PE32+). Важно: `CMAKE_TRY_COMPILE_CONFIGURATION=Release` обязателен, так как debug-библиотеки CRT (`msvcrtd.lib`) в `xwin` отсутствуют.

## 6. Сборка и тесты на Linux-хосте (для проверки логики)

```bash
bash scripts/test.sh
```

Скрипт настраивает `build-linux` с clang 18, Qt 6.12.0 `linux_gcc_64`, включает тесты, собирает и запускает `build-linux/motor-cli-tests` (81 проверка, включая PTY-интеграцию CLI). Для запуска бинарника вручную:

```bash
LD_LIBRARY_PATH=/home/opencode/toolchain/qt-host/6.12.0/gcc_64/lib \
  ./build-linux/bin/motor-cli version
```

Linux-сборка не является MVP-артефактом и используется только для тестирования; поле `platform` в `version` на Linux равно `linux-x64`.

## 7. Проверка результата

```powershell
.\build\bin\motor-cli.exe version
.\build\bin\motor-cli.exe --help
.\build\bin\motor-cli.exe commands --compact
```

Критерии:

- процесс запускается без графической сессии и не требует `QtWidgets`/`QtQuick`/QML;
- `version` и `commands` возвращают валидный JSON по `docs/JSON_API.md`;
- ошибки не приводят к падению/зависанию;
- зависимости времени выполнения (Qt DLL, CRT, ICU) собраны в переносимом каталоге.

## 8. Переносимая сборка (`BUILD-008`)

Скрипт `bash scripts/package-win64.sh` (можно задать `EXTRA_DLL_DIR`) собирает `dist/motor-cli-win64`:

- `motor-cli.exe`;
- `Qt6Core.dll`, `Qt6Network.dll`, `Qt6SerialPort.dll` (из Qt `bin`);
- `LICENSE`, `NOTICES.md`;
- при наличии — CRT/ICU DLL.

**Текущий блокер (`KI-011`):** в окружении отсутствуют `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`, `MSVCP140.dll`, `MSVCP140_1.dll`, `icuuc.dll`. Скрипт создаёт `MISSING_RUNTIME.txt` и завершается с ошибкой. Нужно добавить эти DLL из Visual C++ Redistributable / Qt и повторить упаковку на Windows.

Перед публикацией бинарной сборки проверить ограничения товарного знака (`docs/UPSTREAM.md`); не публиковать сборку как официальный VESC Tool.

## 9. Частые проблемы

- **Qt не найден:** проверить `CMAKE_PREFIX_PATH`, `QT_HOST_PATH` (при кросс-сборке) и разрядность x64.
- **`git apply` не находит патч:** убедиться, что `patches/upstream/` присутствуют и `git` доступен в `PATH`; CMake пересоздаёт `build/generated/upstream` при конфигурации.
- **Не собираются файлы upstream из-за GUI-зависимостей:** не включать GUI-файлы (`vescinterface.*`, `utility.*`, `pages/*`) в цель; расширять патчи только в `patches/upstream/` с документированием.
- **`msvcrtd.lib` не найден при кросс-сборке:** использовать `-DCMAKE_TRY_COMPILE_CONFIGURATION=Release`.
- **`cl: error D8021` с `-Wno-*` или `-Wl,...`:** использован GCC/Clang-флаг при сборке MSVC; флаги в `CMakeLists.txt` обёрнуты в `NOT MSVC` (см. `D-020`).
- **PowerShell-скрипт прерывается на предупреждении нативного инструмента:** обновить скрипты (в `scripts/build.ps1`/`test.ps1` предупреждения stderr не считаются ошибкой, проверяется `$LASTEXITCODE`).
- **Отсутствуют DLL при запуске `.exe`:** использовать переносимую сборку или добавить каталог Qt `bin` в `PATH`; на чистой Windows также нужны VC++ Redistributable и ICU DLL (см. `KI-011`).

## 10. Связанные документы и задачи

- `docs/UPSTREAM.md` — подмодуль, патчи и закреплённый коммит.
- `docs/ARCHITECTURE.md` — интеграция с upstream и состав модулей.
- `docs/TESTING.md` — автоматические тесты и матрица проверок.
- `.ai/TASKS.md` — `SRC-*`, `ARCH-*`, `BUILD-*`.
