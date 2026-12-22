# VESC Tools AI

[English](README.md) | [Русский](README.ru.md)

Консольный инструмент для AI-агентов, совместимый с VESC® Software.

Проект развивается как надстройка над оригинальным [VESC Tool](https://github.com/vedderb/vesc_tool): вместо графического интерфейса предоставляется CLI с машиночитаемым выводом JSON/JSONL. Внешний AI-агент может находить контроллер, читать диагностику и телеметрию, просматривать и изменять настройки, создавать резервные копии и безопасно восстанавливать их.

> **Статус (2026-12-22):** MVP реализован на C++/Qt (30 команд CLI), включая резервное копирование/восстановление/diff конфигурации, валидацию, локальную офлайн Git-историю конфигурации, JSON-схемы, Windows x64 сборку и упаковку, автоматические тесты. На Linux проверено: сборка и **188 проверок, 0 ошибок**. На Windows 11 проверены нативная сборка MSVC, упаковка и Git-история на хосте. На реальном контроллере 75/100 V2 (прошивка 6.06) проверены USB-диагностика, телеметрия ADC1/ADC2, чтение/запись конфигурации, резервные копии и BEFORE-коммиты истории. Оставшиеся работы — в [`.ai/tasks/INDEX.md`](.ai/tasks/INDEX.md).

## Ветки

| Ветка | Назначение |
|---|---|
| `dev` | Рабочая ветка, ветка по умолчанию на GitHub |
| `main` | Стабильные, проверенные версии |

## Быстрый старт для AI-агента

```bash
git clone --recurse-submodules https://github.com/AsianMoscow/vesc-tools-ai.git
cd vesc-tools-ai
git switch dev
```

Дальше читать в таком порядке:

1. [`AGENTS.md`](AGENTS.md) — обязательные правила и ограничения безопасности.
2. [`.ai/CONTEXT.md`](.ai/CONTEXT.md) — актуальное состояние проекта.
3. [`.ai/HANDOFF.md`](.ai/HANDOFF.md) — где остановилась предыдущая сессия.
4. [`.ai/tasks/INDEX.md`](.ai/tasks/INDEX.md) — атомарные задачи для передачи другому агенту.
5. Документы из `docs/` по нужной области.

## Возможности

- **Обнаружение:** список последовательных портов, поиск контроллеров, сведения о прошивке/UUID/аппаратной конфигурации, поиск устройств на CAN-шине и CAN forwarding.
- **Диагностика и телеметрия:** `status`, `faults`, `diagnostics`, поток JSONL `monitor`, фильтрация полей, чтение ADC1/ADC2 по запросу.
- **Конфигурация:** чтение/список/описание параметров, строгая валидация по метаданным прошивки, dry-run по умолчанию, явный `--apply` для записи, автоматическая резервная копия, контрольное чтение после записи, diff и restore.
- **Локальная Git-история:** перед каждым обращением к устройству создаётся `BEFORE`-снимок в ветках `device/<uuid>/<section>`; после успешной записи — `AFTER`-снимок с подробным сообщением. Офлайн-команды: `history log/show/diff/verify/export/restore`.
- **Машиночитаемый контракт:** версионированные JSON-конверты, структурированные ошибки и коды выхода, JSON Schema для каждой команды, включая описание аргументов (`schema <command>`).
- **Безопасность:** по умолчанию только чтение; управление мотором, прошивка, LispBM, BMS, Bluetooth, GUI, MCP-сервер и встроенный AI вне MVP.

Вне MVP: GUI, управление мотором и тесты вращения, подача тока/оборотов, прошивка, LispBM, BMS, Bluetooth, MCP-сервер, встроенный AI, Linux-релиз.

## Требования

- **Целевая платформа:** Windows x64.
- **Сборка:** C++17, CMake ≥ 3.24, Ninja или Visual Studio generator, MSVC Build Tools (либо clang + lld для кросс-сборки на Linux), Qt 6.12.0 с модулями `Core`, `Network`, `SerialPort`.
- **Среда выполнения:** `git` должен быть доступен в `PATH`, так как локальная история конфигураций использует внешний Git CLI.
- Linux-хост с clang 18 и Qt 6.12.0 используется для разработки и тестов; Linux-бинарник не является MVP-артефактом.

## Сборка

Windows (PowerShell, Qt в `C:/Qt/6.12.0/msvc2022_64`):

```powershell
.\scripts\build.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
.\scripts\test.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
.\scripts\package-win64.ps1 -QtRoot "C:/Qt/6.12.0/msvc2022_64"
```

Ручная сборка CMake на Windows:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.12.0/msvc2022_64" `
  -DMOTOR_CLI_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

Сборка и тесты на Linux-хосте:

```bash
bash scripts/test.sh
```

Кросс-сборка `motor-cli.exe` на Linux:

```bash
bash scripts/cross-build-win64.sh
```

Итоговый исполняемый файл — `motor-cli.exe` (Windows Ninja: `build/bin/motor-cli.exe`; Visual Studio generator: `build/bin/<Config>/motor-cli.exe`). Упаковка создаёт `dist/motor-cli-win64` с executable, Qt DLL, VC++ CRT, `icuuc.dll`, `LICENSE` и `NOTICES.md`.

Подробности — в [`docs/BUILD.md`](docs/BUILD.md).

## Быстрый старт

```powershell
motor-cli.exe commands --compact
motor-cli.exe capabilities --compact
motor-cli.exe ports --compact
motor-cli.exe scan --compact
motor-cli.exe status --port COM5 --compact
```

Пример JSON-ответа `status`:

```json
{
  "ok": true,
  "api_version": "1.0",
  "command": "status",
  "data": {
    "voltage_v": 63.1,
    "motor_current_a": 0.0,
    "input_current_a": 0.0,
    "erpm": 0,
    "mosfet_temp_c": 32.5,
    "motor_temp_c": -75.3,
    "adc1_v": 0.845,
    "adc2_v": 3.4,
    "fault": "FAULT_CODE_NONE"
  }
}
```

Чтение конфигурации и подготовка изменения:

```powershell
motor-cli.exe config get motor l_current_max --port COM5
motor-cli.exe config set motor l_current_max 40 --port COM5 --dry-run
# показать diff владельцу и получить явное разрешение перед --apply
```

Для обращений к устройству рекомендуется передавать метаданные запроса для локальной истории:

```powershell
motor-cli.exe status --port COM5 --request-id REQ-001 `
  --request-text "Показать состояние контроллера" --reason "Диагностика"
```

## JSON-вывод и интеграция с AI

- `stdout` содержит один JSON-конверт (или JSONL для `monitor`); отладочная диагностика выводится в `stderr` при `--verbose`.
- `--compact` экономит токены, `--fields` ограничивает поля `status`/`monitor`.
- Контракт можно получить через `motor-cli commands --compact` и `motor-cli schema <command> --compact`.
- Коды выхода 0–10 описаны в [`docs/CLI.md`](docs/CLI.md); коды ошибок и семантика `retryable` — в [`docs/JSON_API.md`](docs/JSON_API.md).
- **Не повторяйте изменяющую команду автоматически после таймаута или обрыва связи.**
- **AI-агент не должен выполнять `--apply`, `config restore --apply` или `history restore --apply` без явного разрешения владельца в текущей задаче.**

## Безопасный сценарий работы

1. Прочитать `motor-cli capabilities` и `motor-cli commands`.
2. Найти порт и контроллер (`ports`, `scan`, `info`).
3. Свободно читать диагностику и конфигурацию; каждое обращение к устройству создаёт обязательный `BEFORE`-коммит истории.
4. Любое изменение сначала выполнить с `--dry-run` и показать владельцу результат, риски и план резервного копирования.
5. С явного разрешения выполнить `--apply`, проверить `verified: true`, автоматическую резервную копию и `history.after_commits`, затем независимо прочитать значение.
6. При таймауте/обрыве связи или ошибке проверки не повторять запись автоматически; прочитать состояние и предложить восстановление.

Перед работой с оборудованием прочитать [`docs/SAFETY.md`](docs/SAFETY.md).

## Документация

| Документ | Содержание |
|---|---|
| [`docs/PROJECT.md`](docs/PROJECT.md) | Цели, требования, границы проекта |
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | Архитектура и взаимодействие модулей |
| [`docs/UPSTREAM.md`](docs/UPSTREAM.md) | Оригинальный репозиторий, патчи и правила обновления |
| [`docs/PROTOCOL.md`](docs/PROTOCOL.md) | Протокол взаимодействия с контроллером |
| [`docs/CLI.md`](docs/CLI.md) | Спецификация консольных команд |
| [`docs/JSON_API.md`](docs/JSON_API.md) | Форматы ответов, ошибок и JSON-схемы |
| [`docs/CONFIGURATION.md`](docs/CONFIGURATION.md) | Работа с параметрами, backup и restore |
| [`docs/GIT_HISTORY.md`](docs/GIT_HISTORY.md) | Локальная Git-история конфигурации |
| [`docs/COMMIT_FORMAT.md`](docs/COMMIT_FORMAT.md) | Формат сообщений коммитов истории |
| [`docs/SAFETY.md`](docs/SAFETY.md) | Ограничения при работе с оборудованием |
| [`docs/BUILD.md`](docs/BUILD.md) | Сборка приложения |
| [`docs/TESTING.md`](docs/TESTING.md) | Методика тестирования и чек-листы |
| [`docs/ROADMAP.md`](docs/ROADMAP.md) | Этапы и версии проекта |
| [`docs/AI_GUIDE.md`](docs/AI_GUIDE.md) | Инструкции для внешнего AI-агента |
| [`examples/`](examples/README.md) | Примеры безопасного использования |

## Память AI-агентов (`.ai/`)

| Файл | Назначение |
|---|---|
| [`.ai/CONTEXT.md`](.ai/CONTEXT.md) | Актуальное состояние проекта |
| [`.ai/TASKS.md`](.ai/TASKS.md) | Список задач и статусы |
| [`.ai/tasks/INDEX.md`](.ai/tasks/INDEX.md) | Атомарные задачи для передачи другому агенту |
| [`.ai/checklists/`](.ai/checklists/) | Чек-листы оборудования, CAN, custom-конфигурации, истории и сверки с VESC Tool |
| [`.ai/prompts/`](.ai/prompts/) | Промпты запуска, выполнения, проверки и передачи работы |
| [`.ai/PROGRESS.md`](.ai/PROGRESS.md) | Журнал выполненных работ |
| [`.ai/DECISIONS.md`](.ai/DECISIONS.md) | Принятые технические решения |
| [`.ai/KNOWN_ISSUES.md`](.ai/KNOWN_ISSUES.md) | Известные проблемы и ограничения |
| [`.ai/HANDOFF.md`](.ai/HANDOFF.md) | Передача работы следующему агенту |

## Лицензия и товарные знаки

Проект распространяется под лицензией **GNU GPL v3 или более поздней** (`GPL-3.0-or-later`), как и оригинальный VESC Tool. Полный текст — в файле [`LICENSE`](LICENSE). При использовании кода VESC Tool необходимо сохранять авторские уведомления и раскрывать исходный код производных работ.

VESC является зарегистрированным товарным знаком Benjamin Vedder. Проект не аффилирован с Benjamin Vedder и VESC Project и не поддерживается ими. Название `motor-cli` и данный репозиторий не являются официальным релизом VESC Tool; перед распространением бинарных сборок необходимо отдельно проверить политику использования товарного знака.

Подробнее — в [`docs/UPSTREAM.md`](docs/UPSTREAM.md) и [`docs/SAFETY.md`](docs/SAFETY.md).
