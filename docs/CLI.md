# CLI — спецификация консольного интерфейса

Рабочее имя исполняемого файла: **`motor-cli.exe`** (далее `motor-cli`). Контракт относится к версии API `1.0`. Изменения контракта отражаются здесь и в `docs/JSON_API.md`.

## 1. Общие правила

- Приложение не задаёт интерактивных вопросов и не читает ввод с клавиатуры.
- `stdout` — только результат: один JSON-документ (по умолчанию с отступами) или JSONL для `monitor`. Исключение — `help`/`--help` (человекочитаемый текст).
- `stderr` — только диагностические/отладочные сообщения при `--verbose` и критические сообщения среды выполнения. Структурированная ошибка всегда выводится в `stdout` как JSON-конверт с `"ok": false`.
- Кодировка — UTF-8. В конце вывода — перевод строки.
- Команды без `--apply` никогда не изменяют контроллер.
- Если обязательный аргумент отсутствует или неверен, выводится ошибка `INVALID_ARGUMENT` (код выхода 2), без попыток угадать значение.
- Имена команд, аргументов и разделов — строчные, английские. Значения параметров конфигурации передаются в каноническом представлении (`docs/CONFIGURATION.md`).

## 2. Общие опции

| Опция | Описание |
|---|---|
| `--port <device>` | Последовательный порт, например `COM5`. Если не указан — автоопределение (для команд, которым нужен контроллер). |
| `--can-id <id>` | Неотрицательный целый CAN ID для forwarding. Без него — прямое подключение. |
| `--timeout <ms>` | Таймаут операций с устройством в миллисекундах. Значение по умолчанию — 2000; должно быть > 0. |
| `--json` | Явно запросить JSON-вывод (в v1 JSON является форматом по умолчанию; опция принимается для совместимости). |
| `--compact` | Компактный JSON без лишних пробелов (для экономии токенов). |
| `--verbose` | Подробные сообщения в `stderr`; не меняет JSON в `stdout`. |
| `--help`, `-h` | Человекочитаемая справка; вывод не является JSON. |
| `--version` | То же, что команда `version` (JSON). |

Опции можно указывать после команды и её аргументов. Неизвестная опция или аргумент — `INVALID_ARGUMENT`.

## 3. Системные команды

| Команда | Назначение |
|---|---|
| `motor-cli version` | Версия CLI, версия API, закреплённый коммит upstream, платформа. |
| `motor-cli help [command...]` | Человекочитаемая справка. |
| `motor-cli commands` | Машиночитаемый список команд: имя, назначение, изменяет ли устройство, нужен ли контроллер. |
| `motor-cli capabilities` | Доступные возможности сборки (диагностика, конфигурация, запись, CAN, monitor и т.п.). |
| `motor-cli schema [command...]` | JSON Schema конверта/данных/ошибок. Без аргументов — список доступных схем; с аргументами — конкретная схема (например, `schema status`, `schema config get`, `schema error`). Для схем команд верхнеуровневое поле `arguments` содержит машиночитаемое описание позиционных аргументов, опций, обязательных опций и вариантов вызова. |

Пример:

```bash
motor-cli schema config set
```

Структура объекта `arguments` (дополнение API 1.0, не меняющее поле `data`):

```json
{
  "positionals": {
    "min": 1,
    "max": 3,
    "variadic": false,
    "items": [
      {"name": "section", "type": "string", "required": true, "enum": ["motor", "app", "custom"]}
    ]
  },
  "options": {
    "--params-file": {"type": "string", "format": "path"},
    "--dry-run": {"type": "boolean"},
    "--apply": {"type": "boolean"}
  },
  "required_options": [],
  "variants": [
    {"positionals": ["section", "name", "value"], "required_options": []},
    {"positionals": ["section"], "required_options": ["--params-file"]}
  ]
}
```

`required_options` и `variants` присутствуют только там, где есть обязательные опции или альтернативные формы вызова (`config set`, `history log`).

## 4. Обнаружение и подключение

| Команда | Назначение |
|---|---|
| `motor-cli ports` | Список последовательных портов без обращения к контроллеру. |
| `motor-cli scan [--port <device>]` | Поиск контроллера: без `--port` — по доступным портам, с `--port` — только на указанном порту. |
| `motor-cli info [--port <device>] [--can-id <id>]` | Сведения об устройстве и прошивке. |
| `motor-cli can scan --port <device>` | Поиск устройств на CAN-шине через указанный порт. |

