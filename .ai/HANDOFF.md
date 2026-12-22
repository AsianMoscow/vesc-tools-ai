# HANDOFF — передача работы следующему агенту

> DIAG-013/014 завершены на dev: оба канала ADC проверены на Windows. 2026-12-22 на контроллере настроены газ ADC1 (0.9–2.62 В), тормоз ADC2 (`Current No Reverse Brake ADC2`, инверсия), регенерация -2 А с отсечкой 66/67 В, `l_watt_max=2000` Вт, `ramp_time_pos=3` с общий для газа и тормоза, `l_current_min=-85` А. Все записи — с backup и проверкой; ходовые испытания не проводились. Далее TEST-005.

> 2026-12-22, dev: TEST-005 в работе, 4 blocked. USB diagnostics и BEFORE проверены. Далее сверить температуру мотора с VESC Tool и уточнить наличие датчика. Ниже состояние на 19 декабря.
> Проект: `vesc-tools-ai`. Репозиторий: `https://github.com/AsianMoscow/vesc-tools-ai` (публичный).
> Рабочая ветка: `dev`. Стабильная ветка: `main`.

## 1. Где мы остановились

- MVP реализован: подмодуль upstream закреплён, CLI `motor-cli` (20 команд, JSON/JSONL), адаптер, конфигурация с backup/restore/diff/журналом, диагностика и `monitor`, тесты, схемы, скрипты и документация.
- Добавлена локальная офлайн Git-история конфигурации: `HistoryService`, 10 команд `history`, ветки `device/<uuid>/<section>`, обязательные `BEFORE`/`AFTER`-коммиты для каждого запроса к контроллеру, подробные русские сообщения, `EXTERNAL_CHANGE`, `history restore`. Требуется `git` в `PATH`.
- Задачи: **done — 123**, **todo — 0**, **blocked — 5** (`CONN-009`, `CONF-003`, `TEST-005`, `TEST-010`, `TEST-016`), всего 128.
- Проверено на Linux-хосте: `scripts/test.sh` → **186 проверок, 0 ошибок** (2026-12-19), включая PTY-интеграцию реального CLI, Git-историю, схемы аргументов и negative-сценарии. Кросс-собран `build-win/bin/motor-cli.exe` (Windows x64 PE).
- Проверено на Windows 11 (2026-12-19): нативная сборка MSVC 14.44 (Build Tools 2022, SDK 10.0.26100) + Qt 6.12.0 `msvc2022_64` с Qt Serial Port; `scripts/build.ps1` и `scripts/test.ps1` работают, `motor-cli-tests.exe` — **125 проверок, 0 ошибок** (включая 40 кроссплатформенных проверок Git-истории); Ninja-сборка и `ctest` проходят; `motor-cli.exe version/commands` возвращают валидный JSON. Закрыты `BUILD-010`, `KI-015`, `BUILD-008`, `KI-011`, `TEST-015`. `scripts/package-win64.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` собирает `dist/motor-cli-win64` (exe, 3 Qt DLL, 4 CRT DLL, `icuuc.dll`, `LICENSE`, `NOTICES.md`); запуск с `PATH=C:\Windows\System32;C:\Windows` проверен (`version`/`commands`/`schema` — валидный JSON, код 0).
- `BUILD-011`/`D-022` (2026-12-19): каталог сборки самодостаточен по DLL — Qt DLL копируются CMake post-build рядом с `motor-cli.exe` и `motor-cli-tests.exe`, CRT/ICU добавляет `scripts/build.ps1` (общий `scripts/runtime-dlls.ps1`); `ctest --test-dir build -C Release --output-on-failure` и `build\bin\Release\motor-cli.exe` работают без Qt `bin` в `PATH`.
- На физическом оборудовании ничего не проверялось. Владелец подтвердил 2026-12-19, что возможности подключить оборудование сейчас нет; hardware-задачи остаются `blocked` до появления доступа.

## 2. Окружение текущего сервера

