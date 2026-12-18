# JSON Schema

Файлы в этом каталоге сгенерированы из встроенных описаний `motor-cli schema <name> --compact` и соответствуют контракту `docs/JSON_API.md` (API 1.0).

| Файл | Назначение |
|---|---|
| `envelope.json` | Общий конверт успешного ответа |
| `error.json` | Конверт ошибки |
| `version.json`, `capabilities.json`, `commands.json`, `ports.json`, `scan.json`, `info.json`, `can_scan.json` | Команды без конфигурации |
| `status.json`, `faults.json`, `diagnostics.json`, `monitor.json` | Диагностика, телеметрия, JSONL-строки |
| `config_get.json`, `config_list.json`, `config_describe.json`, `config_set.json`, `config_backup.json`, `config_diff.json`, `config_restore.json` | Команды конфигурации |

Перегенерация после изменения `src/core/Schema.cpp`:

```bash
./build-linux/bin/motor-cli schema envelope --compact > schemas/envelope.json
# или все схемы одним скриптом (см. историю изменений / docs/JSON_API.md)
```

Схемы описывают поле `data` соответствующей команды (а для `monitor` — структуру строки/объекта); общий конверт описан отдельно в `envelope.json`/`error.json`.
