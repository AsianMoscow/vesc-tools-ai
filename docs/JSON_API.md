# JSON_API — контракт машиночитаемого вывода

Версия API: **1.0**. Документ описывает конверт ответа, ошибки, форматы данных команд и JSONL-поток. Машиночитаемые JSON Schema находятся в `schemas/` (генерируются командой `motor-cli schema <name> --compact`); настоящий документ остаётся описательным источником истины.

## 1. Общие правила

- Кодировка UTF-8. Один успешный/ошибочный ответ одной команды — ровно один JSON-объект в `stdout` (исключение: `monitor` — JSONL и `help`/`--help` — текст).
- По умолчанию JSON форматируется с отступами; `--compact` убирает лишние пробелы. Семантика от этого не меняется.
- Числа только конечные: `NaN`, `Infinity`, `-Infinity` запрещены. Неизвестное значение — `null` или отсутствующее необязательное поле.
- Время — строки ISO 8601 в UTC (например, `2026-12-18T12:00:00Z`). Длительности — в миллисекундах, если не указано иное.
- Единицы кодируются суффиксом имени поля: `_v` — вольты, `_a` — амперы, `_c` — градусы Цельсия, `_erpm` — электрические обороты, `_wh` — ватт-часы, `_ah` — ампер-часы. Поля без суффикса безразмерны (например, `duty_cycle` — доля от −1 до 1) или имеют смысл, указанный в описании.
- Неизвестные поля в ответах должны игнорироваться потребителями: новые необязательные поля могут добавляться без изменения версии API. Удаление/смена смысла полей требует мажорной версии.
- Все команды используют единый конверт. Для вложенных данных действуют схемы из раздела 4.

## 2. Конверт успешного ответа

```json
{
  "ok": true,
  "api_version": "1.0",
  "command": "status",
  "data": { }
}
```

| Поле | Тип | Обязательно | Описание |
|---|---|---|---|
| `ok` | boolean | да | `true` для успешного выполнения |
| `api_version` | string | да | `"1.0"` для данного контракта |
| `command` | string | да | Каноническое имя команды: `status`, `config get`, `config set`, `monitor` и т.д. |
| `data` | object | да | Данные команды; структура зависит от команды |
| `warnings` | array of objects | нет | Предупреждения, не прерывающие выполнение: `{ "code": "...", "message": "..." }` |
| `timestamp` | string | нет | Момент формирования ответа/сэмпла, ISO 8601 UTC |

## 3. Конверт ошибки

```json
{
  "ok": false,
  "api_version": "1.0",
  "command": "status",
  "error": {
    "code": "DEVICE_NOT_FOUND",
    "message": "No compatible controller found",
    "retryable": true,
    "details": {
      "port": "COM5"
    }
  }
}
```

| Поле | Тип | Обязательно | Описание |
|---|---|---|---|
| `error.code` | string | да | Машиночитаемый код из таблицы раздела 3.1 |
| `error.message` | string | да | Краткое человекочитаемое описание; не для парсинга |
| `error.retryable` | boolean | да | Допустим ли повтор **для идемпотентного чтения**; для изменяющих команд всегда трактуется как запрет автоматического повтора |
| `error.details` | object | нет | Структурированные подробности (порт, секция, параметр, значение, причина и т.п.) |

Если ошибка возникла до определения команды (например, неизвестная команда), `command` содержит исходное имя или `null`.

### 3.1. Коды ошибок и коды выхода

