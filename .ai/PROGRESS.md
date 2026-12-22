## 2026-12-22 — актуализация документации, атомарные задачи и публикация

**Задачи:** AI-101…AI-122 — done; TEST-205, TEST-208 — подтверждены ранее в TEST-005 и отмечены done в атомарных карточках.

**Что сделано:**
- Сверены `.ai/TASKS.md`, `.ai/CONTEXT.md`, `.ai/HANDOFF.md`, `.ai/KNOWN_ISSUES.md` с фактическим состоянием; устранены устаревшие блоки о недоступности контроллера и отсутствии кода.
- Создан англоязычный `README.md`, русская версия перенесена в `README.ru.md`, добавлены взаимные ссылки; оба README актуализированы (30 команд, 188 проверок, аппаратные проверки на 75/100 V2 FW 6.06).
- Созданы 108 атомарных YAML-карточек в `.ai/tasks/` и индекс `.ai/tasks/INDEX.md` (24 done, 84 todo).
- Созданы чек-листы `.ai/checklists/HARDWARE.md`, `CAN.md`, `CUSTOM_CONFIG.md`, `HISTORY.md`, `VESC_COMPARISON.md`.
- Созданы промпты `.ai/prompts/START.md`, `EXECUTE_TASK.md`, `VERIFY_TASK.md`, `HANDOFF.md`.
- Обновлены `.ai/TASKS.md` (238 задач с учётом атомарных), `.ai/CONTEXT.md`, `.ai/HANDOFF.md`, `.ai/KNOWN_ISSUES.md` (KI-006/012/014/017), `.ai/DECISIONS.md` (D-023).
- Обновлены счётчики проверок в `docs/BUILD.md`.

**Как проверено:**
- Linux: `bash scripts/test.sh` → сборка успешна, `checks=188 failures=0` (базовый коммит `8e06dba`).
- Проверены относительные ссылки в `README.md` и `README.ru.md`; валидность YAML-карточек (108 файлов); отсутствие секретов и артефактов сборки в Git.
- Изменения закоммичены в `dev`, перенесены в `main` и опубликованы в `origin/dev` и `origin/main` (по явному разрешению владельца).

**Что не сделано / блокеры:**
- Открытые атомарные задачи (`DIAG-*`, `TEST-*`, `CONN-*`, `CONF-*`) требуют последующего выполнения; большинство — с контроллером, VESC Tool, CAN-стендом или custom-прошивкой.
- Запись в контроллер в этой сессии не выполнялась.

**Следующий шаг:** `DIAG-101` (источник температуры в upstream) или `CONN-101` (CAN discovery в upstream) по `.ai/tasks/INDEX.md`.

---

# PROGRESS — журнал выполненных работ

## 2026-12-22 — настройка газа, тормоза и ограничений на 75/100 V2 (FW 6.06)

**Задачи:** статусы не изменены (done 125, in_progress TEST-005, blocked 4); выполнены изменения конфигурации контроллера по запросам владельца с резервными копиями, контрольным чтением и BEFORE/AFTER-коммитами локальной истории.

**Что сделано:**
- `motor l_watt_max`: 1500000 → 2000 Вт (`limit-20261222-04`, backup `20261222T111503Z-...json`).
- Калибровка газа ADC1 после замены ручки: `app app_adc_conf.voltage_start=0.9`, `voltage_end=2.62`; измерены покой 0.84–0.85 В и полный газ ~2.64 В. На время измерений `ctrl_type` временно переводился в `Off`, затем восстановлен `Current` (`throttle-20261222-06`).
- Плавность: `app app_adc_conf.ramp_time_pos` 0.3 → 0.6 с (`smooth-20261222-05`), затем 0.6 → 3.0 с (`ramp-20261222-11`, backup `20261222T114947Z-...json`); `ramp_time_neg=0.1` с. Параметр общий для нарастания газа и торможения; владелец уведомлён и подтвердил 3 с.
- Регенерация: `motor l_in_current_min` -12 → -2 А (`regen-20261222-08`, backup `20261222T113643Z-...json`) по подтверждённым владельцем возможностям BMS (заряд до 2 А, макс. напряжение 67 В); `l_battery_regen_cut_start=66`, `l_battery_regen_cut_end=67` В (выбрано с запасом 1 В до 67 В).
- Тормоз ADC2 (концевик): `app app_adc_conf.ctrl_type=Current No Reverse Brake ADC2`, `voltage2_inverted=true` при сохранённых `voltage2_start=0.9`, `voltage2_end=3.0` (`brake-20261222-10`, backup `20261222T114345Z-...json`/`114347Z-...json`); ADC2 в покое ~3.40 В, при нажатии ~0.016–0.020 В.
- Тормозной ток двигателя: `motor l_current_min` -60 → -85 А (`brake-20261222-12`, backup `20261222T115259Z-...json`); регенерация в батарею по-прежнему ограничена -2 А.