Примеры:

```bash
motor-cli ports
motor-cli scan
motor-cli info --port COM5
motor-cli info --port COM5 --can-id 12
motor-cli can scan --port COM5
```

## 5. Диагностика и телеметрия

| Команда | Назначение |
|---|---|
| `motor-cli status [--port ...] [--can-id ...] [--fields <list>]` | Текущие показатели контроллера. |
| `motor-cli faults [--port ...] [--can-id ...]` | Текущая ошибка/состояние ошибок. |
| `motor-cli diagnostics [--port ...] [--can-id ...]` | Сводный отчёт: устройство, статус, ошибка. |
| `motor-cli monitor [--interval <ms>] [--duration <sec>] [--count <n>] [--output <file>] [--fields <list>]` | Потоковая телеметрия в JSONL. |

`--fields` — список имён полей через запятую (например, `voltage_v,erpm,motor_current_a`). Неизвестное поле — `INVALID_ARGUMENT`; отсутствующие у устройства поля возвращаются как `null` в рамках выбранных полей.

`monitor`:

- `--interval` — период опроса в мс, по умолчанию 100, должен быть > 0.
- `--duration` — длительность в секундах (> 0, допускаются дробные).
- `--count` — количество сэмплов (> 0).
- Если не заданы ни `--duration`, ни `--count`, поток идёт до сигнала остановки или ошибки.
- `--output` — дополнительно записывать JSONL в файл (те же строки, что в `stdout`).
- Завершение по сигналу — штатное: выводится строка `end`, код выхода 0 (если позволяют ОС/обработчик сигналов).
- При ошибке посреди потока выводится строка с `type: "error"` и код выхода ненулевой.

Пример:

```bash
motor-cli monitor --port COM5 --interval 100 --duration 10
motor-cli status --port COM5 --fields voltage_v,erpm,motor_current_a
motor-cli monitor --port COM5 --fields adc1_v,adc2_v,erpm,fault --interval 100 --duration 10
```

## 6. Конфигурация

Секции: `motor`, `app`, `custom`.

| Команда | Назначение |
|---|---|
| `motor-cli config get <section>` | Все параметры секции: имена, типы, значения. |
| `motor-cli config get <section> <name>` | Значение одного параметра. |
| `motor-cli config list <section>` | Список параметров секции и метаданные без значений. |
| `motor-cli config describe <section> <name>` | Подробные метаданные параметра. |
| `motor-cli config set <section> <name> <value> [--dry-run \| --apply]` | Изменение одного параметра. |
| `motor-cli config set <section> --params-file <file> [--dry-run \| --apply]` | Пакетное изменение параметров секции из JSON-файла. |
| `motor-cli config backup --output <file> [--sections <list>]` | Резервная копия выбранных секций (по умолчанию всех) в JSON-файл. |
| `motor-cli config diff <backup.json> [--sections <list>]` | Сравнение текущей конфигурации устройства с резервной копией. |
| `motor-cli config restore <backup.json> [--sections <list>] [--dry-run \| --apply]` | Восстановление конфигурации из копии. |

Правила изменения:

- `--dry-run` — режим по умолчанию: показать изменения, ничего не записывать.
- `--apply` — явно применить изменения. Одновременное указание `--dry-run` и `--apply` — `INVALID_ARGUMENT`.
- Без `--apply` команда `config set`/`config restore` никогда не пишет в устройство.
- Пакетный файл `--params-file` — JSON-объект `{"имя_параметра": значение, ...}`; пустой объект — `INVALID_ARGUMENT`.
- Для `config restore` проверяется UUID устройства; при несовпадении восстановление запрещено (код 8 или 7 в зависимости от причины; подробности — в `docs/CONFIGURATION.md`).
- При успешном `--apply` перед записью создаётся автоматическая резервная копия; путь/идентификатор возвращается в поле `backup`.

Примеры:

```bash
motor-cli config get motor
motor-cli config get motor l_current_max
motor-cli config list motor
motor-cli config describe motor l_current_max
motor-cli config set motor l_current_max 40 --dry-run
motor-cli config set motor l_current_max 40 --apply
motor-cli config set motor --params-file changes.json --dry-run
motor-cli config backup --output backups/board.json
motor-cli config diff backups/board.json
motor-cli config restore backups/board.json --apply
```