| `error.code` | Код выхода | `retryable` (по умолчанию) | Когда возникает |
|---|---:|---|---|
| `INTERNAL_ERROR` | 1 | `false` | Непредвиденная внутренняя ошибка |
| `INVALID_ARGUMENT` | 2 | `false` | Неизвестная команда/опция, отсутствует или неверен аргумент, несовместимые флаги |
| `DEVICE_NOT_FOUND` | 3 | `true` | Порт/устройство не найдено, автоопределение не дало результата |
| `CONNECTION_FAILED` | 4 | `true` | Не удалось открыть порт, связь потеряна до завершения операции |
| `TIMEOUT` | 5 | `true` | Нет ответа в пределах таймаута (для записи автоматический повтор запрещён даже при `true`/`false`) |
| `PROTOCOL_ERROR` | 6 | `false` | Некорректный пакет, CRC, неожиданный/неизвестный ответ |
| `UNSUPPORTED_FIRMWARE` | 7 | `false` | Прошивка или устройство не поддерживается, операция недоступна |
| `INVALID_CONFIGURATION` | 8 | `false` | Неизвестный параметр/секция, неверный тип/диапазон/enum, несовпадение UUID, отказ по безопасности |
| `WRITE_FAILED` | 9 | `false` | Контроллер не принял запись или запись не выполнена |
| `VERIFICATION_FAILED` | 10 | `false` | Запись отправлена, но контрольное чтение не совпало с ожидаемым |

Правила:

- Для `TIMEOUT`/`CONNECTION_FAILED` в изменяющих командах (`config set --apply`, `config restore --apply`) потребитель **не должен** повторять команду автоматически: результат записи неоднозначен.
- `details.reason` может уточнять причину (например, `OUT_OF_RANGE`, `UNKNOWN_PARAMETER`, `UUID_MISMATCH`, `UNSAFE_STATE`). Потребители не должны завязываться на свободный текст `message`.
- Если запись прошла, но проверка не удалась, возвращается `VERIFICATION_FAILED` (код 10); автоматический откат без решения владельца не выполняется.

## 4. Форматы `data` по командам

Обозначение: поля, помеченные «?», необязательны и могут отсутствовать или быть `null`, если данных нет.

### 4.1. Системные команды

**`version`**

```json
{
  "name": "motor-cli",
  "version": "0.1.0",
  "upstream_commit": null,
  "platform": "windows-x64"
}
```

`upstream_commit` — закреплённый хеш VESC Tool либо `null`, пока подмодуль не добавлен.

**`capabilities`**

```json
{
  "features": {
    "diagnostics": true,
    "configuration_read": true,
    "configuration_write": true,
    "configuration_backup": true,
    "can_forwarding": true,
    "monitor": true
  }
}
```

**`commands`**

```json
{
  "commands": [
    {
      "name": "status",
      "summary": "Read current controller values",
      "requires_device": true,
      "mutating": false
    }
  ]
}
```

**`schema`**

- Без аргументов: `{ "schemas": ["envelope", "error", "status", "..."] }`.
- С аргументами: `data` — JSON Schema-документ (объект с `$schema`, `type`, `properties` и т.д.) для указанной команды/сущности. Для каждой схемы команды (кроме `envelope` и `error`) добавлено верхнеуровневое поле `arguments` (аннотация, не входящая в валидируемые данные).


Машиночитаемая схема аргументов CLI (`arguments`):

| Поле | Тип | Описание |
|---|---|---|
| `positionals` | object | `min`, `max` (если не variadic), `variadic`, `items`: массив описаний `{name, type, required, description}` с возможными `enum`/`format`. |
| `options` | object | Словарь «имя опции → JSON-схема значения»: `type` (`string`/`integer`/`number`/`boolean`), `description`, при необходимости `minimum`, `default`, `format`, `enum`. |
| `required_options` | array of string | Обязательные опции команды (например, `--output` для `config backup`). |
| `variants` | array of objects | Альтернативные формы вызова: `{positionals: [имена], required_options: [опции]}` (для `config set` и `history log`). |

Пример: `motor-cli schema config set --compact` возвращает схему данных с `arguments`, описывающим `<section> <name> <value>` и вариант `<section> --params-file <file>`.

**`help`** — не JSON (человекочитаемый текст); для машинного получения справки используйте `commands` и `schema`.

### 4.2. Обнаружение и устройство

**`ports`**

```json
{
  "ports": [
    {
      "port": "COM5",
      "description": "USB Serial Device",
      "manufacturer": "STMicroelectronics",
      "serial_number": "1234",
      "vid": 1155,
      "pid": 22336
    }
  ]
}
```