**Как проверено:**
- После записей: `config get` подтверждает `ramp_time_pos=3.0`, `l_current_min=-85` и остальные значения; `config set` вернул `verified=true`, созданы auto-backup и BEFORE/AFTER-коммиты истории.
- `status` в покое: ADC1 ~0.845 В, ADC2 ~3.40 В, ERPM=0, моторный и входной ток=0, `FAULT_CODE_NONE`, напряжение батареи ~63.1 В.
- `ctest --test-dir build -C Release --output-on-failure` — 1/1 passed (ранее 125 проверок).

**Что не сделано:** ходовые и нагрузочные испытания газа и тормоза не проводились; проверка датчика температуры мотора и полный сценарий `TEST-016` остаются открытыми.

## 2026-12-22 — DIAG-014

DeviceSession, App, Schema, schemas/status.json, CLI.md и JSON_API.md: общий запрос напряжений ADC1/ADC2. test_main.cpp проверяет оба канала. Windows Release, CTest 1/1; на 75_100_V2 FW 6.06 monitor подтвердил переход ADC2 от высокого уровня к низкому при замыкании концевика. Запись и испытание торможения не выполнялись: неизвестны пределы батареи и BMS.

## 2026-12-22 — DIAG-013

DeviceSession, App, Schema, schemas/status.json, CLI.md и JSON_API.md: напряжение ADC1 через upstream `getDecodedAdc` по явному запросу. В test_main.cpp проверено различение каналов и нормированной команды. Windows Release, CTest 1/1; на 75_100_V2 FW 6.06 проверены status и monitor, возврат сигнала и чтение после записи. Проверку тяги под нагрузкой не проводили. Конфигурации и история устройства остаются локальными.

## 2026-12-22 — TEST-005

Windows, USB, 75_100_V2 FW 6.06: diagnostics успешна, FAULT_CODE_NONE. history log и verify подтвердили BEFORE и контрольные суммы motor/app. CTest 1/1. Записи в контроллер не было. Обновлены TASKS, CONTEXT, HANDOFF, KNOWN_ISSUES и PROGRESS. Остались сверка температуры мотора и полный сценарий TEST-016.

Журнал ведётся в обратном хронологическом порядке (новые записи — сверху). Каждая запись должна позволять восстановить, что было сделано, чем подтверждено и что осталось.

---

## 2026-12-19 — Синхронизация с origin/dev, Linux-прогон 186 проверок и блокировка hardware-задач

**Задачи:** статусы не изменены: done 123, todo 0, blocked 5 (всего 128).

**Что сделано:**
- Выполнен `git pull --ff-only origin dev`: `5b6937f..98d5aec` (документация Windows-сборки, runtime DLL, актуализация состояния).
- Владелец подтвердил 2026-12-19, что возможности подключить оборудование сейчас нет; все 5 открытых задач (`CONN-009`, `CONF-003`, `TEST-005`, `TEST-010`, `TEST-016`) остаются `blocked` до появления физического контроллера/CAN-стенда.
- Обновлены `.ai/CONTEXT.md`, `.ai/HANDOFF.md`, `.ai/KNOWN_ISSUES.md`, `.ai/TASKS.md`, фактические результаты Linux-прогона отражены в `docs/BUILD.md` и `docs/TESTING.md`; hardware-блокеры `KI-012`/`KI-014`/`KI-017` дополнены подтверждением владельца.

