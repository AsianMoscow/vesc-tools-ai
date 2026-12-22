# CONTEXT — актуальное состояние проекта

> DIAG-013/014 завершены 2026-12-22: `status` и `monitor` поддерживают `--fields adc1_v,adc2_v`. 125/130 выполнено.

> 2026-12-22: на 75/100 V2 (FW 6.06) настроены газ ADC1 (0.9–2.62 В), тормоз ADC2 (`Current No Reverse Brake ADC2`, инверсия), `l_watt_max=2000` Вт, `l_in_current_min=-2` А, `l_battery_regen_cut_start=66`/`end=67` В, `ramp_time_pos=3` с, `l_current_min=-85` А. Ходовые испытания не проводились.

> 2026-12-22: dev, TEST-005 в работе, 4 blocked. USB diagnostics прошла; далее проверить датчик мотора. Ниже сводка на 19 декабря.

## 1. Кратко

| Параметр | Значение |
|---|---|
| Проект | `vesc-tools-ai` — консольная надстройка над VESC Tool для AI-агентов |
| Рабочее имя бинарника | `motor-cli.exe` (Windows x64), Linux-сборка используется для тестов |
| Репозиторий | `https://github.com/AsianMoscow/vesc-tools-ai` (публичный) |
| Ветка разработки | `dev` (ветка по умолчанию на GitHub) |
| Стабильная ветка | `main` |
| Версия API | `1.0` (контракт в `docs/CLI.md`, `docs/JSON_API.md`, схемы в `schemas/`) |
| Upstream | `upstream/vesc_tool` @ `7bd5d0e7377a0db66b9ac73acc1580681d564a3f` (VESC Tool 8.00) |
| Текущая фаза | MVP, локальная Git-история, машиночитаемые схемы аргументов, нативная и переносимая Windows-сборка реализованы и проверены; каталог сборки самодостаточен по DLL; открытые задачи требуют физического контроллера/CAN-стенда |
| Задачи | 128 всего: **done — 123**, **todo — 0**, **blocked — 5** (`CONN-009`, `CONF-003`, `TEST-005`, `TEST-010`, `TEST-016`) |

## 2. Что сделано

- Подключён и закреплён upstream; GUI-зависимости изолированы патчами в `patches/upstream/` (применяются к копии в сборочном каталоге, подмодуль не изменяется).
- Установлено локальное окружение сборки (clang 18/20, lld, CMake, Ninja, Qt 6.12.0 host и win64, `xwin`/Windows SDK 10.0.22621).
- Реализован CLI `motor-cli` (20 команд, JSON/JSONL, коды выхода 0–10) поверх не-GUI компонентов upstream (`Packet`, `VByteArray`, `Commands`, `ConfigParams`) с собственным транспортом/адаптером.
- Реализованы строгая валидация по метаданным прошивки, backup с SHA-256, auto-backup, diff, restore с проверкой UUID/прошивки, контрольное чтение, журнал изменений, `monitor`.
- Реализована локальная офлайн Git-история (`HistoryService`, 10 команд `history`, ветки `device/<uuid>/<section>`, обязательные BEFORE/AFTER-коммиты, подробные сообщения, `EXTERNAL_CHANGE`, `history restore`). Для работы нужен `git` в `PATH`.
- Реализованы машиночитаемые схемы аргументов CLI (`arguments` в `schema <cmd>`) и negative-тесты `PROTOCOL_ERROR`/`WRITE_FAILED`/`VERIFICATION_FAILED`.
- Собраны: Linux-бинарник и тесты (`186 проверок, 0 ошибок` на 2026-12-19, включая 40 кроссплатформенных проверок истории), Windows PE `build-win/bin/motor-cli.exe`; нативная Windows-сборка MSVC (`build/bin/Release/motor-cli.exe` / Ninja `build/bin/motor-cli.exe`) и PowerShell-скрипты проверены (`85 проверок, 0 ошибок`, `BUILD-010`, `KI-015` закрыт). 2026-12-19: `BUILD-008` и `KI-011` закрыты — `scripts/package-win64.ps1` собирает `dist/motor-cli-win64` с Qt DLL, VC++ CRT и `icuuc.dll`, запуск проверен с урезанным `PATH`; `TEST-015` закрыта — добавлены 40 кроссплатформенных проверок `HistoryService` и offline-команд `history` (Windows: `125 проверок, 0 ошибок`), `TEST-016` заблокирована отсутствием контроллера. Установлены Git 2.55, Build Tools 2022 (MSVC 14.44, SDK 10.0.26100), CMake 4.4.4, Ninja 1.13.2, Qt 6.12.0 `msvc2022_64` с Qt Serial Port.
- 2026-12-19 (`BUILD-011`, `D-022`): каталог Windows-сборки самодостаточен по DLL — CMake копирует Qt DLL рядом с `motor-cli.exe` и `motor-cli-tests.exe`, `scripts/build.ps1` добавляет CRT/ICU через общий `scripts/runtime-dlls.ps1`; `ctest` и ручной запуск exe работают без Qt `bin` в `PATH` (проверено, окно «Qt6SerialPort.dll не найден» устранено).
- Сгенерированы `schemas/` (20 JSON Schema), скрипты сборки/тестов/упаковки, обновлены все документы и память агентов, добавлены `docs/AI_GUIDE.md` и `examples/`.

