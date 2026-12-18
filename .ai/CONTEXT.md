# CONTEXT — актуальное состояние проекта

> Обновлено: 2026-12-18. При начале сессии сверяйте с `git state` и `.ai/HANDOFF.md`.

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
| Текущая фаза | MVP реализован; автоматические тесты проходят; остались задачи для оборудования/Windows и AI-схемы аргументов |
| Задачи | 105 всего: **done — 98**, **todo — 2** (`AI-003`, `TEST-011`), **blocked — 5** (`BUILD-008`, `CONN-009`, `CONF-003`, `TEST-005`, `TEST-010`) |

## 2. Что сделано

- Подключён и закреплён upstream; GUI-зависимости изолированы патчами в `patches/upstream/` (применяются к копии в сборочном каталоге, подмодуль не изменяется).
- Установлено локальное окружение сборки (clang 18/20, lld, CMake, Ninja, Qt 6.12.0 host и win64, `xwin`/Windows SDK 10.0.22621).
- Реализован CLI `motor-cli` (20 команд, JSON/JSONL, коды выхода 0–10) поверх не-GUI компонентов upstream (`Packet`, `VByteArray`, `Commands`, `ConfigParams`) с собственным транспортом/адаптером.
- Реализованы строгая валидация по метаданным прошивки, backup с SHA-256, auto-backup, diff, restore с проверкой UUID/прошивки, контрольное чтение, журнал изменений, `monitor`.
- Собраны: Linux-бинарник и тесты (`85 проверок, 0 ошибок`), Windows PE `build-win/bin/motor-cli.exe`.
- Сгенерированы `schemas/` (20 JSON Schema), скрипты сборки/тестов/упаковки, обновлены все документы и память агентов, добавлены `docs/AI_GUIDE.md` и `examples/`.

## 3. Блокеры и открытые вопросы

- `KI-011` (`BUILD-008`): для запуска `.exe` на чистой Windows не хватает runtime DLL — `icuuc.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`, `MSVCP140.dll`, `MSVCP140_1.dll`.
- `KI-012` (`TEST-005`, `TEST-010`, `CONN-009`): нет физического контроллера/Windows-хоста; реальный USB/UART, CAN и сравнение с VESC Tool не проверены.
- `KI-014` (`CONF-003`): custom-конфигурация реализована, но не проверена на прошивке с `customConfigNum > 0`.
- `KI-016` (`AI-003`): схемы аргументов CLI пока описаны только в `docs/CLI.md`.
- `KI-013`: restore нескольких секций не атомарен.
- `KI-015`: PowerShell-скрипты на Windows не запускались.
- `TEST-011`: приёмочный сценарий работы AI-агента не выполнялся.

## 4. Ключевые решения (полностью — `.ai/DECISIONS.md`)

D-001…D-012 (базовые), D-013 (закрепление upstream и минимальное подмножество + патчи), D-014 (кросс-сборка Windows x64 на Linux), D-015 (CMake, Qt Core/Network/SerialPort, встроенные XML-метаданные), D-016 (формат restore/dry-run и журнала restore), D-017 (каталог данных, проверка auto-backup, неатомарный multi-section restore).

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
| Инструкции AI-агенту и примеры | `docs/AI_GUIDE.md`, `examples/` |
| Задачи | `.ai/TASKS.md` |
| Передача работы | `.ai/HANDOFF.md` |

## 7. Ближайший маршрут

1. Без оборудования: `AI-003` (схема аргументов) и расширение тестов на `PROTOCOL_ERROR`/`WRITE_FAILED`/`VERIFICATION_FAILED` через CLI; `TEST-011`.
2. На Windows с DLL: завершить `BUILD-008`, проверить запуск `.exe` и PowerShell-скрипты (`KI-011`, `KI-015`).
3. С контроллером: выполнить `TEST-005`, `TEST-010`, `CONN-009`, `CONF-003` по `docs/TESTING.md` и `docs/SAFETY.md`.