**Как проверено:**
- `bash scripts/test.sh` (Linux): сборка успешна, `checks=186 failures=0` (включая 40 кроссплатформенных проверок Git-истории и 61 POSIX PTY-проверку).
- Ранее на Windows-хосте (2026-12-19): `motor-cli-tests.exe` — 125 проверок, 0 ошибок; переносимая сборка проверена с урезанным `PATH`.
- `git diff --check` — замечаний нет.

**Что не сделано:** `TEST-005`, `TEST-010`, `TEST-016`, `CONN-009`, `CONF-003` — требуют физического контроллера/CAN-стенда; новых задач, выполнимых без оборудования, нет.

---

## 2026-12-19 — BUILD-011: самодостаточный каталог Windows-сборки по DLL

**Задачи:** `BUILD-011` — выполнена. Итого: done 123, todo 0, blocked 5 (всего 128).

**Что сделано:**
- `CMakeLists.txt`: на `WIN32` post-build команда копирует `Qt6Core`/`Qt6Network`/`Qt6SerialPort` (актуальный вариант конфигурации через `$<TARGET_FILE:...>`) рядом с `motor-cli.exe` и `motor-cli-tests.exe`.
- Добавлен `scripts/runtime-dlls.ps1` (поиск каталога VC++ CRT/DebugCRT, копирование CRT и `icuuc.dll`); используется в `scripts/build.ps1` и `scripts/package-win64.ps1`.
- `scripts/build.ps1`: добавлен `-ExtraDllDir`, после сборки копирует CRT/ICU DLL в каталоги exe и тестов, проверяет наличие; добавлена проверка наличия `cmake` в `PATH`. `scripts/test.ps1` пробрасывает `-ExtraDllDir`.
- Обновлены `docs/BUILD.md` (раздел 4, статус, частые проблемы), `.ai/*`; добавлено решение `D-022`.

**Как проверено:**
- `scripts\build.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` — код 0; в `build/bin/Release` и `build/Release` лежат 8 DLL: `Qt6Core/Network/SerialPort.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`, `MSVCP140.dll`, `MSVCP140_1.dll`, `icuuc.dll`.
- В консоли с `PATH` без Qt: `ctest --test-dir build -C Release --output-on-failure` — 1/1 passed; `build\bin\Release\motor-cli.exe version --compact` — код 0, валидный JSON (`windows-x64`).
- `scripts\test.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` — код 0, `ctest` 1/1 passed (125 проверок).
- `scripts\package-win64.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` — код 0, в `dist/motor-cli-win64` 11 файлов (общий helper не изменил состав).

**Что не сделано:** `TEST-005`, `TEST-010`, `TEST-016`, `CONN-009`, `CONF-003` — требуют физического контроллера/CAN-стенда; Linux-прогон на момент записи не выполнялся (выполнен 2026-12-19: 186 проверок, 0 ошибок — см. запись выше).

---

## 2026-12-19 — BUILD-008 и TEST-015: переносимая Windows-сборка и Git-история на Windows-хосте

**Задачи:** `BUILD-008`, `TEST-015` — выполнены; закрыт `KI-011`; `KI-017` переведён в `blocked` (Windows-часть проверена, оборудование — нет); добавлена `TEST-016` (`blocked`, `KI-012`/`KI-017`). Итого: done 122, todo 0, blocked 5 (всего 127).

**Что сделано:**
- Добавлен `scripts/package-win64.ps1`: находит `motor-cli.exe` в VS/Ninja-каталоге, очищает `dist/motor-cli-win64`, копирует exe, `LICENSE`, `NOTICES.md`, Qt DLL из `<QtRoot>/bin`, VC++ CRT из каталога Redistributable, `icuuc.dll` из `ExtraDllDir`/`System32`; при нехватке DLL пишет `MISSING_RUNTIME.txt` и завершается с ошибкой. `scripts/package-win64.sh` синхронизирован (`NOTICES.md`, тот же список DLL).
- В `tests/test_main.cpp` добавлены кроссплатформенные проверки (`testHistoryWindowsHost`): `HistoryService` на реальном `git` (`init`, локальная идентичность, BEFORE/AFTER-снимки, ветки, подробное сообщение, `lastSnapshot`/`lastRequest`, `branches`/`devices`, `log/show/diff/verify/export`), offline-команды CLI `history init/devices/branches/log/show/diff/verify/export` с `--history-dir`, ошибка `INTERNAL_ERROR`/`GIT_NOT_FOUND` без `git` в `PATH`, неизменность глобального git-конфига.
- Обновлены `docs/BUILD.md`, `docs/TESTING.md`, `docs/GIT_HISTORY.md`, `docs/ARCHITECTURE.md`, `.ai/*`; добавлено решение `D-021`.

