# CONTEXT — актуальное состояние проекта

> Обновлено: 2026-12-22. При начале сессии сверяйтесь с `git state`, `.ai/HANDOFF.md` и `.ai/tasks/INDEX.md`.

## 1. Кратко

| Параметр | Значение |
|---|---|
| Проект | `vesc-tools-ai` — консольная надстройка над VESC Tool для AI-агентов |
| Исполняемый файл | `motor-cli.exe` (Windows x64), Linux-сборка используется для тестов |
| Репозиторий | `https://github.com/AsianMoscow/vesc-tools-ai` (публичный) |
| Ветка разработки | `dev` (ветка по умолчанию на GitHub) |
| Стабильная ветка | `main` (результат опубликован из `dev`) |
| Версия API | `1.0` (`docs/CLI.md`, `docs/JSON_API.md`, `schemas/`) |
| Upstream | `upstream/vesc_tool` @ `7bd5d0e7377a0db66b9ac73acc1580681d564a3f` (VESC Tool 8.00) |
| CLI | 30 команд: системные, обнаружение, диагностика/`monitor`, конфигурация, 10 команд `history` |
| Исходные задачи | 130 всего: done — 125, in_progress — 1, blocked — 4 |
| Атомарные задачи | 108 всего: done — 24, todo — 84 (`.ai/tasks/INDEX.md`) |
| Всего задач | 238: done — 149, todo — 84, in_progress — 1, blocked — 4 |

## 2. Что реализовано

- Подключён и закреплён upstream; GUI-зависимости изолированы патчами в `patches/upstream/` (применяются к копии в сборочном каталоге, подмодуль не изменяется).
- Реализован CLI `motor-cli` (30 команд, JSON/JSONL, коды выхода 0–10) поверх не-GUI компонентов upstream (`Packet`, `VByteArray`, `Commands`, `ConfigParams`) с собственным транспортом/адаптером.
- Диагностика и телеметрия: `ports`, `scan`, `info`, `can scan`, `status`, `faults`, `diagnostics`, `monitor`, фильтрация `--fields`, чтение ADC1/ADC2 (`adc1_v`, `adc2_v`).
- Конфигурация: строгая валидация по метаданным прошивки, backup с SHA-256, auto-backup, diff, restore с проверкой UUID/прошивки, контрольное чтение, журнал изменений; dry-run по умолчанию, запись только с `--apply`.
- Локальная офлайн Git-история (`HistoryService`, 10 команд `history`, ветки `device/<uuid>/<section>`, обязательные BEFORE/AFTER-коммиты, подробные сообщения, `EXTERNAL_CHANGE`, `history restore`). Требуется внешний `git` в `PATH`.
- Машиночитаемые схемы аргументов CLI (`arguments` в `schema <cmd>`), JSON Schema в `schemas/`, negative-тесты `PROTOCOL_ERROR`/`WRITE_FAILED`/`VERIFICATION_FAILED`.
- Документация на русском; `README.md` — англоязычный основной, `README.ru.md` — русская версия, взаимные ссылки переключения языков.
- Декомпозиция на 108 атомарных задач (`.ai/tasks/INDEX.md`), 5 чек-листов (`.ai/checklists/`) и 4 промпта (`.ai/prompts/`).

## 3. Проверки

| Среда | Результат |
|---|---|
| Linux-хост (2026-12-22) | `bash scripts/test.sh`: сборка успешна, **checks=188 failures=0**; включая PTY-интеграцию CLI, Git-историю, схемы аргументов и negative-сценарии |
| Windows 11 (2026-12-19) | Нативная сборка MSVC 14.44 (Build Tools 2022, SDK 10.0.26100) + Qt 6.12.0 `msvc2022_64`; `scripts/build.ps1`/`scripts/test.ps1`; `motor-cli-tests.exe` — 125 проверок, 0 ошибок; `ctest` и `motor-cli.exe version/commands` проходят |
| Упаковка Windows | `scripts/package-win64.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"` → `dist/motor-cli-win64` (exe, Qt DLL, VC++ CRT, `icuuc.dll`, `LICENSE`, `NOTICES.md`); запуск с урезанным `PATH` проверен |
| Реальный контроллер 75/100 V2, FW 6.06 (2026-12-22) | USB-диагностика (`diagnostics`, `FAULT_CODE_NONE`), `status`/`monitor` ADC1/ADC2, чтение/запись конфигурации (газ ADC1 0.9–2.62 В, тормоз ADC2 инверсия, `l_watt_max=2000`, `l_in_current_min=-2`, `l_battery_regen_cut_start=66`/`end=67`, `ramp_time_pos=3`, `l_current_min=-85`), auto-backup, BEFORE-коммиты, `history log` и `history verify` |
| Не проверено | Температура мотора показывает −75,3 °C (нужна сверка с VESC Tool и проверка датчика); ходовые/нагрузочные испытания газа и тормоза не проводились; CAN-стенд, custom-конфигурация на реальном устройстве, полное сравнение с VESC Tool, `history restore --dry-run/--apply` на контроллере |