Все поля, кроме `port`, могут быть `null`, если ОС/драйвер их не сообщают.

**`scan`**

```json
{
  "devices": [
    {
      "port": "COM5",
      "can_id": null,
      "uuid": "0123456789abcdef",
      "firmware_version": "6.06",
      "hardware_name": "HardwareName"
    }
  ]
}
```

Если контроллер не найден, это успешный ответ с пустым массивом `devices` (`ok: true`); ошибка `DEVICE_NOT_FOUND` используется, когда обнаружение было запрошено для конкретного порта/устройства и не дало результата в командах, требующих подключения.

**`info`**

```json
{
  "port": "COM5",
  "can_id": null,
  "uuid": "0123456789abcdef",
  "firmware_version": "6.06",
  "firmware_name": "FirmwareName",
  "hardware_name": "HardwareName",
  "hardware_version": "1.0",
  "firmware_crc": null,
  "paired": null
}
```

Обязательные поля: `uuid`, `firmware_version`, `hardware_name`. Остальные — по мере доступности в upstream; отсутствующие данные не выдумываются.

**`can scan`**

```json
{
  "port": "COM5",
  "devices": [
    { "can_id": 12, "uuid": null, "firmware_version": null, "hardware_name": null }
  ]
}
```

Обязательное поле элемента — `can_id`; остальные необязательны (заполняются, если доступны без дополнительного риска/задержек).

### 4.3. Диагностика

`status` и `monitor`: поля `adc1_v` и `adc2_v` выбираются через `--fields` отдельно или вместе и возвращают напряжения соответствующих входов в вольтах (`number|null`). Для обоих каналов выполняется один запрос `COMM_GET_DECODED_ADC` после чтения статуса; таймаут является ошибкой, а не нулевым напряжением.

**`status`**

```json
{
  "voltage_v": 52.4,
  "motor_current_a": 0.0,
  "input_current_a": 0.0,
  "erpm": 0,
  "mosfet_temp_c": 32.5,
  "motor_temp_c": 28.1,
  "fault": "FAULT_CODE_NONE"
}
```

Обязательные поля MVP: `voltage_v`, `motor_current_a`, `input_current_a`, `erpm`, `mosfet_temp_c`, `motor_temp_c`, `fault`. Дополнительные показатели (например, `duty_cycle`, `amp_hours`, `amp_hours_charged`, `watt_hours`, `watt_hours_charged`, `tachometer`, `controller_id`) добавляются в контракт по мере подтверждения в upstream и отражаются в схемах; потребитель обязан игнорировать неизвестные поля. Недоступное значение — `null`.

**`faults`**

```json
{
  "fault": "FAULT_CODE_NONE"
}
```

Дополнительно может содержаться `description` (человекочитаемая расшифровка) или другие поля по решению `DIAG-009`.

**`diagnostics`**

```json
{
  "device": { "uuid": "...", "firmware_version": "...", "hardware_name": "..." },
  "status": { "voltage_v": 52.4, "erpm": 0, "fault": "FAULT_CODE_NONE" },
  "fault": "FAULT_CODE_NONE"
}
```

`device` и `status` используют те же поля, что `info` и `status`. `diagnostics` — удобная агрегация для одного вызова; при ошибке чтения любой части возвращается ошибка, частичный успех не маскируется.

### 4.4. Телеметрия `monitor` (JSONL)

Каждая строка `stdout` — самостоятельный JSON-объект без форматирующих отступов. Обязательный конверт сохраняется.

Сэмпл:

```json
{"ok":true,"api_version":"1.0","command":"monitor","type":"sample","timestamp":"2026-12-18T12:00:00Z","data":{"voltage_v":52.4,"motor_current_a":0.0,"input_current_a":0.0,"erpm":0,"mosfet_temp_c":32.5,"motor_temp_c":28.1,"fault":"FAULT_CODE_NONE"}}
```

Типы строк:

| `type` | Назначение |
|---|---|
| `sample` | Очередной сэмпл; `data` — как у `status` (с учётом `--fields`) |
| `end` | Штатное завершение: `data.reason` = `"duration"`, `"count"` или `"signal"` |
| `error` | Ошибка в потоке: объект `error` по разделу 3; после неё поток завершается с ненулевым кодом |

`--output` дублирует те же строки в файл. При ошибке до первого сэмпла (`DEVICE_NOT_FOUND` и т.п.) допускается обычный одноразовый JSON-конверт ошибки вместо строки `error` — потребитель должен обрабатывать оба варианта.

### 4.5. Конфигурация

**`config get <section>`**

```json
{
  "section": "motor",
  "parameters": {
    "l_current_max": { "type": "double", "value": 40.0 },
    "s_pid_kp": { "type": "double", "value": 0.004 }
  }
}
```

Значения `type` — канонические строки из метаданных upstream: `double`, `int`, `bool`, `enum`, `string`, `bitfield`.

**`config get <section> <name>`**

```json
{
  "section": "motor",
  "name": "l_current_max",
  "type": "double",
  "value": 40.0
}
```

**`config list <section>`**

```json
{
  "section": "motor",
  "parameters": [
    { "name": "l_current_max", "type": "double", "unit": "A", "min": 0.0, "max": 100.0 },
    { "name": "s_pid_kp", "type": "double" }
  ]
}
```

`name`, `type` обязательны. `unit`, `min`, `max`, `enum`, `description`, `default` включаются, только если они присутствуют в метаданных; отсутствие поля означает «неизвестно», а не ноль.

**`config describe <section> <name>`**

```json
{
  "section": "motor",
  "name": "l_current_max",
  "type": "double",
  "unit": "A",
  "min": 0.0,
  "max": 100.0,
  "enum": null,
  "description": "Maximum motor current",
  "default": null
}
```

`enum` — массив допустимых значений/имён, если параметр перечислимый; иначе отсутствует или `null`. `default` возвращается только при наличии в метаданных.

**`config set` (dry-run и apply)**

```json
{
  "dry_run": true,
  "applied": false,
  "section": "motor",
  "changes": [
    { "name": "l_current_max", "old": 30.0, "new": 40.0, "type": "double" }
  ],
  "backup": null,
  "verified": null
}
```

После `--apply`:

```json
{
  "dry_run": false,
  "applied": true,
  "section": "motor",
  "changes": [
    { "name": "l_current_max", "old": 30.0, "new": 40.0, "type": "double" }
  ],
  "backup": "C:/Users/user/AppData/Local/vesc-tools-ai/backups/20261218T120000Z-<uuid>.json",
  "verified": true
}
```

- `changes` пуст → запись не требуется: `applied: false`, `backup: null`, `verified: true` (состояние уже соответствует запросу).
- `old`/`new` — значения в каноническом представлении (`docs/CONFIGURATION.md`).
- `backup` — путь к автоматической резервной копии, созданной перед записью (или `null`, если записи не было).

**`config backup`**

```json
{
  "file": "backups/board.json",
  "sections": ["motor", "app", "custom"],
  "device": { "uuid": "0123456789abcdef", "firmware_version": "6.06", "hardware_name": "HardwareName" }
}
```

Формат файла описан в `docs/CONFIGURATION.md`. Если какую-то секцию прочитать не удалось, команда завершается ошибкой и файл не считается валидной резервной копией.

**`config diff`**

```json
{
  "against": "backups/board.json",
  "sections": {
    "motor": {
      "changes": [ { "name": "l_current_max", "old": 30.0, "new": 40.0 } ],
      "only_in_device": [],
      "only_in_backup": []
    }
  }
}
```

`old` — значение в устройстве, `new` — в резервной копии. Отсутствие секции в одном из источников отражается через `only_*`; если секции нет ни там, ни там — она не включается.

**`config restore`**

```json
{
  "dry_run": false,
  "applied": true,
  "source": "backups/board.json",
  "sections": ["motor"],
  "backup": "C:/Users/user/AppData/Local/vesc-tools-ai/backups/20261218T120500Z-<uuid>.json",
  "verified": true,
  "changes": {
    "motor": [
      { "name": "l_current_max", "old": 40.0, "new": 30.0, "type": "double" }
    ]
  }
}
```