**Как проверено:**
- `scripts\build.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` — код выхода 0.
- `scripts\test.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` — код выхода 0, `ctest` 1/1 passed, `motor-cli-tests.exe`: `checks=125 failures=0` (было 85, добавлено 40 проверок истории).
- `scripts/package-win64.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` — код выхода 0; в `dist/motor-cli-win64` 11 файлов: `motor-cli.exe`, `Qt6Core/Network/SerialPort.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`, `MSVCP140.dll`, `MSVCP140_1.dll`, `icuuc.dll`, `LICENSE`, `NOTICES.md`, без `MISSING_RUNTIME.txt`.
- Запуск `dist/motor-cli-win64/motor-cli.exe` с `PATH=C:\Windows\System32;C:\Windows` (без Qt/VS): `version --compact`, `commands --compact`, `schema version --compact` — код 0 и валидный JSON; `--help` — код 0.

**Что не сделано:** `TEST-005`, `TEST-010`, `TEST-016`, `CONN-009`, `CONF-003` — требуют физического контроллера/CAN-стенда (`KI-012`, `KI-014`, `KI-017`). Linux-прогон на момент записи не выполнялся (выполнен 2026-12-19: 186 проверок, 0 ошибок — см. запись выше).

---

## 2026-12-19 — BUILD-010: нативная Windows-сборка MSVC и PowerShell-скрипты

**Задачи:** `BUILD-010` — выполнена; закрыта `KI-015`. Итого: done 120, todo 0, blocked 6 (всего 126).

**Что сделано:**
- Установлено Windows-окружение: Git 2.55.0 (уже в `PATH`), Visual Studio Build Tools 2022 17.14 (MSVC 14.44.35207, Windows SDK 10.0.26100), CMake 4.4.4, Ninja 1.13.2, Qt 6.12.0 `msvc2022_64` с Qt Serial Port (`C:\Qt\6.12.0\msvc2022_64`); ошибочно установленные Qt 6.12.1 `mingw_64`, Qt Creator и MinGW удалены через `MaintenanceTool`.
- `CMakeLists.txt`: GCC/Clang-флаги `-Wno-deprecated-declarations -Wno-unused-parameter` применяются только при `NOT MSVC`; `-Wl,/subsystem:console` — только при `WIN32 AND NOT MSVC`.
- `scripts/build.ps1`, `scripts/test.ps1`: предупреждения нативных инструментов в stderr больше не прерывают сборку (`$ErrorActionPreference = "Continue"` перед вызовами, проверка `$LASTEXITCODE`); `test.ps1` добавляет `<QtRoot>\bin` в `PATH` для запуска тестов.
- Обновлены `docs/BUILD.md`, `docs/TESTING.md`, `docs/ARCHITECTURE.md`, `.ai/*`; добавлено решение `D-020`.

**Как проверено:**
- `scripts\build.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` (Windows PowerShell 5.1, генератор Visual Studio 18 2026) — код выхода 0, артефакт `build/bin/Release/motor-cli.exe`.
- `scripts\test.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` — код выхода 0, `ctest`: 1/1 passed; `motor-cli-tests.exe` — `checks=85 failures=0`.
- Ninja-сборка из окружения `vcvars64.bat` (`build-ninja`, Release) — успешна; `ctest` с Qt `bin` в `PATH` — 1/1 passed; `motor-cli.exe version --compact` и `commands --compact` возвращают валидный JSON (`platform: windows-x64`).

**Что не сделано:** `BUILD-008` (переносимая упаковка с runtime DLL), `CONN-009`, `CONF-003`, `TEST-005`, `TEST-010`, `TEST-015` — по-прежнему требуют упаковки DLL и/или физического контроллера.

---

## 2026-12-18 — AI-003, negative-тесты и приёмочный сценарий AI-агента