## 3. Блокеры и открытые вопросы

- `KI-012` (`TEST-005`, `TEST-010`, `CONN-009`, `TEST-016`): нет физического контроллера/стенда; реальный USB/UART, CAN, сравнение с VESC Tool и работа Git-истории с контроллером не проверены.
- `KI-014` (`CONF-003`): custom-конфигурация реализована, но не проверена на прошивке с `customConfigNum > 0`.
- `KI-013`: restore нескольких секций не атомарен.
- `KI-017` (`TEST-016`): Git-история требует внешний `git`; Windows-часть проверена (`TEST-015`), сценарий на реальном контроллере — нет.
- `TEST-011`: приёмочный сценарий выполнен на PTY-fake; на реальном контроллере не проверялся (входит в `TEST-005`).
- 2026-12-19: владелец подтвердил, что возможности подключить оборудование сейчас нет; все 5 открытых задач (`CONN-009`, `CONF-003`, `TEST-005`, `TEST-010`, `TEST-016`) остаются `blocked`.

## 4. Ключевые решения (полностью — `.ai/DECISIONS.md`)

D-001…D-012 (базовые), D-013 (закрепление upstream и минимальное подмножество + патчи), D-014 (кросс-сборка Windows x64 на Linux), D-015 (CMake, Qt Core/Network/SerialPort, встроенные XML-метаданные), D-016 (формат restore/dry-run и журнала restore), D-017 (каталог данных, проверка auto-backup, неатомарный multi-section restore), D-018 (локальная Git-история конфигурации), D-019 (схема аргументов CLI), D-020 (кроссплатформенные флаги CMake и PowerShell-скрипты Windows), D-021 (состав переносимой Windows-сборки и проверка Git-истории на хосте), D-022 (самодостаточный каталог Windows-сборки по runtime DLL).

## 5. Основные ограничения

- Не выдумывать протокол, параметры, диапазоны и поведение прошивки — только из upstream и метаданных.
- Не менять `upstream/vesc_tool`; изменения — через патчи в `patches/upstream/` и адаптер в `src/`.
- AI-агент не запускает `--apply`/`restore --apply` без явного разрешения владельца в текущей задаче.
- Работать в `dev`, не коммитить напрямую в `main`, не переписывать опубликованную историю; не коммитить артефакты сборки (`build-*`, `dist`) и runtime-данные.

## 6. Карта документации

| Нужно | Читать |
|---|---|
| Правила агента | `AGENTS.md` |
| Цели и границы | `docs/PROJECT.md` |
| Архитектура | `docs/ARCHITECTURE.md` |
| Upstream, патчи, лицензии | `docs/UPSTREAM.md` |
| Протокол | `docs/PROTOCOL.md` |
| Команды CLI | `docs/CLI.md` |
| JSON-контракт и схемы | `docs/JSON_API.md`, `schemas/` |
| Параметры, backup/restore | `docs/CONFIGURATION.md` |
| Безопасность | `docs/SAFETY.md` |
| Сборка | `docs/BUILD.md` |
| Тесты | `docs/TESTING.md` |
| Git-история и формат коммитов | `docs/GIT_HISTORY.md`, `docs/COMMIT_FORMAT.md`, `examples/history.md`, `examples/rollback.md` |
| Инструкции AI-агенту и примеры | `docs/AI_GUIDE.md`, `examples/` |
| Задачи | `.ai/TASKS.md` |
| Передача работы | `.ai/HANDOFF.md` |

## 7. Ближайший маршрут

1. С контроллером: выполнить `TEST-005`, `TEST-010`, `TEST-016`, `CONN-009`, `CONF-003` по `docs/TESTING.md` и `docs/SAFETY.md`.
2. Без оборудования новых открытых задач нет; все оставшиеся задачи заблокированы физическим контроллером/CAN-стендом.