Аргументы `<section>` и `<name>` регистрозависимы и соответствуют каноническим именам upstream. Проверка существования параметра выполняется до любых изменений.

## 6.1. Локальная Git-история конфигурации

CLI ведёт офлайн-репозиторий Git (по умолчанию `%LOCALAPPDATA%/vesc-tools-ai/config-history`, переменная `MOTOR_CLI_HISTORY_DIR`, опция `--history-dir`) с ветками `device/<uuid>/<section>` для каждой секции контроллера. Перед каждым обращением к устройству создаётся `BEFORE`-коммит, после успешного `--apply` — `AFTER`-коммит с подробным русским сообщением. Подробности — `docs/GIT_HISTORY.md` и `docs/COMMIT_FORMAT.md`.

| Команда | Назначение |
|---|---|
| `motor-cli history init` | Создать локальный репозиторий истории. |
| `motor-cli history snapshot --port <port>` | Создать `BEFORE`-снимки всех секций устройства. |
| `motor-cli history devices` | Список контроллеров в истории. |
| `motor-cli history branches` | Список веток `device/<uuid>/<section>`. |
| `motor-cli history log (--branch <name> \| --uuid <uuid> <section>)` | Коммиты ветки. |
| `motor-cli history show --commit <sha>` | Полный снимок коммита. |
| `motor-cli history diff --from <sha> --to <sha>` | Различия параметров между коммитами. |
| `motor-cli history restore --commit <sha> [--dry-run \| --apply] --port <port>` | Восстановление снимка через `config restore`. |
| `motor-cli history verify` | Проверка репозитория и SHA-256. |
| `motor-cli history export --commit <sha> --output <file>` | Экспорт снимка в JSON. |

Опции `--request-id`, `--request-text`, `--reason`, `--history-dir` допустимы для команд конфигурации, чтения/диагностики устройства и `history snapshot`. Автоматически созданный `request_id` возвращается в `history.request_id` (для изменяющих команд); один запрос группирует все обращения с одинаковым `--request-id`.

## 7. Коды выхода

| Код | Значение | Типичный код ошибки в JSON |
|---:|---|---|
| 0 | Успех | — |
| 1 | Внутренняя/общая ошибка | `INTERNAL_ERROR` |
| 2 | Некорректные аргументы | `INVALID_ARGUMENT` |
| 3 | Устройство не найдено | `DEVICE_NOT_FOUND` |
| 4 | Ошибка подключения/связи | `CONNECTION_FAILED` |
| 5 | Таймаут | `TIMEOUT` |
| 6 | Ошибка протокола | `PROTOCOL_ERROR` |
| 7 | Несовместимая прошивка/устройство | `UNSUPPORTED_FIRMWARE` |
| 8 | Некорректная конфигурация или отказ по безопасности | `INVALID_CONFIGURATION` |
| 9 | Ошибка записи | `WRITE_FAILED` |
| 10 | Ошибка проверки после записи | `VERIFICATION_FAILED` |

Точные условия и поле `retryable` описаны в `docs/JSON_API.md`.

## 8. Примеры сессий

Диагностика:

```bash
motor-cli scan
motor-cli info --port COM5
motor-cli status --port COM5
motor-cli faults --port COM5
motor-cli diagnostics --port COM5 --compact
```

Безопасное изменение с одобрения владельца:

```bash
motor-cli config get motor l_current_max --port COM5
motor-cli config set motor l_current_max 40 --port COM5 --dry-run
# показать diff владельцу и получить явное разрешение
motor-cli config set motor l_current_max 40 --port COM5 --apply
motor-cli config get motor l_current_max --port COM5
```

## 9. Связанные документы

- Форматы JSON и ошибок: `docs/JSON_API.md`.
- Значения и резервные копии: `docs/CONFIGURATION.md`.
- Правила безопасности: `docs/SAFETY.md`.
- История конфигурации: `docs/GIT_HISTORY.md`, `docs/COMMIT_FORMAT.md`.
- Задачи реализации: `.ai/TASKS.md` (группы `CLI-`, `CONN-`, `DIAG-`, `CONF-`, `WRITE-`, `AI-`, `TEST-`).