**Задачи:** `AI-003`, `TEST-011` — выполнены; расширены negative-тесты (`PROTOCOL_ERROR`, `VERIFICATION_FAILED` через CLI/fake-транспорт, `WRITE_FAILED` в `DeviceSession`). Итого: done 119, todo 0, blocked 6.

**Что сделано:**
- `src/core/Schema.{h,cpp}`: `Schema::argumentsFor()` и вставка объекта `arguments` в схемы всех команд; описаны позиционные аргументы, опции, обязательные опции и варианты (`config set`, `history log`).
- `src/upstream_adapter/DeviceSession.cpp`: non-OK ACK записи конфигурации маппится в `WRITE_FAILED` (код 9) без автоповтора.
- `tests/test_main.cpp`: `FakeFaultCorruptMcConfig`/`FakeFaultIgnoreMcWrite`; проверки `arguments` всех схем, CLI `PROTOCOL_ERROR` (код 6) и `VERIFICATION_FAILED` (код 10), unit-проверка `WRITE_FAILED` (код 9). Итог: **146 проверок, 0 ошибок**.
- Перегенерированы все `schemas/*.json`; обновлены `docs/CLI.md`, `docs/JSON_API.md`, `docs/AI_GUIDE.md`, `docs/TESTING.md`, `schemas/README.md`, `.ai/*`; добавлено решение `D-019`, закрыт `KI-016`.

**Как проверено:** `bash scripts/test.sh` (Linux) — 146 проверок, 0 ошибок; команда `motor-cli schema config set --compact` содержит `arguments`; кросс-сборка Windows x64 (`scripts/cross-build-win64.sh`) успешна, `build-win/bin/motor-cli.exe` — PE32+ (3.4 MB). Приёмочный сценарий `TEST-011` выполнен на PTY-fake по `docs/AI_GUIDE.md`/`examples/` (без физического контроллера).

**Что не сделано:** `BUILD-008`, `CONN-009`, `CONF-003`, `TEST-005`, `TEST-010`, `TEST-015` — блокеры требуют Windows-хоста с DLL/git и/или физического контроллера.

---

## 2026-12-18 — Локальная Git-история конфигурации

**Задачи:** `ARCH-007`, `ARCH-008`, `BUILD-009`, `CLI-010`, `CLI-011`, `CONF-013`…`CONF-016`, `WRITE-012`…`WRITE-015`, `AI-011`…`AI-013`, `TEST-012`…`TEST-014` — выполнены; `TEST-015` — blocked (`KI-017`). Итого: done 117, todo 2, blocked 6 (всего 125).

**Что сделано:**

- Добавлен `src/history/HistoryService.{h,cpp}`: офлайн-репозиторий Git через `QProcess` и plumbing (`hash-object`, временный индекс, `write-tree`, `commit-tree`, `update-ref`), ветки `device/<uuid>/<section>`, снимки `config.xml`/`config.json`/`device.json`/`request.json`/`checksums.json` (SHA-256), подробные русские сообщения коммитов.
- Интегрировано в `src/cli/App.cpp`: обязательные `BEFORE`-коммиты для `config *`, `info`, `status`, `faults`, `diagnostics`, `monitor`, `history snapshot`; `AFTER`-коммиты после успешного `--apply`; группировка по `request_id`; `EXTERNAL_CHANGE`; 10 команд `history` (init/snapshot/devices/branches/log/show/diff/restore/verify/export); опции `--history-dir`, `--request-id`, `--request-text`, `--reason`; `history` в JSON-ответе изменяющих команд.
- Добавлены схемы `schemas/history_*.json` (10 файлов) и ветка `Schema::get()` для `history *`; обновлены `docs/GIT_HISTORY.md`, `docs/COMMIT_FORMAT.md`, `examples/history.md`, `examples/rollback.md`, `docs/CLI.md`, `docs/JSON_API.md`, `docs/SAFETY.md`, `docs/AI_GUIDE.md`, `docs/ARCHITECTURE.md`, `docs/TESTING.md`, `docs/PROJECT.md`, `docs/BUILD.md`, `schemas/README.md`, `AGENTS.md`.
- Тесты расширены до **100 проверок, 0 ошибок**: BEFORE/AFTER-коммиты, ветки, подробное сообщение, `history log/diff/verify/export`, `history restore` dry-run, обязательный снимок диагностической команды, схема `history log`.

