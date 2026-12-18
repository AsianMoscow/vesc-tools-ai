# JSON Schema

Файлы в этом каталоге сгенерированы из встроенных описаний `motor-cli schema <name> --compact` и соответствуют контракту `docs/JSON_API.md` (API 1.0).

| Файл | Назначение |
|---|---|
| `envelope.json` | Общий конверт успешного ответа |
| `error.json` | Конверт ошибки |
| `version.json`, `capabilities.json`, `commands.json`, `ports.json`, `scan.json`, `info.json`, `can_scan.json` | Команды без конфигурации |
| `status.json`, `faults.json`, `diagnostics.json`, `monitor.json` | Диагностика, телеметрия, JSONL-строки |
| `history_init.json`, `history_snapshot.json`, `history_devices.json`, `history_branches.json`, `history_log.json`, `history_show.json`, `history_diff.json`, `history_restore.json`, `history_verify.json`, `history_export.json` | Локальная Git-история конфигурации |
| `config_get.json`, `config_list.json`, `config_describe.json`, `config_set.json`, `config_backup.json`, `config_diff.json`, `config_restore.json` | Команды конфигурации |

Перегенерация после изменения `src/core/Schema.cpp`:

```bash
./build-linux/bin/motor-cli schema envelope --compact > schemas/envelope.json
# или все схемы одним скриптом (см. историю изменений / docs/JSON_API.md)
```

Схемы команд описывают поле `data` соответствующей команды (а для `monitor` — структуру строки/объекта). Дополнительно каждая схема команды содержит объект `arguments` с машиночитаемым описанием позиционных аргументов, опций, обязательных опций и вариантов вызова (например, для `config set` и `history log`). Общий конверт описан отдельно в `envelope.json`/`error.json` и не содержит `arguments`.