`backup` — автоматическая копия текущего состояния перед восстановлением. Поле `changes` — объект по затронутым секциям со списками изменений «устройство → копия» (`old` — текущее значение устройства, `new` — значение из копии, `type` — канонический тип). В dry-run: `dry_run: true`, `applied: false`, `backup: null`, `verified: null`; `changes` присутствует и позволяет оценить результат без записи. Если изменений нет: `applied: false`, `backup: null`, `verified: true`.

## 4.1. История конфигурации (`history *`)

Команды `history` возвращают в `data`:

| Команда | Поля `data` |
|---|---|
| `history init` | `repository`, `initialized` |
| `history snapshot` | `repository`, `request_id`, `uuid`, `commits` (`section -> sha`) |
| `history devices` | `repository`, `devices` |
| `history branches` | `repository`, `branches` (`branch`, `uuid`, `section`, `head`) |
| `history log` | `branch`, `exists`, `commits` (`sha`, `message`, `timestamp`) |
| `history show` | `commit`, `message`, `request`, `device`, `config`, `checksums` |
| `history diff` | `from`, `to`, `changes`, `identical` |
| `history verify` | `repository`, `valid`, `output`, `branches` |
| `history export` | `commit`, `file` |
| `history restore` | данные `config restore` + `history` (`request_id`, `before_commits`, `after_commits`) |

Изменяющие команды `config set`/`config restore` (включая `history restore --apply`) включают в `data` объект `history`:

```json
{
  "history": {
    "request_id": "REQ-20261218T120000000Z-a1b2c3d4",
    "before_commits": {"motor": "<sha>", "app": "<sha>"},
    "after_commits": {"motor": "<sha>"}
  }
}
```

Схемы: `schemas/history_*.json`. Формат снимков и сообщений — `docs/GIT_HISTORY.md`, `docs/COMMIT_FORMAT.md`.

## 5. Примеры ошибок

```json
{
  "ok": false,
  "api_version": "1.0",
  "command": "status",
  "error": {
    "code": "DEVICE_NOT_FOUND",
    "message": "No compatible controller found",
    "retryable": true,
    "details": {}
  }
}
```

```json
{
  "ok": false,
  "api_version": "1.0",
  "command": "config set",
  "error": {
    "code": "INVALID_CONFIGURATION",
    "message": "Value is out of range",
    "retryable": false,
    "details": {
      "section": "motor",
      "name": "l_current_max",
      "value": 500,
      "reason": "OUT_OF_RANGE"
    }
  }
}
```

```json
{
  "ok": false,
  "api_version": "1.0",
  "command": "config set",
  "error": {
    "code": "VERIFICATION_FAILED",
    "message": "Read-back does not match the requested configuration",
    "retryable": false,
    "details": {
      "section": "motor",
      "mismatched": ["l_current_max"],
      "backup": "C:/Users/user/AppData/Local/vesc-tools-ai/backups/20261218T120000Z-<uuid>.json"
    }
  }
}
```

## 6. Правила версионирования

- `api_version` — `MAJOR.MINOR`. Добавление необязательных полей/команд — увеличение `MINOR`; несовместимое изменение/удаление — `MAJOR`.
- Потребители должны игнорировать неизвестные поля и неизвестные типы строк JSONL (кроме случаев, когда строки неизвестного типа нельзя безопасно пропустить; для `monitor` неизвестные типы следует пропускать с предупреждением).
- Изменение контракта сопровождается обновлением `docs/CLI.md`, этого документа и `schemas/`.

## 7. Связанные документы

- `docs/CLI.md` — команды, аргументы, коды выхода.
- `docs/CONFIGURATION.md` — типы, значения, резервные копии, журнал.
- `docs/PROTOCOL.md` — источник данных и соответствие upstream.
- `docs/SAFETY.md` — ограничения на изменяющие операции.