**Как проверено:** Linux-сборка и `LD_LIBRARY_PATH=... ./build-linux/motor-cli-tests` → `checks=100 failures=0`; сгенерированы 10 схем `history_*`; подготовлена кросс-сборка Windows с новым модулем.

**Что не сделано / заблокировано:** `TEST-015` — проверка истории на Windows и реальном контроллере (`KI-017`); `AI-003`, `TEST-011`, а также прежние блокеры `BUILD-008`, `CONN-009`, `CONF-003`, `TEST-005`, `TEST-010` остаются открытыми.

---

## 2026-12-18 — Подключение upstream, MVP CLI, сборка и автоматические тесты

**Задачи:** `SRC-001`…`SRC-008`, `ARCH-001`…`ARCH-006`, `BUILD-001`…`BUILD-007` — выполнены; `CLI-001`…`CLI-009`, `CONN-001`…`CONN-008`, `CONN-010`, `DIAG-001`…`DIAG-012`, `CONF-001`, `CONF-002`, `CONF-004`…`CONF-012`, `WRITE-001`…`WRITE-011`, `AI-001`, `AI-002`, `AI-004`…`AI-010`, `TEST-001`…`TEST-004`, `TEST-006`…`TEST-009` — выполнены. `BUILD-008`, `CONN-009`, `CONF-003`, `TEST-005`, `TEST-010` — blocked; `AI-003`, `TEST-011` — todo. Итого: done 98, todo 2, blocked 5.

**Что сделано:**

- Установлено локальное сборочное окружение (без root): clang 18/20, lld, CMake 3.31.6, Ninja, Qt 6.12.0 host `linux_gcc_64` + `qtserialport`, Qt 6.12.0 `win64_msvc2022_64` + `qtserialport`, `xwin` с Windows SDK 10.0.22621 и MSVC CRT.
- `upstream/vesc_tool` добавлен как подмодуль и закреплён на коммите `7bd5d0e7377a0db66b9ac73acc1580681d564a3f` (VESC Tool 8.00); подмодуль не редактировался.
- Созданы `CMakeLists.txt`, `cmake/toolchain-windows-x64.cmake`, патчи `patches/upstream/0001-...patch` и `0002-...patch` (применяются CMake к копии исходников), `shim/utility.h`.
- Реализованы `src/main.cpp`, `src/core/{Error,Json,Schema}`, `src/transport/{Transport,SerialTransport}`, `src/upstream_adapter/{DeviceSession,UpstreamShims}`, `src/configuration/ConfigService`, `src/cli/App`: 20 команд контракта (`version`, `help`, `commands`, `capabilities`, `schema`, `ports`, `scan`, `info`, `can scan`, `status`, `faults`, `diagnostics`, `monitor`, `config get/list/describe/set/backup/diff/restore`), JSON-конверты и коды выхода, `--compact`, `--fields`, `--output`, `--dry-run`/`--apply`, строгая валидация, auto-backup с SHA-256, контрольное чтение, журнал `changes.jsonl`, монитор JSONL, CAN forwarding/scan.
- Созданы `scripts/build.sh`, `test.sh`, `cross-build-win64.sh`, `build.ps1`, `test.ps1`, `package-win64.sh`; сгенерированы 20 JSON Schema в `schemas/` + `schemas/README.md`.
- Обновлены `docs/UPSTREAM.md`, `docs/ARCHITECTURE.md`, `docs/BUILD.md`, `docs/PROTOCOL.md`, `docs/JSON_API.md`, `docs/CONFIGURATION.md`, `docs/TESTING.md`; добавлены `docs/AI_GUIDE.md`, `examples/*`.
- Зафиксированы решения `D-013`…`D-017` и известные проблемы `KI-001`…`KI-016`.

**Как проверено:**

