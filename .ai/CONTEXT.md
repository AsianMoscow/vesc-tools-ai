# CONTEXT — актуальное состояние проекта

> Обновлено: 2026-12-19. При начале сессии сверяйте с `git state` и `.ai/HANDOFF.md`.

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
| Текущая фаза | MVP, локальная Git-история и машиночитаемые схемы аргументов реализованы; нативная Windows-сборка MSVC и автотесты проходят; открытые задачи требуют упаковки DLL/оборудования |
| Задачи | 126 всего: **done — 120**, **todo — 0**, **blocked — 6** (`BUILD-008`, `CONN-009`, `CONF-003`, `TEST-005`, `TEST-010`, `TEST-015`) |

## 2. Что сделано

- Подключён и закреплён upstream; GUI-зависимости изолированы патчами в `patches/upstream/` (применяются к копии в сборочном каталоге, подмодуль не изменяется).
- Установлено локальное окружение сборки (clang 18/20, lld, CMake, Ninja, Qt 6.12.0 host и win64, `xwin`/Windows SDK 10.0.22621).
- Реализован CLI `motor-cli` (20 команд, JSON/JSONL, коды выхода 0–10) поверх не-GUI компонентов upstream (`Packet`, `VByteArray`, `Commands`, `ConfigParams`) с собственным транспортом/адаптером.
- Реализованы строгая валидация по метаданным прошивки, backup с SHA-256, auto-backup, diff, restore с проверкой UUID/прошивки, контрольное чтение, журнал изменений, `monitor`.
- Реализована локальная офлайн Git-история (`HistoryService`, 10 команд `history`, ветки `device/<uuid>/<section>`, обязательные BEFORE/AFTER-коммиты, подробные сообщения, `EXTERNAL_CHANGE`, `history restore`). Для работы нужен `git` в `PATH`.
- Реализованы машиночитаемые схемы аргументов CLI (`arguments` в `schema <cmd>`) и negative-тесты `PROTOCOL_ERROR`/`WRITE_FAILED`/`VERIFICATION_FAILED`.
- Собраны: Linux-бинарник и тесты (`146 проверок, 0 ошибок`), Windows PE `build-win/bin/motor-cli.exe`; нативная Windows-сборка MSVC (`build/bin/Release/motor-cli.exe` / Ninja `build/bin/motor-cli.exe`) и PowerShell-скрипты проверены (`85 проверок, 0 ошибок`, `BUILD-010`, `KI-015` закрыт). Установлены Git 2.55, Build Tools 2022 (MSVC 14.44, SDK 10.0.26100), CMake 4.4.4, Ninja 1.13.2, Qt 6.12.0 `msvc2022_64` с Qt Serial Port.
- Сгенерированы `schemas/` (20 JSON Schema), скрипты сборки/тестов/упаковки, обновлены все документы и память агентов, добавлены `docs/AI_GUIDE.md` и `examples/`.

## 3. Блокеры и открытые вопросы

- `KI-011` (`BUILD-008`): не завершена переносимая упаковка Windows с runtime DLL (`icuuc.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`, `MSVCP140.dll`, `MSVCP140_1.dll`); нативный `.exe` запускается при добавлении Qt `bin` в `PATH`.
- `KI-012` (`TEST-005`, `TEST-010`, `CONN-009`): нет физического контроллера/стенда; реальный USB/UART, CAN и сравнение с VESC Tool не проверены.
- `KI-014` (`CONF-003`): custom-конфигурация реализована, но не проверена на прошивке с `customConfigNum > 0`.
- `KI-013`: restore нескольких секций не атомарен.
- `KI-017` (`TEST-015`): Git-история требует внешний `git`; сценарий на Windows-хосте и реальном контроллере не проверен.
- `TEST-011`: приёмочный сценарий выполнен на PTY-fake; на реальном контроллере не проверялся (входит в `TEST-005`).

## 4. Ключевые решения (полностью — `.ai/DECISIONS.md`)

D-001…D-012 (базовые), D-013 (закрепление upstream и минимальное подмножество + патчи), D-014 (кросс-сборка Windows x64 на Linux), D-015 (CMake, Qt Core/Network/SerialPort, встроенные XML-метаданные), D-016 (формат restore/dry-run и журнала restore), D-017 (каталог данных, проверка auto-backup, неатомарный multi-section restore), D-018 (локальная Git-история конфигурации).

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

1. На Windows с установленным окружением: завершить `BUILD-008` (упаковка runtime DLL для переносимой сборки, `KI-011`), проверить `TEST-015` (Git-история на Windows-хосте, `KI-017`).
2. С контроллером: выполнить `TEST-005`, `TEST-010`, `CONN-009`, `CONF-003` по `docs/TESTING.md` и `docs/SAFETY.md`.
3. Без оборудования новых открытых задач нет.