- Локальный инструментарий (без root) в `/home/opencode/toolchain`: `llvm` (clang 18), `llvm20` (clang 20, нужен для Windows STL), `xwin` (Windows SDK 10.0.22621 + CRT), `qt-host` (Qt 6.12.0 linux_gcc_64 + qtserialport), `qt-win-tmp` (Qt 6.12.0 win64_msvc2022_64 + qtserialport), `cmake`, `tools/ninja`, `sysroot` (libstdc++-13-dev для clang 18).
- Репозиторий перенесён в `/opt/projects/vesc-tools-ai` (владелец `opencode`); резервная исходная копия — `/opt/projects/vesc-tools-ai.root-orig` (не трогать).
- Если окружение недоступно, следуйте `docs/BUILD.md`.
- На Windows-хосте установлено: Git 2.55 (в `PATH`), VS Build Tools 2022 (MSVC 14.44.35207, Windows SDK 10.0.26100), CMake 4.4.4, Ninja 1.13.2, Qt 6.12.0 `msvc2022_64` + Qt Serial Port в `C:\Qt\6.12.0\msvc2022_64`. Лишние Qt 6.12.1 `mingw_64`, Qt Creator и MinGW удалены.

## 3. Как проверить

```bash
cd /opt/projects/vesc-tools-ai
git status
git log --oneline -5
bash scripts/test.sh                    # Linux: сборка + 186 проверок
# опционально, кросс-сборка exe:
bash scripts/cross-build-win64.sh       # build-win/bin/motor-cli.exe
```

```powershell
# Windows (PowerShell; Qt bin для тестов добавляется test.ps1 автоматически)
.\scripts\build.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
.\scripts\test.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
.\scripts\package-win64.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
# либо из Developer PowerShell for VS с Ninja:
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:/Qt/6.12.0/msvc2022_64" -DMOTOR_CLI_BUILD_TESTS=ON
cmake --build build
$env:Path = "C:\Qt\6.12.0\msvc2022_64\bin;$env:Path"; ctest --test-dir build --output-on-failure
```

## 4. Ближайшие шаги

1. На реальном контроллере с соблюдением `docs/SAFETY.md`: `TEST-005`, `TEST-010`, `TEST-016`, `CONN-009`, `CONF-003` по `docs/TESTING.md`; закрыть `KI-012`/`KI-014`/`KI-017`. Для `TEST-016` проверить `history snapshot/log/verify/export` и `history restore --dry-run`; `--apply` — только с явного разрешения владельца.
2. Без оборудования новых открытых задач нет; все оставшиеся задачи заблокированы отсутствием контроллера/CAN-стенда. При изменениях контракта обновлять `Schema::argumentsFor()` и перегенерировать `schemas/`.
3. При публикации бинарной сборки проверить ограничения товарного знака (`docs/UPSTREAM.md`) и не публиковать её как официальный VESC Tool.

## 5. Важные ограничения (не нарушать)

- Не выдумывать протокол, параметры, диапазоны и поведение прошивки — только upstream, XML-метаданные и проверенные тесты.
- Не менять `upstream/vesc_tool`; все отклонения — только патчи в `patches/upstream/` с документированием в `docs/UPSTREAM.md` и `.ai/DECISIONS.md`.
- Запись в контроллер — только `--apply`; AI-агент применяет изменения только с явного разрешения владельца в текущей задаче. При `TIMEOUT`/`CONNECTION_FAILED` на записи автоповтор запрещён.
- Не реализовывать функции вне MVP (GUI, управление мотором, прошивки, LispBM, BMS, Bluetooth, MCP, встроенный AI).
- Не коммитить `build-*`, `dist`, runtime-копии/журналы, секреты и локальный репозиторий истории. Работать в `dev`, обновлять `.ai/*` и документацию, коммитить и пушить в `origin/dev`.
- Обязательные Git-коммиты истории (`BEFORE`/`AFTER`) и подробные сообщения — правила в `AGENTS.md` (раздел 12), `docs/GIT_HISTORY.md`, `docs/COMMIT_FORMAT.md`; не отключать историю.