- Linux-сборка (`scripts/test.sh`, clang 18 + Qt 6.12.0 host): успешно; `motor-cli-tests` — **85 проверок, 0 ошибок** (JSON/схемы, валидация/XML, backup/SHA, fake-протокол, таймаут, обрыв при ожидании/записи, PTY-интеграция реального CLI: status/info/config get/list/set dry-run+apply/backup/diff/restore/monitor/missing params-file).
- Кросс-сборка Windows x64 (clang 20 + lld + xwin + Qt 6.12.0 win64 + host Qt): успешно; `build-win/bin/motor-cli.exe` — PE32+ (~3.0 MB).
- Офлайн-дым CLI: `version`, `commands`, `schema`, ошибки аргументов/секций, `ports`; вывод — валидный JSON, коды выхода соответствуют контракту.
- Упаковка `scripts/package-win64.sh`: создан `dist/motor-cli-win64` с exe, LICENSE, NOTICES, Qt6Core/Network/SerialPort DLL; зафиксирована нехватка runtime DLL (`KI-011`).

**Что не сделано / заблокировано:**

- `BUILD-008`: переносимая сборка не завершена — отсутствуют `icuuc.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`, `MSVCP140.dll`, `MSVCP140_1.dll` (`KI-011`).
- `TEST-005`, `TEST-010`, `CONN-009`, `CONF-003`: нет физического контроллера/CAN-стенда и Windows-хоста для запуска `.exe` (`KI-012`, `KI-014`).
- `AI-003`: отдельная JSON Schema аргументов CLI не выделена (`KI-016`); `TEST-011`: приёмочный сценарий через AI-агента не выполнялся.
- Нативная Windows-сборка PowerShell-скриптами не проверялась (`KI-015`); restore нескольких секций не атомарен (`KI-013`).

---

## 2026-12-18 — Первичная публикация репозитория и документации

**Задачи:** `INIT-001`…`INIT-008` — выполнены.

**Что сделано:**

- Проведено планирование: определены цель, интерфейс (CLI + JSON), функции MVP (диагностика + настройка), структура документации, правила AI-агентов, Git-процесс.
- Создан публичный репозиторий `https://github.com/AsianMoscow/vesc-tools-ai`.
- Инициализирован Git, созданы ветки `main` (стабильная) и `dev` (рабочая, ветка по умолчанию).
- Созданы файлы: `README.md`, `AGENTS.md`, `.gitignore`, `LICENSE` (GNU GPL v3).
- Созданы документы: `docs/PROJECT.md`, `docs/ARCHITECTURE.md`, `docs/UPSTREAM.md`, `docs/PROTOCOL.md`, `docs/CLI.md`, `docs/JSON_API.md`, `docs/CONFIGURATION.md`, `docs/SAFETY.md`, `docs/BUILD.md`, `docs/TESTING.md`, `docs/ROADMAP.md`.
- Созданы файлы памяти агентов: `.ai/CONTEXT.md`, `.ai/TASKS.md`, `.ai/PROGRESS.md`, `.ai/DECISIONS.md`, `.ai/KNOWN_ISSUES.md`, `.ai/HANDOFF.md`.
- Записаны все 105 задач в 11 группах; 8 задач `INIT-*` отмечены выполненными.

**Как проверено:**

- Проверена доступность upstream `https://github.com/vedderb/vesc_tool.git` через `git ls-remote` (на момент планирования `HEAD` = `7bd5d0e7377a0db66b9ac73acc1580681d564a3f`, не закреплён).
- Проверено наличие файлов и согласованность перекрёстных ссылок; количество задач в `.ai/TASKS.md` сверено с планом.
- Проверено, что в репозитории нет исходного кода upstream, артефактов сборки и секретов.

**Что не сделано (по согласованному объёму первого push):**

- Исходники VESC Tool не скачаны, подмодуль не добавлен (`SRC-001`…`SRC-008` — `todo`).
- Сборочное окружение не проверялось, кода и тестов нет (`ARCH-*`, `BUILD-*`, `CLI-*` и далее — `todo`).
- Проверки на оборудовании не выполнялись.

**Следующий шаг:** `SRC-001` на сервере разработки. Подробнее — `.ai/HANDOFF.md`.

---

## Шаблон записи для следующих сессий

```markdown
## YYYY-MM-DD — Краткое название

**Задачи:** ID1, ID2 — статус.

**Что сделано:**
- ...

**Изменённые файлы:**
- ...

**Как проверено:**
- Команды/тесты и результат; для оборудования — модель, прошивка, условия.

**Что не сделано / блокеры:**
- ...

**Следующий шаг:** ...
```