## 4. Открытые вопросы и блокеры

- `KI-006` / `KI-012`: аппаратные проверки выполнены частично; остаются `TEST-101`…`TEST-120`, `TEST-010`, CAN-стенд, custom-прошивка, VESC Tool и ходовые испытания.
- `KI-014`: custom-конфигурация реализована, но не проверена на прошивке с `customConfigNum > 0`.
- `KI-013`: restore нескольких секций не атомарен.
- `KI-017`: Git-история требует внешний `git`; на Windows-хосте проверена, на реальном контроллере подтверждены BEFORE/log/verify, остаются `TEST-201`…`TEST-215`.
- `DIAG-101`…`DIAG-110`: разобраться с показанием температуры мотора −75,3 °C.

## 5. Ключевые решения

D-001…D-012 (базовые), D-013 (upstream и патчи), D-014 (кросс-сборка), D-015 (CMake/Qt), D-016 (restore/dry-run/журнал), D-017 (каталог данных, неатомарный multi-section restore), D-018 (локальная Git-история), D-019 (схема аргументов CLI), D-020 (Windows PowerShell/CMake), D-021 (переносимая Windows-сборка), D-022 (самодостаточный каталог сборки по DLL), D-023 (язык README и атомарные карточки задач). Полностью — `.ai/DECISIONS.md`.

## 6. Ограничения

- Не выдумывать протокол, параметры, диапазоны и поведение прошивки — только из upstream и метаданных.
- Не менять `upstream/vesc_tool`; изменения — через патчи в `patches/upstream/` и адаптер в `src/`.
- AI-агент не запускает `--apply`/`config restore --apply`/`history restore --apply` без явного разрешения владельца в текущей задаче.
- Не реализовывать функции вне MVP (GUI, управление мотором, прошивки, LispBM, BMS, Bluetooth, MCP, встроенный AI).
- Не коммитить артефакты сборки (`build-*`, `dist`), секреты и локальный репозиторий истории.
- Для обращения к контроллеру передавать `--request-id`, `--request-text`, `--reason`.

## 7. Карта документации

| Нужно | Читать |
|---|---|
| Правила агента | `AGENTS.md` |
| Обзор проекта | `README.md` (EN), `README.ru.md` (RU) |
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
| Git-история | `docs/GIT_HISTORY.md`, `docs/COMMIT_FORMAT.md`, `examples/history.md`, `examples/rollback.md` |
| AI-агенту | `docs/AI_GUIDE.md`, `examples/`, `.ai/prompts/` |
| Задачи | `.ai/TASKS.md`, `.ai/tasks/INDEX.md` |
| Чек-листы | `.ai/checklists/` |
| Передача работы | `.ai/HANDOFF.md` |

## 8. Ближайший маршрут

1. Без оборудования (P0): `DIAG-101`…`DIAG-104` (источник/декодирование температуры), `CONN-101`…`CONN-110` (CAN-реализация и fake-тесты).
2. С контроллером (P0): `DIAG-105`…`DIAG-110` (повторное чтение, настройки датчика, сверка с VESC Tool, причина, тест).
3. С оборудованием/разрешением владельца: `TEST-101`…`TEST-120`, `TEST-201`…`TEST-215`, `CONF-101`…`CONF-112`, `TEST-301`…`TEST-316`.
4. Родительские задачи закрывать после всех входящих атомов; статусы и доказательства фиксировать в `.ai/PROGRESS.md`.
